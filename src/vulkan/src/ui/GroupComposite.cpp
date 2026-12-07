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
    // S1591 (item 1.5) — the clip REGION shape inside the AABB: 0 = rect (the
    // AABB itself), 1 = ellipse inscribed in it (center (ecx,ecy), radii (erx,ery)
    // in root space), 2 = arbitrary PATH (flattened contours + fill rule, S482b).
    // WPF `Clip` is a Geometry; the region is honored, not just its bounding rect.
    int   shape = 0;
    float ecx = 0.0f, ecy = 0.0f, erx = 0.0f, ery = 0.0f;
    // S482b — the flattened path-clip contours (borrowed from the node; stable for
    // the duration of composite_tree) + its fill rule. Used when shape == 2.
    const std::vector<std::vector<vaml::Point>>* pathContours = nullptr;
    bool  pathNonzero = false;
};

// S1591 (S482b) — point-in-path test with the WPF fill rule (MilFillMode:
// Winding=Nonzero / Alternate=EvenOdd; scanner.cpp ClassifyWinding/ClassifyAlternate).
// Returns true when (px,py) lies inside the filled region of the union of the
// closed contours under `nonzero`. The pixel-centre binary sample mirrors the
// fill tessellator's coverage (tri_coverage): a partitioned fill covers fully and
// the exterior/holes stay 0.
bool path_point_inside(float px, float py,
                       const std::vector<std::vector<vaml::Point>>& contours,
                       bool nonzero) noexcept
{
    int winding = 0;    // signed winding number (Nonzero)
    int crossings = 0;  // unsigned crossing count (EvenOdd)
    for (const auto& c : contours)
    {
        const std::size_t n = c.size();
        if (n < 2u)
            continue;
        for (std::size_t i = 0, j = n - 1; i < n; j = i++)
        {
            const vaml::Point& a = c[j];   // previous vertex
            const vaml::Point& b = c[i];   // current vertex
            const bool aAbove = (a.y > py);
            const bool bAbove = (b.y > py);
            if (aAbove == bAbove)
                continue;                  // edge does not straddle the scan line
            // x of the edge at y == py (the crossing point).
            const double dy = static_cast<double>(b.y) - static_cast<double>(a.y);
            const double xint = (dy != 0.0)
                ? static_cast<double>(b.x - a.x) * (static_cast<double>(py) - a.y) / dy
                      + static_cast<double>(a.x)
                : static_cast<double>(a.x);
            if (static_cast<double>(px) < xint)   // crossing lies to the +x ray
            {
                ++crossings;
                if (b.y > a.y) ++winding;      // upward edge (CCW for standard order)
                else           --winding;      // downward edge
            }
        }
    }
    if (nonzero)
        return winding != 0;
    return (crossings & 1) != 0;
}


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
    // S1591 (item 1.5): the region SHAPE — if either intersecting clip is an
    // ellipse, the intersection is elliptical. Prefer the NEWLY-added `b` clip
    // (the tighter inner clip) when it is elliptical, else keep `a`'s ellipse.
    if (b.shape == 1)
    {
        r.shape = 1; r.ecx = b.ecx; r.ecy = b.ecy; r.erx = b.erx; r.ery = b.ery;
    }
    else if (a.shape == 1)
    {
        r.shape = 1; r.ecx = a.ecx; r.ecy = a.ecy; r.erx = a.erx; r.ery = a.ery;
    }
    // S482b — an arbitrary PATH region: prefer the tighter inner clip `b`, else `a`.
    if (b.shape == 2)
    {
        r.shape = 2; r.pathContours = b.pathContours; r.pathNonzero = b.pathNonzero;
    }
    else if (a.shape == 2)
    {
        r.shape = 2; r.pathContours = a.pathContours; r.pathNonzero = a.pathNonzero;
    }
    return r;
}

// S1591 (item D) — TRUE-shape coverage helpers for the tessellation primitives.
// `point_seg_dist` = distance from a point to a segment (the capsule stroke raster,
// shape==2); `tri_coverage` = fractional coverage of a pixel by a triangle
// (barycentric/half-plane, shape==3) — a filled PathGeometry/Polygon/Polyline
// lowers to these EXACTLY instead of drawing its bounding box.
float point_seg_dist(float px, float py, float ax, float ay, float bx, float by) noexcept
{
    const float vx = bx - ax, vy = by - ay;
    const float wx = px - ax, wy = py - ay;
    const float c1 = vx * wx + vy * wy;
    if (c1 <= 0.0f)
        return std::sqrt(wx * wx + wy * wy);
    const float c2 = vx * vx + vy * vy;
    if (c2 <= c1)
    {
        const float dx = px - bx, dy = py - by;
        return std::sqrt(dx * dx + dy * dy);
    }
    const float t = c1 / c2;
    const float ex = ax + t * vx - px, ey = ay + t * vy - py;
    return std::sqrt(ex * ex + ey * ey);
}

float tri_coverage(float px, float py,
                   float ax, float ay, float bx, float by, float cx, float cy) noexcept
{
    const float e0 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
    const float e1 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
    const float e2 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
    const bool inside = (e0 >= 0.0f && e1 >= 0.0f && e2 >= 0.0f)
                        || (e0 <= 0.0f && e1 <= 0.0f && e2 <= 0.0f);
    // S482: a FILLED path is tessellated into MANY triangles (bands) that
    // partition the SAME region. WPF resolves the fill-rule coverage ONCE on the
    // CPU scan converter; in this per-item source-over model the faithful
    // counterpart is a PIXEL-CENTRE (binary) sample: a pixel centre lies inside
    // exactly ONE tessellation triangle of a non-overlapping partition, so it is
    // fully covered — adjacent same-colour triangles of the partition do NOT
    // double-blend / under-cover at their shared edges (which a soft per-edge
    // feather would cause: 0.75 at every interior diagonal/band boundary). The
    // interior of a hole / the exterior is covered by NO triangle -> 0.
    return inside ? 1.0f : 0.0f;
}

// S1591 (item D) — signed distance from (px,py) to a rounded box [x0,x1]x[y0,y1]
// with corner radius r (negative inside). The IQ rounded-box SDF; r=0 degenerates
// to the plain axis-aligned box. Used for the BORDER RING raster (a Border /
// Rectangle / RoundedRectangle stroke is the ring between the outer and inset
// rounded boxes, NOT a filled rectangle — WPF strokes a stated band).
float rounded_box_sdf(float px, float py, float x0, float y0, float x1, float y1,
                      float r) noexcept
{
    const float half_w = 0.5f * (x1 - x0);
    const float half_h = 0.5f * (y1 - y0);
    r = std::clamp(r, 0.0f, std::min(half_w, half_h));
    const float cx = 0.5f * (x0 + x1);
    const float cy = 0.5f * (y0 + y1);
    const float bx = half_w - r;
    const float by = half_h - r;
    const float qx = std::fabs(px - cx) - bx;
    const float qy = std::fabs(py - cy) - by;
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    const float outside = std::sqrt(ox * ox + oy * oy);
    const float inside = std::min(std::max(qx, qy), 0.0f);
    return outside + inside - r;
}

// Fractional coverage of a BORDER RING: the outer rounded box minus the inner
// rounded box inset by `thickness01*minDim`, with corner radius `radius01*0.5*minDim`
// (the S206 border seam: thickness01 = width/edge, radius01 = corner rounding).
// Coverage is 1 in the band, 0 in the interior hole and outside the box, with a
// soft ~1px anti-aliased edge — a stated stroke, never the whole fill.
float border_ring_cov(float px, float py, const FillRect& g, float minDim,
                      float radius01, float thickness01) noexcept
{
    if (minDim <= 0.0f)
        return 0.0f;
    const float t = thickness01 * minDim;          // stroke width in px
    const float r = radius01 * 0.5f * minDim;      // corner radius in px
    const float outer = std::clamp(0.5f - rounded_box_sdf(px, py, g.x0, g.y0, g.x1, g.y1, r),
                                   0.0f, 1.0f);
    float inner = 0.0f;
    if (g.x1 - 2.0f * t > g.x0 && g.y1 - 2.0f * t > g.y0)
    {
        const float ir = std::max(0.0f, r - t);
        inner = std::clamp(0.5f - rounded_box_sdf(px, py, g.x0 + t, g.y0 + t,
                                                  g.x1 - t, g.y1 - t, ir), 0.0f, 1.0f);
    }
    return std::clamp(outer - inner, 0.0f, 1.0f);
}

// Fractional coverage of a FILLED rounded box [x0,x1]x[y0,y1] with corner radius
// r (px) — the `DrawRoundedRectangle` FILL raster (shape==4): a Border/rectangle
// background with CornerRadius>0 fills a rounded region, not its square AABB.
// Coverage is 1 strictly inside, 0 outside, soft ~1px anti-aliased edge.
float rounded_box_cov(float px, float py, const FillRect& b, float r) noexcept
{
    return std::clamp(0.5f - rounded_box_sdf(px, py, b.x0, b.y0, b.x1, b.y1, r),
                      0.0f, 1.0f);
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
    const FillRect geo = fr;   // UNCLIPPED geometry box — the border ring's true box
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
    // S1591 (item 1.5): the item's own clip is an ELLIPSE region (not just its
    // AABB) — mask each pixel by the true clip region inside the AABB scissor.
    const bool clipEllipse = (item.clipActive && item.clipShape == 1);
    // shape==2 (line capsule) / shape==3 (triangle): transform their vertices by
    // the item model so the coverage is computed in the SAME space as `fr`.
    const bool isLine = (item.shape == 2);
    const bool isTri  = (item.shape == 3);
    float lax = 0.0f, lay = 0.0f, lbx = 0.0f, lby = 0.0f;
    float tax = 0.0f, tay = 0.0f, tbx = 0.0f, tby = 0.0f, tcx = 0.0f, tcy = 0.0f;
    const float thalf = item.g4;
    if (isLine)
    {
        transform_point(item.model, item.g0, item.g1, lax, lay);
        transform_point(item.model, item.g2, item.g3, lbx, lby);
    }
    else if (isTri)
    {
        transform_point(item.model, item.g0, item.g1, tax, tay);
        transform_point(item.model, item.g2, item.g3, tbx, tby);
        transform_point(item.model, item.g4, item.g5, tcx, tcy);
    }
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
            if (isLine)
            {
                // Distance-to-segment capsule coverage (a TRUE stroked segment).
                const float d = point_seg_dist(px0 + 0.5f, py0 + 0.5f, lax, lay, lbx, lby);
                cov = std::clamp(static_cast<double>(thalf + 0.5f - d), 0.0, 1.0);
            }
            else if (isTri)
            {
                // Barycentric/half-plane triangle coverage (a tessellated filled path).
                cov = static_cast<double>(tri_coverage(px0 + 0.5f, py0 + 0.5f,
                                                       tax, tay, tbx, tby, tcx, tcy));
            }
            else if (isEllipse)
            {
                // Normalised radius at the pixel centre; soft 1px edge.
                const double dx = (static_cast<double>(px0) + 0.5 - ecx) / erx;
                const double dy = (static_cast<double>(py0) + 0.5 - ecy) / ery;
                const double nr = std::sqrt(dx * dx + dy * dy);
                cov = std::clamp((1.0 - nr) * std::min(erx, ery) + 0.5, 0.0, 1.0);
            }
            else if (item.kind == DrawItemKind::BorderRect)
            {
                // S1591 (item D): a BORDER is a RING (outer rounded box minus the
                // inset rounded box), NOT a filled rectangle — a Border / Rectangle /
                // RoundedRectangle STROKE inks only its thickness band, leaving the
                // interior to the element's fill. Previously the reference filled the
                // whole box (hiding the fill / inverting the border); the true ring
                // honours thickness01 + radius01.
                const float gmin = std::min(geo.x1 - geo.x0, geo.y1 - geo.y0);
                cov = static_cast<double>(border_ring_cov(px0 + 0.5f, py0 + 0.5f, geo,
                                                          gmin, item.radius01, item.thickness01));
            }
            else if (item.shape == 4)
            {
                // S1591 (item D): a `DrawRoundedRectangle` FILL (Border/Rectangle
                // background with CornerRadius>0) is a rounded region, not its
                // square AABB. radius01 is the corner radius / (0.5*min edge).
                const float gmin = std::min(geo.x1 - geo.x0, geo.y1 - geo.y0);
                const float rr = item.radius01 * 0.5f * gmin;
                cov = static_cast<double>(rounded_box_cov(px0 + 0.5f, py0 + 0.5f, geo, rr));
            }
            else
            {
                cov = static_cast<double>(cx) * static_cast<double>(cy); // <= 1
            }
            // S1591 (item 1.5): an ELLIPSE clip masks the pixel by the true clip
            // region (center+radii in ROOT space), not the AABB — the corner
            // pixels outside the ellipse are cut. Soft 1px edge, matching the
            // fill-ellipse coverage.
            if (clipEllipse)
            {
                const double cdx = (static_cast<double>(px0) + 0.5 - static_cast<double>(item.clipG0))
                                   / static_cast<double>(std::max(1e-6f, item.clipG2));
                const double cdy = (static_cast<double>(py0) + 0.5 - static_cast<double>(item.clipG1))
                                   / static_cast<double>(std::max(1e-6f, item.clipG3));
                const double cnr = std::sqrt(cdx * cdx + cdy * cdy);
                const double cmask = std::clamp((1.0 - cnr)
                                                * static_cast<double>(std::min(item.clipG2, item.clipG3))
                                                + 0.5, 0.0, 1.0);
                cov *= cmask;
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
    const FillRect geo = fr;   // snapped, UNCLIPPED geometry box — the border ring's box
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
            else if (item.shape == 2)
            {
                // A stroked line segment (capsule) — distance to the (composed) segment.
                float ax, ay, bx, by;
                transform_point(eff, item.g0, item.g1, ax, ay);
                transform_point(eff, item.g2, item.g3, bx, by);
                const float d = point_seg_dist(px0 + 0.5f, py0 + 0.5f, ax, ay, bx, by);
                cov = std::clamp(static_cast<double>(item.g4 + 0.5f - d), 0.0, 1.0);
            }
            else if (item.shape == 3)
            {
                // A tessellated filled-path triangle — barycentric/half-plane coverage.
                float ax, ay, bx, by, ccx, ccy;
                transform_point(eff, item.g0, item.g1, ax, ay);
                transform_point(eff, item.g2, item.g3, bx, by);
                transform_point(eff, item.g4, item.g5, ccx, ccy);
                cov = static_cast<double>(tri_coverage(px0 + 0.5f, py0 + 0.5f,
                                                       ax, ay, bx, by, ccx, ccy));
            }
            else if (item.kind == DrawItemKind::BorderRect)
            {
                // S1591 (item D): a Border/Rectangle/RoundedRectangle STROKE rasters
                // its true RING (thickness01 band, radius01 corners) through the
                // composition-node tree too — never a filled box. Uses the snapped,
                // unclipped geometry box `geo` so a node clip only culls, never moves
                // the band.
                const float gmin = std::min(geo.x1 - geo.x0, geo.y1 - geo.y0);
                cov = static_cast<double>(border_ring_cov(px0 + 0.5f, py0 + 0.5f, geo,
                                                          gmin, item.radius01, item.thickness01));
            }
            else if (item.shape == 4)
            {
                // S1591 (item D): a `DrawRoundedRectangle` FILL (Border/Rectangle
                // background with CornerRadius>0) is a rounded region, not its
                // square AABB. radius01 is the corner radius / (0.5*min edge).
                const float gmin = std::min(geo.x1 - geo.x0, geo.y1 - geo.y0);
                const float rr = item.radius01 * 0.5f * gmin;
                cov = static_cast<double>(rounded_box_cov(px0 + 0.5f, py0 + 0.5f, geo, rr));
            }
            else
            {
                cov = static_cast<double>(cx) * static_cast<double>(cy);
            }
            // SetRenderOptions EdgeMode::Aliased: no anti-aliasing — every pixel
            // is fully inside or fully outside (coverage thresholded to 0/1).
            // S1591 (item 1.5): honor a clip REGION (ellipse) — the flattened
            // node clip `region` and/or the item's own clip `clipEllipse` mask
            // the pixel by the TRUE geometry region, not its bounding rectangle.
            if (region.active && region.shape == 1)
            {
                const double cdx = (static_cast<double>(px0) + 0.5 - static_cast<double>(region.ecx))
                                   / static_cast<double>(std::max(1e-6f, region.erx));
                const double cdy = (static_cast<double>(py0) + 0.5 - static_cast<double>(region.ecy))
                                   / static_cast<double>(std::max(1e-6f, region.ery));
                const double cnr = std::sqrt(cdx * cdx + cdy * cdy);
                cov *= std::clamp((1.0 - cnr)
                                  * static_cast<double>(std::min(region.erx, region.ery))
                                  + 0.5, 0.0, 1.0);
            }
            // S482b — an arbitrary PATH clip region masks the pixel to the TRUE
            // filled region under its fill rule (a triangular / arbitrary path Clip
            // clips to its shape, NOT its AABB). Pixel-centre coverage matches the
            // fill tessellator (`tri_coverage` / `scanner.cpp`).
            if (region.active && region.shape == 2 && region.pathContours != nullptr)
            {
                if (!path_point_inside(px0 + 0.5f, py0 + 0.5f, *region.pathContours, region.pathNonzero))
                    cov = 0.0;
            }
            if (item.clipActive && item.clipShape == 1)
            {
                const double cdx = (static_cast<double>(px0) + 0.5 - static_cast<double>(item.clipG0))
                                   / static_cast<double>(std::max(1e-6f, item.clipG2));
                const double cdy = (static_cast<double>(py0) + 0.5 - static_cast<double>(item.clipG1))
                                   / static_cast<double>(std::max(1e-6f, item.clipG3));
                const double cnr = std::sqrt(cdx * cdx + cdy * cdy);
                cov *= std::clamp((1.0 - cnr)
                                  * static_cast<double>(std::min(item.clipG2, item.clipG3))
                                  + 0.5, 0.0, 1.0);
            }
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
            // S1591 (item 1.5): the SetClip REGION shape (WPF Clip is a Geometry) —
            // an ellipse clip masks the flattened sub-tree to the ellipse, not its AABB.
            if (node.clipShape == 1)
            {
                r.shape = 1;
                r.ecx = node.clipGx; r.ecy = node.clipGy;
                r.erx = node.clipGrx; r.ery = node.clipGry;
            }
            // S482b — an arbitrary PATH Clip: carry the flattened contours + fill
            // rule so the sub-tree is masked to the true region, not its AABB.
            else if (node.clipShape == 2 && node.clipPathActive && !node.clipPathContours.empty())
            {
                r.shape = 2;
                r.pathContours = &node.clipPathContours;
                r.pathNonzero = node.clipPathNonzero;
            }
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
