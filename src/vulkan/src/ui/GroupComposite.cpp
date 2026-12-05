// GroupComposite.cpp — the S1591 (rev 10) group-compositing REFERENCE model.
// See GroupComposite.h for the WHY (WPF `Visual.UpdateOpacity ->
// DUCE.CompositionNode.SetAlpha`, Visual.cs:1301-1319) and the split. A pure,
// headless, straight-alpha software compositor over the S206 DrawItem stream
// that proves the WPF group-alpha contract (group != per-primitive on overlap;
// group == per-primitive when disjoint and at alpha 1.0).

#include <vaml/vulkan/ui/GroupComposite.h>

#include <vaml/core/Transform.h> // vaml::Matrix2D, is_transform_identity, transform_point

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

namespace vaml::vulkan::ui {
namespace {

// The AABB of an item's rectangle after its affine `model`. Exact for identity /
// translate / scale / axis-aligned; a documented AABB for a rotated quad (the
// group-ALPHA contract needs neither rotation nor curve AA — see the header).
struct FillRect
{
    float x0, y0, x1, y1;
};

FillRect item_fill_rect(const DrawItem& item, const vaml::Matrix2D& model) noexcept
{
    const float xs[4] = { item.x, item.x + item.w, item.x + item.w, item.x };
    const float ys[4] = { item.y, item.y,        item.y + item.h, item.y + item.h };
    if (is_transform_identity(model))
    {
        const float x0 = std::min(xs[0], xs[2]);
        const float x1 = std::max(xs[0], xs[2]);
        const float y0 = std::min(ys[0], ys[2]);
        const float y1 = std::max(ys[0], ys[2]);
        return { x0, y0, x1, y1 };
    }
    float minx = std::numeric_limits<float>::max(), miny = minx;
    float maxx = std::numeric_limits<float>::lowest(), maxy = maxx;
    for (int i = 0; i < 4; ++i)
    {
        float ox = 0.0f, oy = 0.0f;
        transform_point(model, xs[i], ys[i], ox, oy);
        minx = std::min(minx, ox); maxx = std::max(maxx, ox);
        miny = std::min(miny, oy); maxy = std::max(maxy, oy);
    }
    return { minx, miny, maxx, maxy };
}

// A hard, axis-aligned clip region in ROOT (buffer) coordinates — the flattened
// composition-node clip (`CompositionNode.SetClip`): every primitive of a
// clipped node's sub-tree is scissored to this region, applied AFTER the node
// transform (matching the live per-item `item.clipActive` root-space scissor).
struct Region
{
    bool  active = false;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
};

// The node properties that affect HOW content is RASTERIZED (`SetRenderOptions`
// EdgeMode, `SetGuidelineCollection`) — accumulated down the tree (a node's
// hint applies to its whole sub-tree, inherited by children that don't override).
struct RasterConfig
{
    bool aliased = false;                 // EdgeMode::Aliased -> no anti-aliasing
    const std::vector<double>* gx = nullptr; // X snapping guidelines (null -> none)
    const std::vector<double>* gy = nullptr; // Y snapping guidelines (null -> none)
};

// Snap a fill edge to the nearest guideline when within half a device pixel —
// the WPF pixel-snapping contract (VisualXSnappingGuidelines/YSnappingGuidelines,
// SetGuidelineCollection). Produces a crisp edge (no AA fringe at the edge).
float snap_edge(float e, const std::vector<double>* guides) noexcept
{
    if (guides == nullptr || guides->empty())
        return e;
    float best = e;
    float bestd = 0.5f; // only snap within half a pixel
    for (double g : *guides)
    {
        const float gv = static_cast<float>(g);
        const float d = std::fabs(e - gv);
        if (d < bestd) { bestd = d; best = gv; }
    }
    return best;
}

Region intersect_region(const Region& a, const Region& b) noexcept
{
    if (!a.active) return b;
    if (!b.active) return a;
    Region r;
    r.active = true;
    r.x0 = std::max(a.x0, b.x0);
    r.y0 = std::max(a.y0, b.y0);
    r.x1 = std::min(a.x1, b.x1);
    r.y1 = std::min(a.y1, b.y1);
    return r;
}

// Straight-alpha source-over of ONE item into the premultiplied float buffer,
// with its effective alpha `item.a * alphaScale * coverage`. Coverage is the
// fractional area of each pixel inside the (clip-intersected) fill rectangle —
// a real rectangular rasterizer (used by both the per-primitive and group arms).
void blend_item(float* px, int w, int h, const DrawItem& item, double alphaScale) noexcept
{
    if (w <= 0 || h <= 0)
        return;
    const double a = static_cast<double>(item.a) * alphaScale;
    if (a <= 0.0)
        return; // fully transparent -> nothing to blend

    FillRect fr = item_fill_rect(item, item.model);
    // Hard scissor: intersect the fill with the item's own clip (WPF clip is a
    // hard-edged region, applied before the group alpha).
    if (item.clipActive)
    {
        fr.x0 = std::max(fr.x0, item.clipX);
        fr.y0 = std::max(fr.y0, item.clipY);
        fr.x1 = std::min(fr.x1, item.clipX + item.clipW);
        fr.y1 = std::min(fr.y1, item.clipY + item.clipH);
    }
    if (fr.x1 <= fr.x0 || fr.y1 <= fr.y0)
        return; // empty coverage

    const int ix0 = std::max(0, static_cast<int>(std::floor(fr.x0)));
    const int iy0 = std::max(0, static_cast<int>(std::floor(fr.y0)));
    const int ix1 = std::min(w, static_cast<int>(std::ceil(fr.x1)));
    const int iy1 = std::min(h, static_cast<int>(std::ceil(fr.y1)));

    // S1591 (item D): a shape==1 item is a TRUE ellipse inscribed in its (model-
    // transformed) AABB, not a filled box. Analytic elliptical coverage (exact for
    // translate/scale; the AABB of a rotated ellipse — documented).
    const bool isEllipse = (item.shape == 1);
    const double ecx = 0.5 * (static_cast<double>(fr.x0) + static_cast<double>(fr.x1));
    const double ecy = 0.5 * (static_cast<double>(fr.y0) + static_cast<double>(fr.y1));
    const double erx = std::max(1e-6, 0.5 * (static_cast<double>(fr.x1) - static_cast<double>(fr.x0)));
    const double ery = std::max(1e-6, 0.5 * (static_cast<double>(fr.y1) - static_cast<double>(fr.y0)));

    const float r = item.r, g = item.g, b = item.b;
    for (int y = iy0; y < iy1; ++y)
    {
        const float py0 = static_cast<float>(y);
        const float py1 = py0 + 1.0f;
        const float cy = std::min(fr.y1, py1) - std::max(fr.y0, py0);
        if (cy <= 0.0f)
            continue;
        for (int x = ix0; x < ix1; ++x)
        {
            const float px0 = static_cast<float>(x);
            const float px1 = px0 + 1.0f;
            const float cx = std::min(fr.x1, px1) - std::max(fr.x0, px0);
            if (cx <= 0.0f)
                continue;
            double cov;
            if (isEllipse)
            {
                // Normalised radius at the pixel centre; soft 1px edge.
                const double dx = (static_cast<double>(px0) + 0.5 - ecx) / erx;
                const double dy = (static_cast<double>(py0) + 0.5 - ecy) / ery;
                const double nr = std::sqrt(dx * dx + dy * dy);
                cov = std::clamp((1.0 - nr) * std::min(erx, ery) + 0.5, 0.0, 1.0);
            }
            else
            {
                cov = static_cast<double>(cx) * static_cast<double>(cy); // <= 1
            }
            const double sa = a * cov;                 // effective source alpha
            if (sa <= 0.0)
                continue;
            float* d = px + (static_cast<std::size_t>(y) * w + x) * 4;
            const double inv = 1.0 - sa;
            d[0] = static_cast<float>(r * sa + d[0] * inv);
            d[1] = static_cast<float>(g * sa + d[1] * inv);
            d[2] = static_cast<float>(b * sa + d[2] * inv);
            d[3] = static_cast<float>(sa + d[3] * inv);
        }
    }
}

// Composite-node variant: blends ONE item whose effective model is
// `extraModel · item.model` (the node sub-tree transform `extraModel` composed
// over the item's own `model` — column-vector multiply applies the right operand
// first, so `item.model` maps item-local→node-local, then `extraModel` maps
// node-local→root), scissored additionally by the flattened node `region`
// (`CompositionNode.SetClip`) intersected with the item's own clip. `extraModel`
// is the product of the node and all its ancestors' SetTransform — the transform
// therefore reaches DESCENDANT items (a transformed parent moves its children),
// which per-leaf baking never did.
void blend_item_ex(float* px, int w, int h, const DrawItem& item, double alphaScale,
                   const vaml::Matrix2D& extraModel, const Region& region,
                   const RasterConfig& cfg) noexcept
{
    if (w <= 0 || h <= 0)
        return;
    const double a = static_cast<double>(item.a) * alphaScale;
    if (a <= 0.0)
        return;

    const vaml::Matrix2D eff = vaml::multiply(extraModel, item.model);
    FillRect fr = item_fill_rect(item, eff);
    // SetGuidelineCollection: snap the fill edges to the node's guidelines.
    fr.x0 = snap_edge(fr.x0, cfg.gx);
    fr.x1 = snap_edge(fr.x1, cfg.gx);
    fr.y0 = snap_edge(fr.y0, cfg.gy);
    fr.y1 = snap_edge(fr.y1, cfg.gy);
    if (item.clipActive)
    {
        fr.x0 = std::max(fr.x0, item.clipX);
        fr.y0 = std::max(fr.y0, item.clipY);
        fr.x1 = std::min(fr.x1, item.clipX + item.clipW);
        fr.y1 = std::min(fr.y1, item.clipY + item.clipH);
    }
    if (region.active)
    {
        fr.x0 = std::max(fr.x0, region.x0);
        fr.y0 = std::max(fr.y0, region.y0);
        fr.x1 = std::min(fr.x1, region.x1);
        fr.y1 = std::min(fr.y1, region.y1);
    }
    if (fr.x1 <= fr.x0 || fr.y1 <= fr.y0)
        return;

    const int ix0 = std::max(0, static_cast<int>(std::floor(fr.x0)));
    const int iy0 = std::max(0, static_cast<int>(std::floor(fr.y0)));
    const int ix1 = std::min(w, static_cast<int>(std::ceil(fr.x1)));
    const int iy1 = std::min(h, static_cast<int>(std::ceil(fr.y1)));

    const float r = item.r, g = item.g, b = item.b;
    for (int y = iy0; y < iy1; ++y)
    {
        const float py0 = static_cast<float>(y);
        const float py1 = py0 + 1.0f;
        const float cy = std::min(fr.y1, py1) - std::max(fr.y0, py0);
        if (cy <= 0.0f)
            continue;
        for (int x = ix0; x < ix1; ++x)
        {
            const float px0 = static_cast<float>(x);
            const float px1 = px0 + 1.0f;
            const float cx = std::min(fr.x1, px1) - std::max(fr.x0, px0);
            if (cx <= 0.0f)
                continue;
            double cov;
            if (item.shape == 1)
            {
                // S1591 (item D): a TRUE ellipse inscribed in the (composed) AABB,
                // not a filled box (exact for translate/scale; rotated-ellipse AABB).
                const double ecx = 0.5 * (static_cast<double>(fr.x0) + static_cast<double>(fr.x1));
                const double ecy = 0.5 * (static_cast<double>(fr.y0) + static_cast<double>(fr.y1));
                const double erx = std::max(1e-6, 0.5 * (static_cast<double>(fr.x1) - static_cast<double>(fr.x0)));
                const double ery = std::max(1e-6, 0.5 * (static_cast<double>(fr.y1) - static_cast<double>(fr.y0)));
                const double dx = (static_cast<double>(px0) + 0.5 - ecx) / erx;
                const double dy = (static_cast<double>(py0) + 0.5 - ecy) / ery;
                const double nr = std::sqrt(dx * dx + dy * dy);
                cov = std::clamp((1.0 - nr) * std::min(erx, ery) + 0.5, 0.0, 1.0);
            }
            else
            {
                cov = static_cast<double>(cx) * static_cast<double>(cy);
            }
            // SetRenderOptions EdgeMode::Aliased: no anti-aliasing — every pixel
            // is fully inside or fully outside (coverage thresholded to 0/1).
            if (cfg.aliased)
                cov = (cov >= 0.5) ? 1.0 : 0.0;
            const double sa = a * cov;
            if (sa <= 0.0)
                continue;
            float* d = px + (static_cast<std::size_t>(y) * w + x) * 4;
            const double inv = 1.0 - sa;
            d[0] = static_cast<float>(r * sa + d[0] * inv);
            d[1] = static_cast<float>(g * sa + d[1] * inv);
            d[2] = static_cast<float>(b * sa + d[2] * inv);
            d[3] = static_cast<float>(sa + d[3] * inv);
        }
    }
}

} // namespace

CompositeBuffer::CompositeBuffer(int width, int height)
    : w_(std::max(0, width)), h_(std::max(0, height))
    , px_(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_) * 4u, 0.0f)
{
}

void CompositeBuffer::clear(Rgba8 c) noexcept
{
    const float a = static_cast<float>(c.a) / 255.0f;
    const float r = static_cast<float>(c.r) / 255.0f * a; // premultiplied
    const float g = static_cast<float>(c.g) / 255.0f * a;
    const float b = static_cast<float>(c.b) / 255.0f * a;
    for (std::size_t i = 0; i < px_.size(); i += 4u)
    {
        px_[i + 0] = r;
        px_[i + 1] = g;
        px_[i + 2] = b;
        px_[i + 3] = a;
    }
}

Rgba8 CompositeBuffer::pixel(int x, int y) const noexcept
{
    if (x < 0 || y < 0 || x >= w_ || y >= h_)
        return Rgba8{ 0, 0, 0, 0 };
    const float* p = px_.data() + (static_cast<std::size_t>(y) * w_ + x) * 4;
    const float a = p[3];
    if (a <= 0.0f)
        return Rgba8{ 0, 0, 0, 0 };
    auto to8 = [](float v01) -> std::uint8_t {
        const float v = std::clamp(v01 * 255.0f + 0.5f, 0.0f, 255.0f);
        return static_cast<std::uint8_t>(v);
    };
    return Rgba8{ to8(p[0] / a), to8(p[1] / a), to8(p[2] / a), to8(a) };
}

void rasterize_items(const std::vector<DrawItem>& items, CompositeBuffer& out)
{
    for (const DrawItem& item : items)
    {
        if (ui_item_degenerate(item))
            continue; // mirror the S206 skip rule (no renderable geometry)
        blend_item(out.px_.data(), out.w_, out.h_, item, /*alphaScale=*/1.0);
    }
}

void composite_per_primitive(const std::vector<DrawItem>& items, double groupAlpha,
                             CompositeBuffer& out)
{
    for (const DrawItem& item : items)
    {
        if (ui_item_degenerate(item))
            continue;
        // PER-PRIMITIVE: the group alpha multiplies EACH primitive's alpha — the
        // exact live-encoder model (`item.a *= effectiveOpacity`). Overlap
        // double-blends; this is the behaviour the group model is measured against.
        blend_item(out.px_.data(), out.w_, out.h_, item, groupAlpha);
    }
}

void composite_group(const std::vector<DrawItem>& items, double groupAlpha,
                     CompositeBuffer& out)
{
    // GROUP: rasterize the items at their LOCAL alpha into a private offscreen
    // layer (overlapping primitives blend against EACH OTHER here), then blend
    // that ONE layer onto `out` with groupAlpha applied ONCE — WPF
    // DUCE.CompositionNode.SetAlpha (Visual.cs:1315).
    CompositeBuffer layer(out.width(), out.height());
    rasterize_items(items, layer); // local alpha; layer holds premultiplied RGBA

    if (groupAlpha <= 0.0)
        return; // an invisible group contributes nothing

    const std::size_t n = static_cast<std::size_t>(out.w_) * static_cast<std::size_t>(out.h_);
    for (std::size_t i = 0; i < n; ++i)
    {
        const float* s = layer.px_.data() + i * 4;
        const double sa = static_cast<double>(s[3]) * groupAlpha; // premult alpha scaled once
        if (sa <= 0.0)
            continue;
        float* d = out.px_.data() + i * 4;
        const double inv = 1.0 - sa;
        // The layer is premultiplied, so scaling by groupAlpha scales rgb AND a.
        d[0] = static_cast<float>(s[0] * groupAlpha + d[0] * inv);
        d[1] = static_cast<float>(s[1] * groupAlpha + d[1] * inv);
        d[2] = static_cast<float>(s[2] * groupAlpha + d[2] * inv);
        d[3] = static_cast<float>(s[3] * groupAlpha + d[3] * inv);
    }
}

void composite_tree(const CompositeNode& root, CompositeBuffer& out)
{
    // Faithful WPF `DUCE.CompositionNode` tree (Visual.cs RenderRecursive: content
    // attached per node via RenderContent, children nested via InsertChildAt, the
    // node alpha via SetAlpha, the node transform via SetTransform, the node clip
    // via SetClip). Recursive: each node composes its SetTransform into its
    // sub-tree and turns its SetClip into a root-space region scissor, flattens
    // its own content + its already-composited children into a private layer,
    // applies its SetEffect/SetAlphaMask/SetAlpha, then blends that layer onto its
    // parent. Porter-Duff source-over is associative, so a node layer blended at
    // alpha 1.0 is bit-identical to direct emission — the leaf fast path.
    //
    // `accumModel` maps node-local -> root (product of every ancestor's
    // SetTransform); `parentRegion` is the root-space clip from every ancestor's
    // SetClip; `parentCfg` is the accumulated raster hints (SetRenderOptions
    // EdgeMode + SetGuidelineCollection) inherited from ancestors.

    // Cast a DropShadow of the WHOLE flattened sub-tree (SetEffect on the node's
    // raster): derive a sharp silhouette from the layer's alpha, offset + tint,
    // draw it BEHIND the content (the existing vertical slice; the Gaussian blur
    // is S1593/S482/S483). Because it is derived from the FLATTENED layer, a node
    // effect reaches descendant content too (a per-element content shadow never
    // could). Operates on premultiplied float buffers.
    auto drop_shadow_under = [](CompositeBuffer& layer, float dx, float dy,
                                float r, float g, float b, float aTint) {
        const int w = layer.w_, h = layer.h_;
        if (w <= 0 || h <= 0)
            return;
        CompositeBuffer content = layer;                 // the flattened content
        std::fill(layer.px_.begin(), layer.px_.end(), 0.0f); // shadow destination
        const int odx = static_cast<int>(std::lround(dx));
        const int ody = static_cast<int>(std::lround(dy));
        // 1) cast the shadow silhouette from the content alpha.
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float ca = content.px_[(static_cast<std::size_t>(y) * w + x) * 4 + 3];
                if (ca <= 0.0f)
                    continue;
                const int sx = x + odx, sy = y + ody;
                if (sx < 0 || sy < 0 || sx >= w || sy >= h)
                    continue;
                const double sa = static_cast<double>(ca) * static_cast<double>(aTint);
                if (sa <= 0.0)
                    continue;
                float* d = layer.px_.data() + (static_cast<std::size_t>(sy) * w + sx) * 4;
                const double inv = 1.0 - sa;
                d[0] = static_cast<float>(r * sa + d[0] * inv);
                d[1] = static_cast<float>(g * sa + d[1] * inv);
                d[2] = static_cast<float>(b * sa + d[2] * inv);
                d[3] = static_cast<float>(sa + d[3] * inv);
            }
        // 2) content OVER shadow (shadow paints behind the element).
        const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
        for (std::size_t i = 0; i < n; ++i)
        {
            const float* s = content.px_.data() + i * 4;
            const double sa = s[3];
            if (sa <= 0.0)
                continue;
            float* d = layer.px_.data() + i * 4;
            const double inv = 1.0 - sa;
            d[0] = static_cast<float>(s[0] + d[0] * inv);
            d[1] = static_cast<float>(s[1] + d[1] * inv);
            d[2] = static_cast<float>(s[2] + d[2] * inv);
            d[3] = static_cast<float>(s[3] + d[3] * inv);
        }
    };

    std::function<void(const CompositeNode&, CompositeBuffer&,
                       const vaml::Matrix2D&, const Region&, const RasterConfig&)> compose =
        [&](const CompositeNode& node, CompositeBuffer& dst,
            const vaml::Matrix2D& accumModel, const Region& parentRegion,
            const RasterConfig& parentCfg)
    {
        // node-local -> root: apply node.transform (local->parent), THEN node.offset
        // (SetOffset — a parent-space translation applied AFTER the transform, WPF
        // TransformToOuterSpace), THEN accumModel (parent->root). multiply(a,b)
        // applies b first, so nodeToRoot = accum · (T(offset) · transform).
        const vaml::Matrix2D offsetM =
            vaml::Matrix2D::translation(node.offsetX, node.offsetY);
        const vaml::Matrix2D nodeToRoot =
            vaml::multiply(accumModel, vaml::multiply(offsetM, node.transform));

        // Flattened node clip (root space): ancestor region ∩ this node's SetClip.
        Region region = parentRegion;
        if (node.clipActive)
        {
            Region r;
            r.active = true;
            r.x0 = node.clipX;
            r.y0 = node.clipY;
            r.x1 = node.clipX + node.clipW;
            r.y1 = node.clipY + node.clipH;
            region = intersect_region(region, r);
        }
        // SetScrollableAreaClip — a Rect? hard scissor over the flattened sub-tree
        // in the node's OUTER (root) space (applied after transform+offset). In the
        // reference model it is the same root-space region scissor as SetClip.
        if (node.scrollClipActive)
        {
            Region r;
            r.active = true;
            r.x0 = node.scX;
            r.y0 = node.scY;
            r.x1 = node.scX + node.scW;
            r.y1 = node.scY + node.scH;
            region = intersect_region(region, r);
        }

        // SetRenderOptions / SetGuidelineCollection: raster hints accumulate down
        // the tree (a node's hint applies to its whole sub-tree; a child overrides
        // where it sets its own).
        RasterConfig cfg = parentCfg;
        if (node.edgeModeAliased)
            cfg.aliased = true;
        if (!node.guidelinesX.empty())
            cfg.gx = &node.guidelinesX;
        if (!node.guidelinesY.empty())
            cfg.gy = &node.guidelinesY;

        const bool needsLayer = (node.alpha != 1.0) || !node.children.empty()
                                || node.alphaMaskActive || node.effectActive;
        if (!needsLayer)
        {
            // Leaf at full alpha, no mask/effect/children: content emits directly
            // (no group layer) with its composed transform + raster hints.
            for (const DrawItem& item : node.items)
            {
                if (ui_item_degenerate(item))
                    continue;
                blend_item_ex(dst.px_.data(), dst.w_, dst.h_, item, 1.0, nodeToRoot, region, cfg);
            }
            return;
        }

        // The node's private layer: own content first (behind), then child nodes
        // on top (Visual.cs class doc: "content ... always behind ... children").
        CompositeBuffer layer(dst.width(), dst.height());
        for (const DrawItem& item : node.items)
        {
            if (ui_item_degenerate(item))
                continue;
            blend_item_ex(layer.px_.data(), layer.w_, layer.h_, item, 1.0, nodeToRoot, region, cfg);
        }
        for (const CompositeNode& child : node.children)
            compose(child, layer, nodeToRoot, region, cfg);

        // SetEffect: applied to the FLATTENED sub-tree raster ONCE (content +
        // children), behind it. effectKind 1 = DropShadow (sharp silhouette);
        // effectKind 2 = Blur = passthrough here (offscreen blur is S1593/S482/S483).
        if (node.effectActive && node.effectKind == 1)
            drop_shadow_under(layer, node.eDx, node.eDy, node.eR, node.eG, node.eB, node.eA);

        // SetAlphaMask: modulate the flattened sub-tree alpha ONCE (uniform
        // coverage; a per-pixel brush mask is the S482/S483 raster).
        if (node.alphaMaskActive)
        {
            const float cov = std::clamp(node.alphaMaskCoverage, 0.0f, 1.0f);
            const std::size_t n = static_cast<std::size_t>(layer.w_) * static_cast<std::size_t>(layer.h_);
            for (std::size_t i = 0; i < n * 4; ++i)
                layer.px_[i] *= cov; // premultiplied: scale rgb AND a
        }

        if (node.alpha <= 0.0)
            return; // an invisible node contributes nothing to its parent

        // Apply THIS node's alpha ONCE to the whole flattened sub-tree and blend
        // onto the parent — `CompositionNode.SetAlpha` on the node's sub-tree.
        const std::size_t n = static_cast<std::size_t>(dst.w_) * static_cast<std::size_t>(dst.h_);
        for (std::size_t i = 0; i < n; ++i)
        {
            const float* s = layer.px_.data() + i * 4;
            const double sa = static_cast<double>(s[3]) * node.alpha;
            if (sa <= 0.0)
                continue;
            float* d = dst.px_.data() + i * 4;
            const double inv = 1.0 - sa;
            d[0] = static_cast<float>(s[0] * node.alpha + d[0] * inv);
            d[1] = static_cast<float>(s[1] * node.alpha + d[1] * inv);
            d[2] = static_cast<float>(s[2] * node.alpha + d[2] * inv);
            d[3] = static_cast<float>(s[3] * node.alpha + d[3] * inv);
        }
    };
    compose(root, out, vaml::Matrix2D::identity(), Region{}, RasterConfig{});
}

} // namespace vaml::vulkan::ui 
