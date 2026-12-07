// S207 — Scene→command-buffer encoder implementation: walks the REAL core
// visual tree and produces the S206 DrawItem list (draw list by material,
// z-order via tree order). See UiSceneEncoder.h for the split + the feed
// contract + NO-GAP + LIFETIMES.
//
// The encoder is pure glue over (a) the REAL core visual tree (UIElement +
// children() + walk(), the S121 surface; Visibility, the S120 DP) and (b) the
// S206 pure decision seams (DrawItem + ui_item_degenerate + the rect/glyph
// constructors). It emits z-ordered, material-grouped items in exactly the
// order UiScene::set_items + batch_plan consume.

#include <vaml/vulkan/ui/UiSceneEncoder.h>

#include <vaml/core/Visual.h>        // D7 — Visual::composition_values (the consumed register)
#include <vaml/core/Brush.h>         // Brush (VisualOpacityMask → SetAlphaMask coverage)
#include <vaml/core/VectorDrawing.h> // vaml::Geometry::bounds (the Clip DP geometry scissor)
#include <vaml/core/Effect.h>        // vaml::DropShadowEffect (effect_name dispatch, no RTTI)

#include <algorithm>                 // std::min/max (clip-rect intersection)
#include <cmath>                     // std::fabs/sqrt/cos/sin/acos/atan2/ceil (clip-path flatten)
#include <cstring>                   // std::strcmp (the RTTI-free effect discriminator)
#include <functional>                // std::function (clip-path recursive flatten)

namespace vaml::vulkan::ui {

// S1591 / D7 (§7 retirement; gate 4) — the type-switch `classify_element`
// (a `switch(element.gettype().value())` closed-enum render dispatch — a real
// WPF divergence AND a gate-4 violation) is DELETED. The live render authority
// is now `UIElement::OnRender`: the production seam `default_visual_of()`
// (VamlRenderer.cpp) drives `render_element_to_items`, so every emitted
// `DrawItem` ORIGINATES from a real element's `OnRender` body. Controls with no
// `OnRender` (Button/TextBox/…, template-driven in WPF — §6b) now draw NOTHING;
// their appearance is owned by the template closure (S1533 / S1552_1). Shapes /
// Panel / Border / TickBar / ToolBarTray draw through their real `OnRender`.

// S1591 (Stage 3.4) — `effective_opacity()` DELETED. It was a non-WPF invention:
// `findstr EffectiveOpacity` over the WPF *.cs tree returns 0 hits — WPF has NO
// accumulated-opacity helper (opacity is `pushOpacity() -> base.VisualOpacity`,
// applied per-visual by the compositor, UIElement.cs:2680-2691). The sole opacity
// authority is the per-visual composite (`build_composition_node`:
// node.alpha = element.opacity(), multiplied ONCE by tree nesting), verified
// through `composite_tree` pixels. See Roadmap S1591 §3.4.

namespace {
// S208/S823/S833: marks an emitted DrawItem with the element's render state —
// the per-element Model (the RESOLVED RenderTransform) + the Clip.
//
// S833 (dep:S832) — CONDITIONAL render-slot clip. The clip is emitted ONLY when
// the element's arrange reported `needs_clip()` (the S832 NeedsClipBounds
// mirror). A FITTING element is NOT clipped — `clipActive` stays false, so the
// existing S206/S207 batching is preserved (unchanged). WPF ground truth: the
// layout clip is triggered solely by `NeedsClipBounds || ClipToBounds`
// (FrameworkElement.GetLayoutClip, FE.cs:4862-4872); a RenderTransform is NOT a
// trigger (it never sets NeedsClipBounds) and GetLayoutClip returns `null` for a
// fitting element (base UIElement.GetLayoutClip, UIElement.cs:3322-3333). The
// clip RECT is the WPF GetLayoutClip rectangular result — the SLOT-CLIENT window
// `{slot.x+ml, slot.y+mt, inset, inset}` (clip_rect()), NOT final_rect() (which
// may EXCEED the slot; clipping it to itself would be a no-op for the overflow
// case — exactly the bug S833 closes). S834 (RESOLVED) OR's the real
// `ClipToBounds` Bool DP into the trigger — the gate is now
// `needs_clip() || clip_to_bounds()` (WPF `NeedsClipBounds || ClipToBounds`);
// the math (which rect) is unchanged. A `ClipToBounds="true"` element whose
// content FITS is therefore STILL clipped to its slot-client window (the
// forced-mode case, FE.cs:4874/4917-4923).
//
// S823 — RenderTransformOrigin (Point, default (0,0), NOT inherited): the
// transform operates about the normalized-fraction center. The WPF ArrangeCore
// fold (UIElement.cs:1253-1296) is `T(−originPx) · M · T(+originPx)` with
// `originPx = (fr.width·origin.x, fr.height·origin.y)`, plus two runtime guards:
// identity transform -> NO fold at all; zero origin -> NO origin terms. This is
// the ENCODE-boundary finite-validity gate too: a non-finite resolved matrix is
// folded defensively (is_transform_valid false -> treated as identity so NaN/Inf
// geometry can never crash the vertex/build path) — the finite-validity gate
// VAML keeps stays HERE, never at the DP Set (WPF accepts any Transform).
//
// The SINGLE source of the resolved RenderTransform affine — consumed BOTH by
// the flat per-item encoder (`apply_element_render_state` -> item.model) and by
// the composition-node TREE (`build_composition_tree` -> CompositeNode.transform,
// the `CompositionNode.SetTransform` node property, Visual.cs:1396). Kept as one
// function so the two paths can never drift on the origin-fold / finite gate.
vaml::Matrix2D resolve_element_transform(const vaml::UIElement& element) noexcept
{
    // D7 §3b / §5 — read the composition register (the CONSUMED Visual register):
    // VisualTransform is the composition value the render walk applies. The DPs
    // are mirrored into the register by UIElement::OnPropertyChanged, so the
    // value equals the DP value but flows through the register.
    const vaml::Visual::CompositionValues comp = element.composition_values();

    vaml::Matrix2D model = vaml::Matrix2D::identity();
    const std::shared_ptr<vaml::Transform> tf = comp.transform;
    if (tf)
        model = tf->matrix();

    // S823 ENCODE-BOUNDARY finite-validity gate: a non-finite resolved matrix is
    // WPF-legal at Set but must never reach the rasterizer — fall back to identity.
    if (!is_transform_valid(model))
        model = vaml::Matrix2D::identity();

    // S823 RenderTransformOrigin — WPF ArrangeCore fold (UIElement.cs:1253-1296):
    // identity -> NO fold; zero origin -> NO origin terms. Otherwise
    // M' = T(−originPx)·M·T(+originPx), originPx = (fr.width·ox, fr.height·oy).
    const vaml::Point origin = element.render_transform_origin();
    if (!is_transform_identity(model))
    {
        const vaml::Size fr = element.render_size();
        if (origin.x != 0.0f || origin.y != 0.0f)
        {
            const float ox = fr.width * origin.x;
            const float oy = fr.height * origin.y;
            model = vaml::multiply(vaml::Matrix2D::translation(-ox, -oy),
                                   vaml::multiply(model, vaml::Matrix2D::translation(ox, oy)));
        }
    }
    return model;
}

// The element's COMBINED render clip rect (layout clip ∩ Clip geometry), in ROOT
// coordinates — the resolved `CompositionNode.SetClip` region (Visual.cs:1520).
// Returns true and fills `out` when a clip applies. SINGLE source for both the
// flat per-item scissor and the composition-node TREE's node.clip.
bool resolve_element_clip(const vaml::UIElement& element, vaml::Rect& out) noexcept
{
    const vaml::Visual::CompositionValues comp = element.composition_values();
    bool active = false;
    vaml::Rect r{};

    // S833/S834 — CONDITIONAL render-slot clip: only when `NeedsClipBounds ||
    // ClipToBounds` (WPF FE.cs:4874). Target is the GetLayoutClip slot-client
    // window (clip_rect()), never final_rect().
    if (element.needs_clip() || element.clip_to_bounds())
    {
        const vaml::Rect cr = element.clip_rect();
        if (cr.width > 0.0f && cr.height > 0.0f)
        {
            active = true;
            r = cr;
        }
    }

    // D7 §4 — the UIElement::Clip GEOMETRY (VisualClip). A non-null Clip geometry
    // intersects the layout clip with its bounding rect (both apply).
    if (comp.clip)
    {
        const vaml::Rect gb = comp.clip->bounds();
        if (gb.width > 0.0f && gb.height > 0.0f)
        {
            if (active)
            {
                const float x0 = std::max(r.x, gb.x);
                const float y0 = std::max(r.y, gb.y);
                const float x1 = std::min(r.x + r.width, gb.x + gb.width);
                const float y1 = std::min(r.y + r.height, gb.y + gb.height);
                r.x = x0;
                r.y = y0;
                r.width = std::max(0.0f, x1 - x0);
                r.height = std::max(0.0f, y1 - y0);
            }
            else
            {
                active = true;
                r = gb;
            }
        }
    }

    out = r;
    return active;
}

// S1591 (item 1.5) — the Clip REGION shape. WPF `Clip` is a Geometry, not its
// bounding rect. When the Clip is an EllipseGeometry, return its true region
// (center + radii, ROOT space) so the reference compositor clips to the ellipse
// instead of the AABB. RTTI-free: dispatch on geometry_kind() (gate-4 clean —
// the same static_cast-after-a-discriminator discipline as effect_name()).
bool resolve_clip_ellipse(const vaml::UIElement& element,
                          float& cx, float& cy, float& rx, float& ry) noexcept
{
    const vaml::Visual::CompositionValues comp = element.composition_values();
    if (!comp.clip)
        return false;
    if (std::strcmp(comp.clip->geometry_kind(), "EllipseGeometry") != 0)
        return false;
    const auto* eg = static_cast<const vaml::EllipseGeometry*>(comp.clip.get());
    if (eg == nullptr)
        return false;
    const vaml::Point c = eg->center();
    const double erx = eg->radius_x(), ery = eg->radius_y();
    if (erx <= 0.0 || ery <= 0.0)
        return false;
    cx = c.x; cy = c.y;
    rx = static_cast<float>(erx); ry = static_cast<float>(ery);
    return true;
}

// S1591 (S482b) — flatten a Clip GEOMETRY into closed contours + its fill rule.
// WPF `Clip` is ANY Geometry; a PathGeometry clip (a triangle, an arbitrary
// path, an icon outline) becomes a set of flattened closed contours so the
// reference compositor can rasterize the TRUE region (not its AABB). RTTI-free:
// dispatch on the stable `geometry_kind()` name then static_cast (gate-4 clean).
// Curves/arcs are error-bounded flattened (`kFlattenTolerance` 0.25 — the same
// `CBezierFlattener` contract the sink's `flatten_path` uses). RectangleGeometry
// / EllipseGeometry clips are handled by the AABB / ellipse-region paths instead.
// Returns true when the clip was a path that produced >=1 contour.
bool flatten_clip_path(const vaml::Geometry& g, bool& nonzero,
                       std::vector<std::vector<vaml::Point>>& contours)
{
    if (std::strcmp(g.geometry_kind(), "PathGeometry") != 0)
        return false;
    const auto& pg = static_cast<const vaml::PathGeometry&>(g);
    nonzero = (pg.fill_rule() != 0);   // FillRule: 0 = EvenOdd/Alternate, 1 = Nonzero/Winding

    // Local error-bounded flatten helpers (de Casteljau / sagitta arcs). These
    // mirror DrawingContextVk::flatten_path so the clip region and the fill share
    // the SAME flatten contract (no drift).
    constexpr double tol = 0.25;
    auto mid = [](const vaml::Point& a, const vaml::Point& b) {
        return vaml::Point{ 0.5f * (a.x + b.x), 0.5f * (a.y + b.y) };
    };
    auto dist2line = [](const vaml::Point& c, const vaml::Point& a, const vaml::Point& b) {
        const double dx = static_cast<double>(b.x) - a.x;
        const double dy = static_cast<double>(b.y) - a.y;
        const double len2 = dx * dx + dy * dy;
        double px, py;
        if (len2 <= 1e-12) { px = a.x; py = a.y; }
        else
        {
            double t = ((static_cast<double>(c.x) - a.x) * dx + (static_cast<double>(c.y) - a.y) * dy) / len2;
            t = std::clamp(t, 0.0, 1.0);
            px = a.x + t * dx; py = a.y + t * dy;
        }
        const double ex = static_cast<double>(c.x) - px, ey = static_cast<double>(c.y) - py;
        return std::sqrt(ex * ex + ey * ey);
    };
    std::function<void(std::vector<vaml::Point>&, const vaml::Point&, const vaml::Point&,
                       const vaml::Point&, const vaml::Point&, int)> cubic;
    cubic = [&](std::vector<vaml::Point>& out, const vaml::Point& p0, const vaml::Point& c1,
                const vaml::Point& c2, const vaml::Point& p3, int depth) {
        const double flat = std::max(dist2line(c1, p0, p3), dist2line(c2, p0, p3));
        if (flat <= tol || depth >= 18) { out.push_back(p3); return; }
        const vaml::Point p01 = mid(p0, c1), p12 = mid(c1, c2), p23 = mid(c2, p3);
        const vaml::Point p012 = mid(p01, p12), p123 = mid(p12, p23), m = mid(p012, p123);
        cubic(out, p0, p01, p012, m, depth + 1);
        cubic(out, m, p123, p23, p3, depth + 1);
    };
    std::function<void(std::vector<vaml::Point>&, const vaml::Point&, const vaml::Point&,
                       const vaml::Point&, int)> quad;
    quad = [&](std::vector<vaml::Point>& out, const vaml::Point& p0, const vaml::Point& c,
               const vaml::Point& p2, int depth) {
        if (dist2line(c, p0, p2) <= tol || depth >= 18) { out.push_back(p2); return; }
        const vaml::Point p01 = mid(p0, c), p12 = mid(c, p2), m = mid(p01, p12);
        quad(out, p0, p01, m, depth + 1);
        quad(out, m, p12, p2, depth + 1);
    };

    for (const auto& fig : pg.figures())
    {
        std::vector<vaml::Point> pts;
        vaml::Point cur{ 0.0f, 0.0f }, start{ 0.0f, 0.0f }, lastCubic{ 0.0f, 0.0f }, lastQuad{ 0.0f, 0.0f };
        for (const auto& st : fig)
        {
            switch (st.cmd)
            {
            case vaml::PathCommand::MoveTo:
                cur = vaml::Point{ st.a[0], st.a[1] }; start = cur; pts.push_back(cur); break;
            case vaml::PathCommand::LineTo:
                cur = vaml::Point{ st.a[0], st.a[1] }; pts.push_back(cur); break;
            case vaml::PathCommand::CubicTo:
            case vaml::PathCommand::SmoothCubic:
            {
                const vaml::Point p0 = cur; vaml::Point c1, c2, p3;
                if (st.cmd == vaml::PathCommand::CubicTo)
                {
                    c1 = { st.a[0], st.a[1] }; c2 = { st.a[2], st.a[3] }; p3 = { st.a[4], st.a[5] };
                }
                else
                {
                    c1 = { 2.0f * cur.x - lastCubic.x, 2.0f * cur.y - lastCubic.y };
                    c2 = { st.a[0], st.a[1] }; p3 = { st.a[2], st.a[3] };
                }
                cubic(pts, p0, c1, c2, p3, 0);
                lastCubic = c2; cur = p3; break;
            }
            case vaml::PathCommand::QuadTo:
            case vaml::PathCommand::SmoothQuad:
            {
                const vaml::Point p0 = cur; vaml::Point c, p2;
                if (st.cmd == vaml::PathCommand::QuadTo)
                {
                    c = { st.a[0], st.a[1] }; p2 = { st.a[2], st.a[3] };
                }
                else
                {
                    c = { 2.0f * cur.x - lastQuad.x, 2.0f * cur.y - lastQuad.y };
                    p2 = { st.a[0], st.a[1] };
                }
                quad(pts, p0, c, p2, 0);
                lastQuad = c; cur = p2; break;
            }
            case vaml::PathCommand::ArcTo:
            {
                const float rx = std::fabs(st.a[0]), ry = std::fabs(st.a[1]);
                const float phi = st.a[2] * 3.14159265358979f / 180.0f;
                const bool large = st.a[3] != 0.0f, sweep = st.a[4] != 0.0f;
                const vaml::Point p1 = { st.a[5], st.a[6] }, p0 = cur;
                if (rx == 0.0f || ry == 0.0f) { cur = p1; pts.push_back(cur); break; }
                const float cs = std::cos(phi), sn = std::sin(phi);
                const float dx = (p0.x - p1.x) * 0.5f, dy = (p0.y - p1.y) * 0.5f;
                const float x1p = cs * dx + sn * dy, y1p = -sn * dx + cs * dy;
                float rxs = rx, rys = ry;
                const float lam = (x1p * x1p) / (rxs * rxs) + (y1p * y1p) / (rys * rys);
                if (lam > 1.0f) { const float s = std::sqrt(lam); rxs *= s; rys *= s; }
                float num = rxs * rxs * rys * rys - rxs * rxs * y1p * y1p - rys * rys * x1p * x1p;
                if (num < 0.0f) num = 0.0f;
                const float den = rxs * rxs * y1p * y1p + rys * rys * x1p * x1p;
                const float coef = ((large != sweep) ? 1.0f : -1.0f) * (den > 0.0f ? std::sqrt(num / den) : 0.0f);
                const float cxp = coef * (rxs * y1p) / rys, cyp = -coef * (rys * x1p) / rxs;
                const float cx = cs * cxp - sn * cyp + (p0.x + p1.x) * 0.5f;
                const float cy = sn * cxp + cs * cyp + (p0.y + p1.y) * 0.5f;
                auto ang = [](float ux, float uy, float vx, float vy) {
                    return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
                };
                const float th1 = ang(1.0f, 0.0f, (x1p - cxp) / rxs, (y1p - cyp) / rys);
                float dth = ang((x1p - cxp) / rxs, (y1p - cyp) / rys, (-x1p - cxp) / rxs, (-y1p - cyp) / rys);
                constexpr float kPi = 3.14159265358979f;
                if (!sweep && dth > 0.0f) dth -= 2.0f * kPi;
                if (sweep && dth < 0.0f) dth += 2.0f * kPi;
                const float rmax = std::max(rxs, rys);
                float maxA = kPi;
                if (rmax > static_cast<float>(tol))
                {
                    const float cosHalf = std::clamp(1.0f - static_cast<float>(tol) / rmax, -1.0f, 1.0f);
                    maxA = 2.0f * std::acos(cosHalf);
                }
                if (!(maxA > 1e-4f)) maxA = 1e-4f;
                int n = static_cast<int>(std::ceil(std::fabs(dth) / maxA));
                if (n < 1) n = 1; if (n > 8192) n = 8192;
                for (int i = 1; i <= n; ++i)
                {
                    const float t = th1 + dth * (static_cast<float>(i) / n);
                    const float ex = cx + cs * rxs * std::cos(t) - sn * rys * std::sin(t);
                    const float ey = cy + sn * rxs * std::cos(t) + cs * rys * std::sin(t);
                    pts.push_back(vaml::Point{ ex, ey });
                }
                cur = p1; break;
            }
            case vaml::PathCommand::Close:
                cur = start; break;
            }
        }
        if (pts.size() >= 3u)
            contours.push_back(std::move(pts));
    }
    return !contours.empty();
}

void apply_element_render_state(const vaml::UIElement& element, DrawItem& item) noexcept
{
    item.model = resolve_element_transform(element);

    vaml::Rect cr;
    if (resolve_element_clip(element, cr))
    {
        item.clipActive = true;
        item.clipX = cr.x;
        item.clipY = cr.y;
        item.clipW = cr.width;
        item.clipH = cr.height;
        // S1591 (item 1.5): carry the Clip GEOMETRY region (ellipse), not just its
        // bounding rect — the reference compositor masks to the true region.
        float ecx = 0.0f, ecy = 0.0f, erx = 0.0f, ery = 0.0f;
        if (resolve_clip_ellipse(element, ecx, ecy, erx, ery))
        {
            item.clipShape = 1;
            item.clipG0 = ecx; item.clipG1 = ecy;
            item.clipG2 = erx; item.clipG3 = ery;
        }
    }
}
} // namespace

DrawItemKind material_to_draw_kind(MaterialKind kind) noexcept
{
    switch (kind)
    {
    case MaterialKind::Border:     return DrawItemKind::BorderRect;
    case MaterialKind::Text:       return DrawItemKind::TextGlyph;
    case MaterialKind::Monochrome: // a mask quad; the monochrome-tint fragment consumes it
    case MaterialKind::Solid:
    case MaterialKind::None:
    default:                       return DrawItemKind::SolidRect;
    }
}

void append_effect_draws(const vaml::Effect* effect,
                         const vaml::UIElement& element,
                         const ElementVisual& visual,
                         std::vector<DrawItem>& out,
                         bool bake_render_state) noexcept
{
    if (effect == nullptr)
        return;
    // Only DropShadowEffect contributes a shadow draw here; BlurEffect passes
    // through (its offscreen blur is the NO-GAP forward token). Gate 4 (no RTTI
    // on the render path): dispatch by the Effect's stable kind name
    // (effect_name(), the virtual discriminator) instead of dynamic_cast — the
    // static down-cast is guarded by the exact-name check.
    if (visual.kind == MaterialKind::None)
        return;
    if (std::strcmp(effect->effect_name(), "DropShadowEffect") != 0)
        return;
    const auto* ds = static_cast<const vaml::DropShadowEffect*>(effect);

    // S841: the drop-shadow box is the element's INK (drawable) box.
    const vaml::Rect r = element.ink_rect();
    if (r.width <= 0.0f || r.height <= 0.0f)
        return;

    // The WPF-faithful offset + tint (core seams).
    double dx = 0.0, dy = 0.0;
    drop_shadow_offset(ds->direction(), ds->shadow_depth(), dx, dy);
    const vaml::Color tint = drop_shadow_color(ds->color(), ds->opacity());
    const float a = static_cast<float>(tint.a) / 255.0f;
    // The shadow quad: the element's box OFFSET by the shadow offset, drawn
    // BEHIND (appended before the element's own quad — z-order via tree order).
    DrawItem shadow = solid_rect(
        r.x + static_cast<float>(dx), r.y + static_cast<float>(dy), r.width, r.height,
        Color4{ static_cast<float>(tint.r) / 255.0f,
                static_cast<float>(tint.g) / 255.0f,
                static_cast<float>(tint.b) / 255.0f,
                a });
    // The flat encoder bakes the element's transform/clip into the shadow quad
    // (leaf-baked, as it does for the element's own content). The composition-
    // node TREE passes `bake_render_state = false`: the shadow stays in the
    // element's LOCAL space and the node's SetTransform (CompositeNode.transform)
    // composes over it, exactly like the node's own content — so a translated
    // parent moves the shadow too.
    if (bake_render_state)
        apply_element_render_state(element, shadow);
    out.push_back(shadow);
}

std::uint32_t MaterialGroupCount(std::span<const DrawItem> items) noexcept
{
    // S208 note: this counts CONTIGUOUS same-MATERIAL runs (the S207 "draw list
    // by material" proof). batch_plan additionally splits a same-material run on
    // a Clip boundary (a batch sets ONE scissor), so for a clipped list
    // MaterialGroupCount <= batch_count. The S208 grouping tests assert this
    // relationship directly (the scene batch count is the authoritative draw
    // count; MaterialGroupCount is the material-run lower bound).
    std::uint32_t groups = 0u;
    DrawItemKind last = DrawItemKind::SolidRect;
    bool haveLast = false;
    for (const DrawItem& item : items)
    {
        if (ui_item_degenerate(item))
            continue;  // skipped (mirror batch_plan) — carries no material run
        const DrawItemKind k = item.kind;
        if (!haveLast || k != last)
        {
            ++groups;  // a NEW contiguous same-material run
            last = k;
            haveLast = true;
        }
        // else: same kind as the previous run -> the run continues (no new group)
    }
    return groups;
}

const std::vector<VisualWalkStep>& visual_walk_steps() noexcept
{
    static const std::vector<VisualWalkStep> plan = {
        VisualWalkStep::Classify,
        VisualWalkStep::SkipNone,
        VisualWalkStep::SkipCollapsed,
        VisualWalkStep::SkipDegenerate,
        VisualWalkStep::Append,
    };
    return plan;
}

void encode_visual_tree(const vaml::UIElement& root,
                        const std::function<ElementVisual(const vaml::UIElement&)>& visualOf,
                        std::vector<DrawItem>& out)
{
    // Depth-first PRE-ORDER walk over the REAL core visual tree. S1590b THREADS
    // the S822 compositor ancestor-chain opacity product AND the WPF visibility-
    // prune flag DOWN the traversal (O(1) per element — NO per-ancestor up-walk,
    // NO dynamic_cast). WPF ground truth: `pushOpacity()` pushes VisualOpacity
    // only when Visible (UIElement.cs:2687-2689) and `ensureInvisible()` sets it
    // to 0 for BOTH Hidden AND Collapsed (UIElement.cs:3023); VisualOpacity
    // composes down the whole subtree, so a non-Visible element contributes no
    // draw AND prunes its subtree. The one-arg UIElement::walk is unchanged.
    root.walk([&](vaml::UIElement& element, bool hiddenAncestor) {
        // WPF visibility prune (S1590a semantics, Threaded in S1590b): THIS
        // element or any visual ancestor Hidden/Collapsed => draw nothing and
        // prune the whole subtree (VisualOpacity 0 composes down — UIElement.cs:
        // 3023). This supersedes the old Collapsed-only, self-only skip (which
        // let a Hidden element draw at full opacity and let a Collapsed parent's
        // subtree still emit — both real WPF divergences, now closed).
        if (hiddenAncestor)
            return;
        // S1591 (Stage 3.4) — the per-primitive opacity fold is DEMOLISHED; the
        // threaded effectiveOpacity product is no longer multiplied into items
        // (the per-visual composite is the sole opacity authority).
        // Classify -> ElementVisual via the caller's `visualOf` callback (the
        // material authority seam; real controls replace it at S400/S364).
        ElementVisual visual = visualOf(element);

        //   1. SkipNone: None material -> contribute nothing (subtree still walks)
        if (visual.kind == MaterialKind::None)
            return;

        // S409_1 — MULTI-GLYPH text: a TextBlock whose visual carries a non-empty
        // glyph list renders EVERY glyph quad (N glyphs = N DrawItems), replacing
        // the single `item`. The degenerate-skip rule then applies PER GLYPH
        // (a degenerate glyph is skipped; non-degenerate ones still draw). When
        // the glyph list is empty we fall through to the single-item contract.
        const bool multiGlyph = !visual.glyphs.empty();
        if (multiGlyph)
        {
            // S1591 (Stage 3.4) — the per-primitive opacity fold is DEMOLISHED.
            // Each glyph carries BASE alpha; element opacity is the per-visual
            // composite's (build_composition_tree -> composite_tree), the SOLE
            // opacity authority. The S208 RenderTransform+Clip fold still applies
            // per glyph (a needs_clip Text clips each quad to the slot-client
            // window — S833; a fitting Text stays unclipped). The S511 drop-shadow
            // is emitted once behind the glyph block (the block's z-order host).
            append_effect_draws(element.effect(), element, visual, out);
            for (DrawItem& glyph : visual.glyphs)
            {
                apply_element_render_state(element, glyph);
                if (ui_item_degenerate(glyph))
                    continue;  // per-glyph skip rule
                out.push_back(glyph);
            }
            return;
        }

        // Single-item degenerate-skip rule (unchanged contract).
        if (ui_item_degenerate(visual.item))
            return;

        // S1591 (Stage 3.4) — DEMOLISHED per-primitive opacity fold. The item
        // carries BASE alpha; element opacity is the per-visual composite's
        // (build_composition_tree -> composite_tree), the SOLE opacity authority.

        // S208 RenderTransform + Clip: fold the per-element Model into the item
        // and (S833) mark the clip to the slot-client window ONLY when the
        // element reported needs_clip — a fitting element stays unclipped.
        apply_element_render_state(element, visual.item);

        // S511 — EFFECT: when the element carries a DropShadowEffect, emit the
        // offset translucent shadow quad BEHIND the element's own draw (z-order
        // via tree order — the shadow is appended first, so the element paints
        // over it). BlurEffect passes through (NO-GAP).
        append_effect_draws(element.effect(), element, visual, out);

        //   4. Append: the element contributes its draw (in tree/z-order).
        out.push_back(visual.item);
    });
}

// ---------------------------------------------------------------------------
// S1591 / D7 §5 — the faithful WPF composition-node TREE builder (see the
// header). Produces a `CompositeNode` per real Visual with its OWN local
// VisualOpacity, its OWN content (local alpha), and its child nodes nested on
// top — the exact tree `composite_tree` composites (and the boundaries the
// S482/S483 GPU offscreen pass walks). The flat `encode_visual_tree` above is
// the per-primitive model this faithfully replaces.
// ---------------------------------------------------------------------------
namespace {

// S1591 (Stage 3.7) — subtract the element's layout anchor from every item of a
// content-node run (recursively), re-expressing world/arrange-space content in the
// element's LOCAL space. The element node's SetOffset (= the parent-relative
// anchor) re-adds it during composition, so a transformed node rotates about its
// own origin. Degenerate items are dropped (never a zero-size draw).
void localize_content_node(CompositeNode& node, const vaml::Point& anchor)
{
    for (DrawItem& it : node.items)
    {
        it.x -= anchor.x;
        it.y -= anchor.y;
    }
    // Drop degenerate items from the run (mirrors the flat encoder skip rule).
    node.items.erase(
        std::remove_if(node.items.begin(), node.items.end(),
                       [](const DrawItem& it) { return ui_item_degenerate(it); }),
        node.items.end());
    for (CompositeNode& child : node.children)
        localize_content_node(child, anchor);
}

// The element's OWN content as it attaches to ITS composition node — either the
// flat items (fast path, no PushOpacity groups) or the FAITHFUL per-push group
// content runs (Stage 3.7). No group alpha and no ancestor product is applied
// here; transform/clip are NODE properties (`CompositeNode.transform`/`.clip`)
// applied to the WHOLE sub-tree by `composite_tree`, so they are NOT baked into
// the items (a transformed parent must move its children). Content is localized
// to the element origin (local space); the node's SetOffset reconstructs world.
void gather_local_items(const vaml::UIElement& element,
                        const std::function<ElementVisual(const vaml::UIElement&)>& visualOf,
                        CompositeNode& node)
{
    ElementVisual visual = visualOf(element);

    const vaml::Point anchor = element.layout_offset();

    // S1591 (Stage 3.7) — faithful per-push group content: if the element's
    // OnRender opened PushOpacity groups, attach the recorded content runs as
    // ordered child nodes (PushOpacity = a real group applied ONCE at composite
    // time) instead of folding per primitive. The element's OWN content sits
    // BEHIND its visual children (content-behind-children z-order); the visual
    // children are appended AFTER these runs by build_composition_node, so the
    // order is [content runs in record order] then [visual children on top].
    if (visual.content && !visual.content->children.empty())
    {
        for (const CompositeNode& run : visual.content->children)
        {
            CompositeNode localized = run;
            localize_content_node(localized, anchor);
            // Skip a run that localized to nothing (no drawable content).
            if (localized.items.empty() && localized.children.empty())
                continue;
            node.children.push_back(std::move(localized));
        }
        return;
    }

    // FAST PATH — flat content (no PushOpacity groups): the element's own items at
    // local alpha, in this node's LOCAL space.
    if (visual.kind == MaterialKind::None)
        return;

    const std::size_t start = node.items.size();

    // S409_1 multi-glyph: every glyph is separate content at local alpha.
    if (!visual.glyphs.empty())
    {
        for (DrawItem& glyph : visual.glyphs)
        {
            if (ui_item_degenerate(glyph))
                continue;
            node.items.push_back(glyph);
        }
    }
    else
    {
        if (ui_item_degenerate(visual.item))
            return;
        node.items.push_back(visual.item);
    }

    // World (arrange) → element-LOCAL: subtract the layout anchor from every item
    // gathered above. The node's SetOffset (= the parent-relative anchor) re-adds
    // it during composition.
    for (std::size_t i = start; i < node.items.size(); ++i)
    {
        node.items[i].x -= anchor.x;
        node.items[i].y -= anchor.y;
    }
}

// Recursive composition-node builder. `parentOffset` is the PARENT's world layout
// anchor (the world origin {0,0} for the root). It yields the faithful
// parent-relative `CompositeNode.offset` (WPF `VisualOffset = ar.rect.topLeft`)
// while `gather_local_items` stores content LOCAL — so `composite_tree`
// reconstructs the exact world position from local content + SetOffset.
CompositeNode build_composition_node(const vaml::UIElement& element,
                                     const std::function<ElementVisual(const vaml::UIElement&)>& visualOf,
                                     vaml::Point parentOffset)
{
    CompositeNode node;

    // WPF visibility prune: Hidden/Collapsed sets VisualOpacity=0 for THIS node
    // and composes down the subtree (ensureInvisible, UIElement.cs:3023) — so a
    // non-Visible element contributes nothing AND its whole subtree is invisible.
    // Represent that faithfully as an alpha-0, content-less leaf (composite_tree
    // contributes nothing for it; descendants pruned here, not silently walked).
    if (element.visibility() != vaml::Visibility::Visible)
    {
        node.alpha = 0.0;
        return node;
    }

    // The element's world arrange anchor (Vaml keeps it ABSOLUTE).
    const vaml::Point anchor = element.layout_offset();

    // Per-node LOCAL alpha (VisualOpacity -> CompositionNode.SetAlpha). The
    // ancestor product is NOT folded here — the tree nesting composes it at
    // composite time, applying each visual's alpha ONCE to its flattened sub-tree.
    node.alpha = element.opacity();

    // Per-node SetOffset (VisualOffset -> CompositionNode.SetOffset, Visual.cs:1587).
    // The node offset is the element's world anchor RELATIVE to its parent (WPF
    // VisualOffset = ar.rect.topLeft); composite_tree translates the whole sub-tree
    // by it AFTER SetTransform, reconstructing the world position from the LOCAL
    // content gathered below.
    node.offsetX = anchor.x - parentOffset.x;
    node.offsetY = anchor.y - parentOffset.y;

    // Per-node SetTransform (VisualTransform -> CompositionNode.SetTransform,
    // Visual.cs:1396). The node transform maps THIS node's local space into its
    // parent's; composite_tree composes it down, so it fades/moves the whole
    // sub-tree (own content + children) — a transformed parent moves its children.
    node.transform = resolve_element_transform(element);

    // Per-node SetClip (VisualClip/layout -> CompositionNode.SetClip,
    // Visual.cs:1520). Root-space hard scissor applied to the whole sub-tree.
    vaml::Rect clipRect{};
    if (resolve_element_clip(element, clipRect))
    {
        node.clipActive = true;
        node.clipX = clipRect.x;
        node.clipY = clipRect.y;
        node.clipW = clipRect.width;
        node.clipH = clipRect.height;
        // S1591 (item 1.5): carry the Clip GEOMETRY region (ellipse) on the node so
        // composite_tree masks the whole sub-tree to the true region, not its AABB.
        float ecx = 0.0f, ecy = 0.0f, erx = 0.0f, ery = 0.0f;
        if (resolve_clip_ellipse(element, ecx, ecy, erx, ery))
        {
            node.clipShape = 1;
            node.clipGx = ecx; node.clipGy = ecy;
            node.clipGrx = erx; node.clipGry = ery;
        }
        // S482b — an arbitrary PATH Clip (a triangle / arbitrary path / icon
        // outline): flatten it into closed contours + fill rule so composite_tree
        // masks the whole sub-tree to the TRUE region, not its AABB. The AABB
        // (clipX/Y/W/H set above) still bounds the region.
        else
        {
            const auto clipPtr = element.composition_values().clip;
            bool pathNonzero = false;
            std::vector<std::vector<vaml::Point>> contours;
            if (clipPtr && flatten_clip_path(*clipPtr, pathNonzero, contours))
            {
                node.clipShape = 2;
                node.clipPathActive = true;
                node.clipPathNonzero = pathNonzero;
                node.clipPathContours = std::move(contours);
            }
        }
    }

    // Per-node SetScrollableAreaClip (VisualScrollableAreaClip -> CompositionNode.
    // SetScrollableAreaClip, Visual.cs:1555). A `Rect?` hard scissor over the whole
    // flattened sub-tree in the node's OUTER (root) space.
    const vaml::Visual::CompositionValues comp = element.composition_values();
    if (comp.hasScrollableAreaClip)
    {
        node.scrollClipActive = true;
        node.scX = comp.scrollableAreaClip.x;
        node.scY = comp.scrollableAreaClip.y;
        node.scW = comp.scrollableAreaClip.width;
        node.scH = comp.scrollableAreaClip.height;
    }

    // Per-node SetAlphaMask (VisualOpacityMask -> CompositionNode.SetAlphaMask,
    // Visual.cs:1353). The mask's coverage modulates the WHOLE flattened sub-tree
    // alpha ONCE. Uniform coverage from the brush's representative color alpha (a
    // SolidColorBrush mask is exact); a per-pixel gradient/image brush mask is the
    // S482/S483 raster.
    if (comp.opacityMask)
    {
        node.alphaMaskActive = true;
        node.alphaMaskCoverage = static_cast<float>(comp.opacityMask->color().a) / 255.0f;
    }

    // Per-node SetCacheMode (VisualCacheMode -> CompositionNode.SetCacheMode,
    // Visual.cs:1477). A raster-cache hint; no observable pixel change (proven).
    if (comp.cacheMode)
        node.cacheModeActive = true;

    // Per-node SetGuidelineCollection (X/YSnappingGuidelines -> CompositionNode.
    // SetGuidelineCollection, Visual.cs:1622). Pixel-snapping hints for the raster.
    if (comp.guidelinesX.count() > 0)
        node.guidelinesX = comp.guidelinesX.values();
    if (comp.guidelinesY.count() > 0)
        node.guidelinesY = comp.guidelinesY.values();

    // Per-node SetRenderOptions (EdgeMode/BitmapScalingMode/ClearTypeHint/
    // TextRenderingMode/TextHintingMode -> CompositionNode.SetRenderOptions,
    // Visual.cs:1697). EdgeMode::Aliased disables AA (headless-evaluable); the
    // bitmap-scaling / ClearType / text-hint modes are the S482/S483/S409_1 raster.
    if (comp.edgeMode == vaml::EdgeMode::Aliased)
        node.edgeModeAliased = true;
    if (comp.bitmapScalingMode != vaml::BitmapScalingMode::Unspecified)
    {
        node.bitmapScalingSet = true;
        node.bitmapScalingMode = static_cast<int>(comp.bitmapScalingMode);
    }
    if (comp.clearTypeHint != vaml::ClearTypeHint::Auto)
    {
        node.clearTypeHintSet = true;
        node.clearTypeHint = static_cast<int>(comp.clearTypeHint);
    }
    if (comp.textRenderingMode != vaml::TextRenderingMode::Auto)
    {
        node.textRenderingModeSet = true;
        node.textRenderingMode = static_cast<int>(comp.textRenderingMode);
    }
    if (comp.textHintingMode != vaml::TextHintingMode::Auto)
    {
        node.textHintingModeSet = true;
        node.textHintingMode = static_cast<int>(comp.textHintingMode);
    }

    // Per-node SetEffect (VisualEffect -> CompositionNode.SetEffect, Visual.cs:1438).
    // A node-level effect applied to the FLATTENED sub-tree raster ONCE. DropShadow
    // → the offset tint (via the core drop_shadow_* seams), cast behind the whole
    // sub-tree; Blur → passthrough here (offscreen blur is S1593/S482/S483).
    if (comp.effect)
    {
        const char* kind = comp.effect->effect_name();
        if (std::strcmp(kind, "DropShadowEffect") == 0)
        {
            node.effectActive = true;
            node.effectKind = 1;
            const auto* ds = static_cast<const vaml::DropShadowEffect*>(comp.effect.get());
            double dx = 0.0, dy = 0.0;
            vaml::drop_shadow_offset(ds->direction(), ds->shadow_depth(), dx, dy);
            const vaml::Color tint = vaml::drop_shadow_color(ds->color(), ds->opacity());
            node.eDx = static_cast<float>(dx);
            node.eDy = static_cast<float>(dy);
            node.eR = static_cast<float>(tint.r) / 255.0f;
            node.eG = static_cast<float>(tint.g) / 255.0f;
            node.eB = static_cast<float>(tint.b) / 255.0f;
            node.eA = static_cast<float>(tint.a) / 255.0f;
        }
        else if (std::strcmp(kind, "BlurEffect") == 0)
        {
            node.effectActive = true;
            node.effectKind = 2; // passthrough (blur = S1593/S482/S483 token)
        }
    }

    // The element's OWN content (RenderContent), at local alpha, LOCAL space
    // (transform/clip/offset live on the node above, not baked into the items).
    // Stage 3.7: attaches the faithful per-push group runs (as ordered child
    // nodes) when OnRender used PushOpacity, else the flat items (fast path).
    gather_local_items(element, visualOf, node);

    // Child Visual nodes (InsertChildAt), in visual/ZIndex order, painted ON TOP
    // of `items` (content-behind-children, Visual.cs class doc). Each child's
    // offset is relative to THIS element's anchor.
    const std::size_t childCount = element.visual_child_count();
    node.children.reserve(childCount);
    for (std::size_t i = 0; i < childCount; ++i)
    {
        const vaml::UIElement* child = element.visual_child_at(i);
        if (child != nullptr)
            node.children.push_back(build_composition_node(*child, visualOf, anchor));
    }
    return node;
}

} // namespace

CompositeNode build_composition_tree(const vaml::UIElement& element,
                                     const std::function<ElementVisual(const vaml::UIElement&)>& visualOf)
{
    // The root's parent anchor is the world origin — its SetOffset is its absolute
    // arrange anchor, matching WPF (the root VisualOffset is the root arrange rect
    // origin in the root's parent = the composition target).
    return build_composition_node(element, visualOf, vaml::Point{ 0.0f, 0.0f });
}

} // namespace vaml::vulkan::ui
