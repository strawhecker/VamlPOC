// DrawingContextVk.cpp — the concrete vaml::DrawingContext sink (S1591 / D7 §3a
// + §8). See DrawingContextVk.h for the design + the recorded forward bindings.
//
// Each Draw* call records one (or two, for a fill + stroke) S206 `DrawItem`s; the
// Push*/Pop state stack folds the current group opacity / clip / model transform
// into every recorded item (the Vaml realization of the composition node
// SetOpacity/SetClip/SetTransform properties — the §3b / §5 group composition).
//
// ADR-011 held: this TU lives in vaml-vulkan, consumes core types (Brush/Geometry/
// Transform) and produces vaml-vulkan `DrawItem`s. No core type here reaches a
// Vulkan type.

#include <vaml/vulkan/ui/DrawingContextVk.h>

#include <vaml/core/UIElement.h>      // vaml::UIElement::RenderContent (the render driver seam)
#include <vaml/core/VectorDrawing.h>  // vaml::Geometry::bounds() (DrawGeometry/PushClip)
#include <vaml/core/Transform.h>      // vaml::multiply (transform stack fold)
#include <vaml/core/FormattedText.h>  // vaml::FormattedText (DrawText/DrawTextInternal)
#include <vaml/core/GlyphRun.h>       // vaml::GlyphRun (DrawGlyphRun)
#include <vaml/core/ImageSource.h>    // vaml::ImageSource (DrawImage)
#include <vaml/core/MediaPlayer.h>    // vaml::MediaPlayer (DrawVideo)
#include <vaml/core/TextLayout.h>     // vaml::text_layout_plan (the S400 wrap engine)
#include <vaml/core/Brush.h>          // vaml::Brush::color() (the resolved text tint)

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace vaml::vulkan::ui {
namespace {

// Converts an 8-bit core Color (0..255 RGBA) to the S206 straight-alpha Color4
// (0..1 floats). The palette is stored non-premultiplied, matching the sink's
// straight-alpha DrawItem contract.
[[nodiscard]] Color4 to_color4(const vaml::Color& c) noexcept
{
    return Color4{ static_cast<float>(c.r) / 255.0f,
                   static_cast<float>(c.g) / 255.0f,
                   static_cast<float>(c.b) / 255.0f,
                   static_cast<float>(c.a) / 255.0f };
}

// ---------------------------------------------------------------------------
// S1591 (item D) — PathGeometry flattening + polygon tessellation.
//
// WPF `Path`/`Polygon`/`Polyline`/`Line` all build a `PathGeometry` as their
// `DefiningGeometry` (Path.cs:69, Polygon.cs:125, Polyline.cs:113, Line.cs:93),
// and `Shape.OnRender` draws it via `DrawGeometry(Fill, GetPen(), geom)` — so the
// sink tessellates the ONE MiniLanguage step stream into true primitives instead
// of drawing its axis-aligned bounding box. Curves / elliptical arcs are
// subdivided into short line segments (the standard flattening step); the filled
// region is ear-clip triangulated (EXACT for a simple polygon — the authored
// `Rect`/`Polygon`/`Polyline`/icon-path case) and the stroke is emitted as
// capsule line segments. A multi-figure even-odd hole-fill (the precise
// WPF `FillRule` region algebra) is the S482 vector-raster step (recorded,
// parametric — not a silent AABB fallback: the region still fills).
// ---------------------------------------------------------------------------

struct FlatFigure
{
    std::vector<vaml::Point> pts;
    bool closed = false;
};

// Flatten one PathStep stream to a list of polyline figures. Mirrors the WPF
// PathFigure/PathSegment geometry: M/LineTo → vertices; Cubic/Quad (+smooth) and
// ArcTo → segments (fixed subdivision); Z → closed.
void flatten_path(const vaml::PathGeometry& pg, std::vector<FlatFigure>& out)
{
    constexpr int kCurveSteps = 16;
    for (const auto& fig : pg.figures())
    {
        FlatFigure ff;
        vaml::Point cur{ 0.0f, 0.0f };
        vaml::Point start{ 0.0f, 0.0f };
        vaml::Point lastCubic{ 0.0f, 0.0f };
        vaml::Point lastQuad{ 0.0f, 0.0f };
        for (const auto& st : fig)
        {
            switch (st.cmd)
            {
            case vaml::PathCommand::MoveTo:
                cur = vaml::Point{ st.a[0], st.a[1] };
                start = cur;
                ff.pts.push_back(cur);
                break;
            case vaml::PathCommand::LineTo:
                cur = vaml::Point{ st.a[0], st.a[1] };
                ff.pts.push_back(cur);
                break;
            case vaml::PathCommand::CubicTo:
            case vaml::PathCommand::SmoothCubic:
            {
                const vaml::Point p0 = cur;
                vaml::Point c1, c2, p3;
                if (st.cmd == vaml::PathCommand::CubicTo)
                {
                    c1 = vaml::Point{ st.a[0], st.a[1] };
                    c2 = vaml::Point{ st.a[2], st.a[3] };
                    p3 = vaml::Point{ st.a[4], st.a[5] };
                }
                else // SmoothCubic: c1 = reflection of the previous cubic c2 about cur
                {
                    c1 = vaml::Point{ 2.0f * cur.x - lastCubic.x, 2.0f * cur.y - lastCubic.y };
                    c2 = vaml::Point{ st.a[0], st.a[1] };
                    p3 = vaml::Point{ st.a[2], st.a[3] };
                }
                for (int i = 1; i <= kCurveSteps; ++i)
                {
                    const float t = static_cast<float>(i) / kCurveSteps;
                    const float u = 1.0f - t;
                    const float b0 = u * u * u, b1 = 3.0f * u * u * t,
                                b2 = 3.0f * u * t * t, b3 = t * t * t;
                    ff.pts.push_back(vaml::Point{ b0 * p0.x + b1 * c1.x + b2 * c2.x + b3 * p3.x,
                                                  b0 * p0.y + b1 * c1.y + b2 * c2.y + b3 * p3.y });
                }
                lastCubic = c2;
                cur = p3;
                break;
            }
            case vaml::PathCommand::QuadTo:
            case vaml::PathCommand::SmoothQuad:
            {
                const vaml::Point p0 = cur;
                vaml::Point c, p2;
                if (st.cmd == vaml::PathCommand::QuadTo)
                {
                    c = vaml::Point{ st.a[0], st.a[1] };
                    p2 = vaml::Point{ st.a[2], st.a[3] };
                }
                else // SmoothQuad: c = reflection of the previous quad ctl about cur
                {
                    c = vaml::Point{ 2.0f * cur.x - lastQuad.x, 2.0f * cur.y - lastQuad.y };
                    p2 = vaml::Point{ st.a[0], st.a[1] };
                }
                constexpr int kQ = 12;
                for (int i = 1; i <= kQ; ++i)
                {
                    const float t = static_cast<float>(i) / kQ;
                    const float u = 1.0f - t;
                    ff.pts.push_back(vaml::Point{ u * u * p0.x + 2.0f * u * t * c.x + t * t * p2.x,
                                                  u * u * p0.y + 2.0f * u * t * c.y + t * t * p2.y });
                }
                lastQuad = c;
                cur = p2;
                break;
            }
            case vaml::PathCommand::ArcTo:
            {
                // SVG / WPF elliptical arc endpoint parameterization → center form.
                const float rx = std::fabs(st.a[0]);
                const float ry = std::fabs(st.a[1]);
                const float phi = st.a[2] * 3.14159265358979f / 180.0f;
                const bool large = st.a[3] != 0.0f;
                const bool sweep = st.a[4] != 0.0f;
                const vaml::Point p1 = vaml::Point{ st.a[5], st.a[6] };
                const vaml::Point p0 = cur;
                if (rx == 0.0f || ry == 0.0f)
                {
                    cur = p1;
                    ff.pts.push_back(cur);
                    break;
                }
                const float cs = std::cos(phi), sn = std::sin(phi);
                const float dx = (p0.x - p1.x) * 0.5f, dy = (p0.y - p1.y) * 0.5f;
                const float x1p = cs * dx + sn * dy;
                const float y1p = -sn * dx + cs * dy;
                float rxs = rx, rys = ry;
                const float lam = (x1p * x1p) / (rxs * rxs) + (y1p * y1p) / (rys * rys);
                if (lam > 1.0f) { const float s = std::sqrt(lam); rxs *= s; rys *= s; }
                float num = rxs * rxs * rys * rys - rxs * rxs * y1p * y1p - rys * rys * x1p * x1p;
                if (num < 0.0f) num = 0.0f;
                const float den = rxs * rxs * y1p * y1p + rys * rys * x1p * x1p;
                const float coef = ((large != sweep) ? 1.0f : -1.0f)
                                   * (den > 0.0f ? std::sqrt(num / den) : 0.0f);
                const float cxp = coef * (rxs * y1p) / rys;
                const float cyp = -coef * (rys * x1p) / rxs;
                const float cx = cs * cxp - sn * cyp + (p0.x + p1.x) * 0.5f;
                const float cy = sn * cxp + cs * cyp + (p0.y + p1.y) * 0.5f;
                auto angle = [](float ux, float uy, float vx, float vy) {
                    return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
                };
                const float theta1 = angle(1.0f, 0.0f, (x1p - cxp) / rxs, (y1p - cyp) / rys);
                float dtheta = angle((x1p - cxp) / rxs, (y1p - cyp) / rys,
                                     (-x1p - cxp) / rxs, (-y1p - cyp) / rys);
                constexpr float kPi = 3.14159265358979f;
                if (!sweep && dtheta > 0.0f) dtheta -= 2.0f * kPi;
                if (sweep && dtheta < 0.0f) dtheta += 2.0f * kPi;
                int n = static_cast<int>(std::ceil(std::fabs(dtheta) / (kPi / 12.0f)));
                if (n < 1) n = 1;
                for (int i = 1; i <= n; ++i)
                {
                    const float t = theta1 + dtheta * (static_cast<float>(i) / n);
                    const float ex = cx + cs * rxs * std::cos(t) - sn * rys * std::sin(t);
                    const float ey = cy + sn * rxs * std::cos(t) + cs * rys * std::sin(t);
                    ff.pts.push_back(vaml::Point{ ex, ey });
                }
                cur = p1;
                break;
            }
            case vaml::PathCommand::Close:
                ff.closed = true;
                cur = start;
                break;
            }
        }
        if (ff.pts.size() >= 2)
            out.push_back(std::move(ff));
    }
}

// Ear-clip triangulation of a SIMPLE polygon (exact — the authored path case).
// Accepts CW or CCW; drops a trailing point coincident with the first. Appends
// (a,b,c) triangle vertex triples to `tris`.
void tessellate_polygon(const std::vector<vaml::Point>& in,
                        std::vector<std::array<vaml::Point, 3>>& tris)
{
    std::vector<vaml::Point> v = in;
    // Remove a trailing duplicate of the first (a closed figure repeats it).
    while (v.size() >= 2)
    {
        const vaml::Point& a = v.front();
        const vaml::Point& b = v.back();
        if (std::fabs(a.x - b.x) < 1e-5f && std::fabs(a.y - b.y) < 1e-5f)
            v.pop_back();
        else
            break;
    }
    if (v.size() < 3)
        return;

    auto cross = [](const vaml::Point& a, const vaml::Point& b, const vaml::Point& c) {
        return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    };
    // Signed area to determine winding.
    double area2 = 0.0;
    for (std::size_t i = 0; i < v.size(); ++i)
    {
        const vaml::Point& p = v[i];
        const vaml::Point& q = v[(i + 1) % v.size()];
        area2 += static_cast<double>(p.x) * q.y - static_cast<double>(q.x) * p.y;
    }
    const bool ccw = area2 > 0.0;

    std::vector<int> idx(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) idx[i] = static_cast<int>(i);

    auto point_in_tri = [&](const vaml::Point& p, const vaml::Point& a,
                            const vaml::Point& b, const vaml::Point& c) {
        const float d1 = cross(a, b, p), d2 = cross(b, c, p), d3 = cross(c, a, p);
        const bool neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
        const bool pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
        return !(neg && pos);
    };

    int guard = static_cast<int>(v.size()) * static_cast<int>(v.size()) + 8;
    std::size_t i = 0;
    while (idx.size() > 3 && guard-- > 0)
    {
        const std::size_t n = idx.size();
        const vaml::Point& a = v[idx[(i + n - 1) % n]];
        const vaml::Point& b = v[idx[i % n]];
        const vaml::Point& c = v[idx[(i + 1) % n]];
        const float cr = cross(a, b, c);
        // A convex ear: same sign as the polygon winding and a non-degenerate area.
        const bool convex = ccw ? (cr > 1e-6f) : (cr < -1e-6f);
        bool ear = convex;
        if (ear)
        {
            for (std::size_t k = 0; k < n; ++k)
            {
                if (k == (i + n - 1) % n || k == i % n || k == (i + 1) % n)
                    continue;
                if (point_in_tri(v[idx[k]], a, b, c)) { ear = false; break; }
            }
        }
        if (ear)
        {
            tris.push_back({ a, b, c });
            idx.erase(idx.begin() + static_cast<std::ptrdiff_t>(i % n));
            i = (i == 0) ? 0 : i - 1;
        }
        else
        {
            i = (i + 1) % idx.size();
        }
    }
    if (idx.size() == 3)
        tris.push_back({ v[idx[0]], v[idx[1]], v[idx[2]] });
}

} // namespace

DrawingContextVk::DrawingContextVk(std::vector<DrawItem>& out) noexcept
    : sink_(&out)
{
    stack_.emplace_back();   // the base composition state (identity, opacity 1)
    groupStack_.emplace_back();
    groupStack_.back().isRoot = true;
}

DrawingContextVk::DrawingContextVk() noexcept
    : sink_(&owned_)
{
    stack_.emplace_back();
    groupStack_.emplace_back();
    groupStack_.back().isRoot = true;
}

// S1591 (Stage 3.7) — seal the current leaf run of the top content context as an
// alpha-1 leaf child (the "content" of the node is a sequence of such runs and
// PushOpacity group children, painted in order = z-order).
void DrawingContextVk::flush_leaf()
{
    GroupContext& c = groupStack_.back();
    if (!c.current.empty())
    {
        CompositeNode leaf;
        leaf.alpha = 1.0;
        leaf.items = std::move(c.current);
        c.current.clear();
        c.node.children.push_back(std::move(leaf));
    }
}

// S1591 (Stage 3.7) — the faithful recorded content tree (see the header). Called
// once, after Close(); it finalises any in-progress run and returns the ordered
// composition-node content. With no PushOpacity group it degenerates to a single
// leaf (items, no children, alpha 1) identical to the flat stream.
CompositeNode DrawingContextVk::content_root()
{
    // Defensive unwind of any unbalanced PushOpacity (WPF always balances; a
    // malformed sequence must still yield a coherent tree, never UB).
    while (groupStack_.size() > 1)
    {
        flush_leaf();
        GroupContext done = std::move(groupStack_.back());
        groupStack_.pop_back();
        groupStack_.back().node.children.push_back(std::move(done.node));
    }
    flush_leaf();

    CompositeNode root = std::move(groupStack_.back().node);
    root.alpha = 1.0;   // the element's VisualOpacity lives on the ELEMENT node, not here

    if (!usedOpacityGroup_)
    {
        // Collapse the single alpha-1 leaf into root.items so the flat consumers
        // (gather_local_items fast path) see exactly the flat content (children
        // empty). Byte-identical to the pre-3.7 content for non-push elements.
        if (root.children.size() == 1u && root.children[0].children.empty())
        {
            root.items = std::move(root.children[0].items);
            root.children.clear();
        }
    }
    return root;
}

void DrawingContextVk::push_item(DrawItem item)
{
    const State& s = state();
    // The accumulated model transform (composition-node SetTransform). An
    // identity transform is the DrawItem default — leaving it untouched keeps the
    // S206 identity fast path for the common no-PushTransform case.
    if (!is_transform_identity(s.transform))
    {
        item.model = s.transform;
    }
    // The active clip (composition-node SetClip), logical px.
    if (s.hasClip)
    {
        item.clipActive = true;
        item.clipX = s.clip.x;
        item.clipY = s.clip.y;
        item.clipW = s.clip.width;
        item.clipH = s.clip.height;
        // S1591 (item 1.5) — carry the Clip GEOMETRY region (ellipse), not only
        // its AABB, so the reference compositor masks to the true region (the same
        // contract `apply_element_render_state` honours for the Clip DP).
        if (s.clipShape == 1)
        {
            item.clipShape = 1;
            item.clipG0 = s.clipG0; item.clipG1 = s.clipG1;
            item.clipG2 = s.clipG2; item.clipG3 = s.clipG3;
        }
    }

    // S1591 (Stage 3.7) — the FAITHFUL per-push group content: record this item at
    // its LOCAL alpha (its OWN colour alpha, NOT folded by the push-stack opacity)
    // into the current content leaf run. The push opacity is a GROUP alpha carried
    // by the enclosing `CompositeNode` (see PushOpacity) and applied ONCE to the
    // flattened run at composite time — never folded per primitive (no
    // double-darkening on overlap). `item.a` here is the item's own straight alpha.
    groupStack_.back().current.push_back(item);

    // S1591 (Stage 3.4) — DEMOLISHED per-primitive fold. The flat stream carries
    // BASE alpha only; PushOpacity opacity is the GROUP's (the content tree
    // above), applied ONCE at composite time by the per-visual composite
    // (build_composition_tree -> composite_tree). The per-visual composite is the
    // SOLE opacity authority — no per-primitive double-darkening, no coexistence.
    sink_->push_back(item);
}

// --- Draw primitives --------------------------------------------------------

void DrawingContextVk::DrawRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                                     const vaml::Rect& rectangle)
{
    // The WPF fill/stroke split: the fill is one solid rect; a non-null pen brush
    // is one border rect (the S206 BorderRect pipeline).
    if (brush != nullptr)
    {
        push_item(solid_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                             to_color4(brush->color())));
    }
    if (pen.brush() != nullptr && pen.thickness() > 0.0)
    {
        const float minDim = std::min(rectangle.width, rectangle.height);
        const float t01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(pen.thickness()) / minDim, 0.0f, 1.0f)
            : 0.0f;
        push_item(border_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                              to_color4(pen.brush()->color()), t01, 0.0f, 0.0f));
    }
}

void DrawingContextVk::DrawRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                                     const vaml::Rect& rectangle, vaml::AnimationClock&)
{
    DrawRectangle(brush, pen, rectangle);
}

void DrawingContextVk::DrawRoundedRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                                            const vaml::Rect& rectangle, double radiusX,
                                            double radiusY)
{
    // WPF DrawRoundedRectangle FILLS a rounded region (a Border/Rectangle
    // background with CornerRadius>0) — not its square AABB. radius01 is the
    // corner radius normalised to 0.5*min edge.
    const float minDim = std::min(rectangle.width, rectangle.height);
    const float r01 = (minDim > 0.0f)
        ? std::clamp(static_cast<float>(std::max(radiusX, radiusY)) / (minDim * 0.5f),
                     0.0f, 1.0f)
        : 0.0f;
    if (brush != nullptr)
    {
        if (r01 > 0.0f)
            push_item(rounded_rect_item(rectangle.x, rectangle.y, rectangle.width,
                                        rectangle.height, r01, to_color4(brush->color())));
        else
            push_item(solid_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                                 to_color4(brush->color())));
    }
    if (pen.brush() != nullptr && pen.thickness() > 0.0)
    {
        const float t01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(pen.thickness()) / minDim, 0.0f, 1.0f)
            : 0.0f;
        push_item(border_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                              to_color4(pen.brush()->color()), t01, r01, 0.0f));
    }
}

void DrawingContextVk::DrawRoundedRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                                            const vaml::Rect& rectangle, double radiusX,
                                            double radiusY, vaml::AnimationClock&)
{
    DrawRoundedRectangle(brush, pen, rectangle, radiusX, radiusY);
}

void DrawingContextVk::DrawEllipse(vaml::Brush* brush, const vaml::Pen& pen,
                                   const vaml::Point& center, double radiusX, double radiusY)
{
    // S1591 (item D): the fill is a TRUE ellipse (ellipse_item, shape==1) that the
    // reference compositor rasters analytically; the stroke is a rounded-ring
    // border (r01==0.5). The only residual is the GPU fragment, which still fills
    // the quad (S482) — the reference (CPU) model is exact.
    const float x = center.x - static_cast<float>(radiusX);
    const float y = center.y - static_cast<float>(radiusY);
    const float w = static_cast<float>(radiusX) * 2.0f;
    const float h = static_cast<float>(radiusY) * 2.0f;
    if (brush != nullptr)
    {
        // S1591 (item D): a TRUE ellipse fill (the reference compositor rasters the
        // ellipse; the GPU quad path keeps the AABB — S482 fallback).
        push_item(ellipse_item(center.x, center.y, static_cast<float>(radiusX),
                               static_cast<float>(radiusY), to_color4(brush->color())));
    }
    if (pen.brush() != nullptr && pen.thickness() > 0.0)
    {
        const float minDim = std::min(w, h);
        const float t01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(pen.thickness()) / minDim, 0.0f, 1.0f)
            : 0.0f;
        push_item(border_rect(x, y, w, h, to_color4(pen.brush()->color()), t01, 0.5f, 0.0f));
    }
}

void DrawingContextVk::DrawEllipse(vaml::Brush* brush, const vaml::Pen& pen,
                                   const vaml::Point& center, double radiusX, double radiusY,
                                   vaml::AnimationClock&)
{
    DrawEllipse(brush, pen, center, radiusX, radiusY);
}

void DrawingContextVk::DrawGeometry(vaml::Brush* brush, const vaml::Pen& pen,
                                    const vaml::Geometry& geometry)
{
    // S1591 (item D) — RTTI-free dispatch on the stable virtual `geometry_kind()`
    // name (the effect_name() pattern), guarded by the exact-name check before the
    // static down-cast (gate 4: no dynamic_cast/typeid on the render path).
    const char* kind = geometry.geometry_kind();

    // GeometryGroup: draw each child geometry (WPF GeometryGroup.Children).
    if (std::strcmp(kind, "GeometryGroup") == 0)
    {
        const auto& grp = static_cast<const vaml::GeometryGroup&>(geometry);
        for (const auto& child : grp.children())
        {
            if (child)
                DrawGeometry(brush, pen, *child);
        }
        return;
    }

    // PathGeometry (Path / Polygon / Polyline / Line' DefiningGeometry): flatten
    // the MiniLanguage step stream and draw the TRUE shape — filled via ear-clip
    // triangles, stroked via capsule segments — instead of its AABB.
    if (std::strcmp(kind, "PathGeometry") == 0)
    {
        const auto& pg = static_cast<const vaml::PathGeometry&>(geometry);
        std::vector<FlatFigure> figs;
        flatten_path(pg, figs);

        if (brush != nullptr && !figs.empty())
        {
            std::vector<std::array<vaml::Point, 3>> tris;
            for (const FlatFigure& ff : figs)
                tessellate_polygon(ff.pts, tris);
            const Color4 c = to_color4(brush->color());
            for (const auto& t : tris)
                push_item(triangle_item(t[0].x, t[0].y, t[1].x, t[1].y,
                                        t[2].x, t[2].y, c));
        }
        if (pen.brush() != nullptr && pen.thickness() > 0.0)
        {
            const float half = static_cast<float>(pen.thickness()) * 0.5f;
            const Color4 c = to_color4(pen.brush()->color());
            for (const FlatFigure& ff : figs)
            {
                for (std::size_t i = 0; i + 1 < ff.pts.size(); ++i)
                    push_item(line_item(ff.pts[i].x, ff.pts[i].y,
                                        ff.pts[i + 1].x, ff.pts[i + 1].y, half, c));
                if (ff.closed && ff.pts.size() >= 2)
                    push_item(line_item(ff.pts.back().x, ff.pts.back().y,
                                        ff.pts.front().x, ff.pts.front().y, half, c));
            }
        }
        return;
    }

    // The geometry's axis-aligned local bounds (the AABB fallback for an unknown
    // geometry leaf — the authored bounds still draw, never silently dropped).
    const vaml::Rect b = geometry.bounds();

    // An ELLIPSE geometry rasterizes a TRUE ellipse, not its bounding box. A
    // RectangleGeometry's fill IS its bounds (handled by the `else` branch below).
    const bool isEllipse = std::strcmp(kind, "EllipseGeometry") == 0;

    if (brush != nullptr)
    {
        if (isEllipse)
        {
            const auto& eg = static_cast<const vaml::EllipseGeometry&>(geometry);
            const vaml::Point c = eg.center();
            push_item(ellipse_item(c.x, c.y,
                                   static_cast<float>(eg.radius_x()),
                                   static_cast<float>(eg.radius_y()),
                                   to_color4(brush->color())));
        }
        else
        {
            push_item(solid_rect(b.x, b.y, b.width, b.height, to_color4(brush->color())));
        }
    }
    if (pen.brush() != nullptr && pen.thickness() > 0.0)
    {
        const float minDim = std::min(b.width, b.height);
        const float t01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(pen.thickness()) / minDim, 0.0f, 1.0f)
            : 0.0f;
        // An EllipseGeometry OUTLINE is an elliptical stroke (r01=0.5, the same
        // rounding DrawEllipse uses — the WPF Ellipse shape strokes its
        // DefiningGeometry via DrawGeometry, so this is the real ellipse pen
        // path); a RectangleGeometry / other leaf strokes square corners (r01=0).
        const float r01 = isEllipse ? 0.5f : 0.0f;
        push_item(border_rect(b.x, b.y, b.width, b.height,
                              to_color4(pen.brush()->color()), t01, r01, 0.0f));
    }
}

void DrawingContextVk::DrawLine(const vaml::Pen& pen, const vaml::Point& point0,
                                const vaml::Point& point1)
{
    // A stroked segment. S1591 (item D): the sink carries the TRUE segment as a
    // capsule (shape==2), which the reference compositor rasters exactly
    // (distance-to-segment coverage) instead of the segment's bounding box. A
    // null-brush / zero-thickness pen strokes nothing (WPF: a null Pen brush
    // produces no ink), and a zero-length segment is skipped.
    if (pen.brush() == nullptr || pen.thickness() <= 0.0)
    {
        return;
    }
    if (point0.x == point1.x && point0.y == point1.y)
    {
        return; // zero-length segment draws nothing
    }
    const float half = static_cast<float>(pen.thickness()) * 0.5f;
    push_item(line_item(point0.x, point0.y, point1.x, point1.y, half,
                        to_color4(pen.brush()->color())));
}

void DrawingContextVk::DrawLine(const vaml::Pen& pen, const vaml::Point& point0,
                                const vaml::Point& point1, vaml::AnimationClock&)
{
    DrawLine(pen, point0, point1);
}

// --- Real backends (S1591 item D): text via S400/S409_1, image/video via the
// injected resolver (S640 image-atlas / live media) with a documented fallback.

void DrawingContextVk::emit_text_run(const std::string& text, double emSize,
                                     const vaml::Point& origin, const vaml::Color& color)
{
    // The text backend is the S202/S400/S409_1 path the render seam supplies.
    // Without it (headless: no atlas, no device font) there is no glyph tile to
    // sample — record nothing (the explicit backend-absent path; the LIVE host
    // always injects `resources_->hasText`).
    if (text.empty() || emSize <= 0.0 || resources_ == nullptr || !resources_->hasText)
    {
        return;
    }
    const TextRenderResources& tr = resources_->text;
    if (!quad::atlas_layout_valid(tr.layout) || !tr.layoutMetrics || !tr.glyphMetrics)
    {
        return;
    }

    const float fontSize = static_cast<float>(emSize);
    const vaml::TextLayoutPlan plan = vaml::text_layout_plan(
        text, fontSize, std::numeric_limits<float>::infinity(), tr.layoutMetrics);

    std::vector<DrawItem> glyphs;
    (void)build_text_glyph_items(plan, static_cast<float>(origin.y), tr.layout,
                                 tr.glyphMetrics, color, glyphs);

    // build_text_glyph_items places glyphs at the block-relative (gp.x, baseY+gp.y);
    // shift x by the element's ink origin, then fold the group state via push_item.
    for (DrawItem& g : glyphs)
    {
        g.x += static_cast<float>(origin.x);
        push_item(g);
    }
}

void DrawingContextVk::DrawTextInternal(vaml::FormattedText& formattedText, const vaml::Point& origin)
{
    // The WPF public-non-virtual DrawText forwards here (DrawingContext.cs:40).
    // The tint is the run's Foreground brush (null => the default opaque black).
    vaml::Color fg{ 0, 0, 0, 255 };
    if (const auto& brush = formattedText.foreground_brush())
    {
        fg = brush->color();
    }
    emit_text_run(formattedText.Text(), formattedText.font_size(), origin, fg);
}

void DrawingContextVk::DrawGlyphRun(vaml::Brush* foregroundBrush, vaml::GlyphRun& glyphRun)
{
    // WPF DrawGlyphRun: a pre-shaped run. Reconstruct its codepoint stream and
    // route through the same S400/S409_1 backend at the run's baseline origin.
    vaml::Color fg{ 0, 0, 0, 255 };
    if (foregroundBrush != nullptr)
    {
        fg = foregroundBrush->color();
    }
    const auto& chars = glyphRun.characters();
    const std::string text(chars.begin(), chars.end());
    emit_text_run(text, glyphRun.font_rendering_em_size(), glyphRun.baseline_origin(), fg);
}

void DrawingContextVk::DrawImage(vaml::ImageSource* imageSource, const vaml::Rect& rectangle)
{
    // WPF Image.OnRender only calls this with a real Source. Without a source
    // there is nothing to draw (Image.cs:246 `if (imageSource == null) return;`).
    if (imageSource == nullptr)
    {
        return;
    }
    if (resources_ != nullptr && resources_->image)
    {
        // The live backend resolves the source's atlas asset into real quad(s).
        std::vector<DrawItem> quads;
        resources_->image(imageSource, rectangle, quads);
        for (DrawItem& q : quads)
        {
            push_item(q);
        }
        return;
    }
    // No image backend: emit the DELIBERATE fallback glyph (a recognizable
    // "asset present, not decoded" marker — NEVER a silent blank, NEVER a crash;
    // the S640 fallback discipline). Real atlas sampling is the injected backend.
    push_item(solid_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                         Color4{ 0.80f, 0.80f, 0.80f, 0.55f }));
}

void DrawingContextVk::DrawImage(vaml::ImageSource* imageSource, const vaml::Rect& rectangle,
                                 vaml::AnimationClock&)
{
    DrawImage(imageSource, rectangle);
}

void DrawingContextVk::DrawDrawing(vaml::Drawing&)
{
    // The retained-Drawing raster is S482; recorded forward token.
}

void DrawingContextVk::DrawVideo(vaml::MediaPlayer* player, const vaml::Rect& rectangle)
{
    // WPF MediaElement.OnRender only calls this with a live player. Without one
    // there is nothing to draw (MediaElement.cs:726 `if (_helper.Player == null)
    // return;`).
    if (player == nullptr)
    {
        return;
    }
    if (resources_ != nullptr && resources_->video)
    {
        // The live backend supplies the decoded video frame quad(s).
        std::vector<DrawItem> quads;
        resources_->video(player, rectangle, quads);
        for (DrawItem& q : quads)
        {
            push_item(q);
        }
        return;
    }
    // No decode backend (MediaFoundation is the stripped mechanism): emit a solid
    // media-present quad at the element box so the video region is VISIBLE (never
    // a silent blank). The real frame raster is the injected live backend.
    push_item(solid_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                         Color4{ 0.0f, 0.0f, 0.0f, 1.0f }));
}

void DrawingContextVk::DrawVideo(vaml::MediaPlayer* player, const vaml::Rect& rectangle,
                                 vaml::AnimationClock&)
{
    DrawVideo(player, rectangle);
}

// --- Push/Pop state ---------------------------------------------------------

void DrawingContextVk::PushClip(const vaml::Geometry& clipGeometry)
{
    State next = state();
    next.hasClip = true;
    next.clip = clipGeometry.bounds();
    next.clipShape = 0;
    // S1591 (item 1.5) — WPF `Clip` is a Geometry, not its bounding rect. For an
    // EllipseGeometry, carry the true region (center + radii) so a PushClip'd
    // ellipse clips to the ellipse, not its AABB. RTTI-free: dispatch on the
    // stable virtual geometry_kind() name then static_cast (gate-4 clean — the
    // effect_name() discipline). A non-ellipse geometry keeps the AABB (rect).
    if (std::strcmp(clipGeometry.geometry_kind(), "EllipseGeometry") == 0)
    {
        const auto& eg = static_cast<const vaml::EllipseGeometry&>(clipGeometry);
        const vaml::Point c = eg.center();
        const double rx = eg.radius_x(), ry = eg.radius_y();
        if (rx > 0.0 && ry > 0.0)
        {
            next.clipShape = 1;
            next.clipG0 = c.x;
            next.clipG1 = c.y;
            next.clipG2 = static_cast<float>(rx);
            next.clipG3 = static_cast<float>(ry);
        }
    }
    stack_.push_back(next);
}

void DrawingContextVk::PushOpacityMask(vaml::Brush*)
{
    // A mask needs the offscreen mask substrate (S482 group compositing); the
    // state is pushed so the pairing Pop() stays balanced, but no mask is applied
    // to the recorded items yet. Recorded forward token.
    stack_.push_back(state());
}

void DrawingContextVk::PushOpacity(double opacity)
{
    // S1591 (Stage 3.4): the per-primitive opacity fold is DEMOLISHED — push a
    // balanced State frame (transform/clip only; opacity is no longer folded per
    // item) so Pop() stays paired, then open the faithful COMPOSITION GROUP.
    stack_.push_back(state());
    // S1591 (Stage 3.7) — open a real COMPOSITION GROUP. Seal the current leaf run
    // of the enclosing context (so items recorded BEFORE the push keep their place),
    // then push a new content context carrying the push alpha. Its content (drawn
    // now) becomes the group's runs; the group alpha is applied ONCE at composite
    // time (WPF `CompositionNode.SetAlpha`). Nested pushes multiply by nesting.
    usedOpacityGroup_ = true;
    flush_leaf();
    GroupContext g;
    g.node.alpha = opacity;
    g.isRoot = false;
    groupStack_.push_back(std::move(g));
}

void DrawingContextVk::PushOpacity(double opacity, vaml::AnimationClock&)
{
    PushOpacity(opacity);
}

void DrawingContextVk::PushTransform(const vaml::Transform& transform)
{
    State next = state();
    // The pushed transform composes INNER of the accumulated model (the pushed
    // transform applies first to the geometry, then the parent transform) — the
    // WPF composition-node nesting order.
    next.transform = multiply(state().transform, transform.matrix());
    stack_.push_back(next);
}

void DrawingContextVk::PushGuidelineSet(vaml::GuidelineSet&)
{
    stack_.push_back(state());   // pixel-snapping guidelines are a raster hint
}

void DrawingContextVk::PushGuidelineY1(double)
{
    stack_.push_back(state());
}

void DrawingContextVk::PushGuidelineY2(double, double)
{
    stack_.push_back(state());
}

void DrawingContextVk::PushEffect(vaml::BitmapEffect*, vaml::BitmapEffectInput*)
{
    // The legacy BitmapEffect substrate mirrors PushOpacityMask; balanced push.
    stack_.push_back(state());
}

void DrawingContextVk::Pop()
{
    if (stack_.size() > 1)
    {
        stack_.pop_back();
    }
    // S1591 (Stage 3.7) — close a PushOpacity group: seal its current leaf run, then
    // append the finished group (alpha + its own ordered runs) as a run of its
    // parent, preserving z-order (content before / inside / after a group paints in
    // record order). A Pop for a non-opacity push (PushClip/PushTransform/mask/
    // effect/guideline) has no group frame to close — guarded by the size check.
    if (groupStack_.size() > 1)
    {
        flush_leaf();
        GroupContext done = std::move(groupStack_.back());
        groupStack_.pop_back();
        groupStack_.back().node.children.push_back(std::move(done.node));
    }
}

void DrawingContextVk::Close()
{
    closed_ = true;
}

void DrawingContextVk::dispose()
{
    // The recorded items are kept (the caller reads them); only the transient
    // state stack is released. WPF Dispose tears down the recording surface.
    stack_.clear();
    stack_.emplace_back();
}

// --- The render driver seam (§2) -------------------------------------------

void render_element_to_items(vaml::UIElement& element, std::vector<DrawItem>& out,
                             const RenderResources* resources,
                             CompositeNode* contentOut)
{
    // The WPF render cycle (UIElement.Arrange, UIElement.cs:915-940):
    //
    //   if ((sizeChanged || RenderingInvalidated || firstArrange) && IsRenderable())
    //   {
    //       DrawingContext dc = RenderOpen();
    //       try { OnRender(dc); }
    //       finally { dc.Close(); RenderingInvalidated = false; }
    //   }
    //
    // Vaml rebuilds the DrawItem stream from scratch on every encode (a
    // stateless retained-model), so the `(sizeChanged || RenderingInvalidated ||
    // firstArrange)` retained-content freshness gate collapses to "record the
    // content of every RENDERABLE element". That is the correct equivalent: a
    // renderable element always yields its faithful OnRender output; the content
    // would only be reused verbatim by WPF's retained cache, producing an
    // identical DrawItem stream.
    //
    // The IsRenderable() gate is preserved EXACTLY (UIElement.cs:189-205 via
    // UIElement::is_renderable): false for NeverMeasured/NeverArranged, for a
    // Collapsed element (CoreFlags.IsCollapsed — Hidden is NOT collapsed and
    // therefore still renders), or for an invalid measure/arrange. A pruned
    // element records nothing (its content never runs).
    if (!element.is_renderable())
    {
        return;
    }

    DrawingContextVk dc(out);   // RenderOpen(): the concrete record surface
    dc.set_render_resources(resources); // S1591 (item E) injected backend (borrowed)
    element.RenderContent(dc);  // OnRender(dc): the subclass content body
    dc.Close();                 // commit the recorded content
    // S1591 (Stage 3.7) — hand back the faithful per-push group content tree when
    // the caller wants it (the per-visual composite path); the flat `out` stream
    // (per-primitive PushOpacity fold) is unchanged for the flat encoder.
    if (contentOut != nullptr)
    {
        *contentOut = dc.content_root();
    }
    element.clear_rendering_invalidated(); // RenderingInvalidated = false
}

} // namespace vaml::vulkan::ui
