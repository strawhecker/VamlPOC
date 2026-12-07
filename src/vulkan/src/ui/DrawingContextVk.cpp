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
// S1591 (Stage 2.1) — WPF device-pixel guideline snapping.
//
// Ground truth: WpfGfx `CSnappingFrame::SnapCoordinate` /
// `SnapTransform` (core/common/guidelinecollection.cpp). A guideline at device
// coordinate `g` has snapping offset `round(g) - g` (StoreRangeStatic:
// `CFloatFPU::OffsetToRounded(rCoordDevice)`), so the guideline lands on a whole
// pixel. `SnapPoint` snaps each primitive point by adding the offset of the
// NEAREST guideline on that axis (`SnapCoordinate` binary-searches the closest
// guideline and applies its offset). The deterministic CPU contract uses a
// scale==1 device mapping (logical==device); a live DPI scale composes into the
// mvp, not here.
// ---------------------------------------------------------------------------
[[nodiscard]] float snap_guideline(float z, const std::vector<double>& guides) noexcept
{
    if (guides.empty())
        return z;
    const double zd = static_cast<double>(z);
    double best = guides[0];
    for (const double g : guides)
    {
        if (std::fabs(g - zd) < std::fabs(best - zd))
            best = g;
    }
    const double offset = std::round(best) - best;   // offset to the nearest whole pixel
    return static_cast<float>(zd + offset);
}

// Snaps an item's geometric edges/points to the active guideline set (WPF snaps
// the primitive's points: `SnapPoint` -> `SnapCoordinate` per axis). Box-shaped
// items snap their four edges (x0,x1 by guideX; y0,y1 by guideY); a line capsule
// snaps both endpoints; a triangle snaps its three vertices. Ellipse (shape 1)
// snapping needs the FLATTENED curve points — that is the S482 vector-raster
// flatten step (recorded, not silent); it is left untouched here.
void apply_guideline_snapping(DrawItem& item, const std::vector<double>& gx,
                              const std::vector<double>& gy) noexcept
{
    if (gx.empty() && gy.empty())
        return;

    const bool box = item.kind == DrawItemKind::BorderRect
                  || item.kind == DrawItemKind::TextGlyph
                  || (item.kind == DrawItemKind::SolidRect
                      && (item.shape == 0 || item.shape == 4));
    if (box)
    {
        const float x0 = snap_guideline(item.x, gx);
        const float x1 = snap_guideline(item.x + item.w, gx);
        const float y0 = snap_guideline(item.y, gy);
        const float y1 = snap_guideline(item.y + item.h, gy);
        item.x = x0;
        item.y = y0;
        item.w = x1 - x0;
        item.h = y1 - y0;
    }
    else if (item.kind == DrawItemKind::SolidRect && item.shape == 2)   // line capsule
    {
        item.g0 = snap_guideline(item.g0, gx);
        item.g1 = snap_guideline(item.g1, gy);
        item.g2 = snap_guideline(item.g2, gx);
        item.g3 = snap_guideline(item.g3, gy);
    }
    else if (item.kind == DrawItemKind::SolidRect && item.shape == 3)   // triangle
    {
        item.g0 = snap_guideline(item.g0, gx);
        item.g1 = snap_guideline(item.g1, gy);
        item.g2 = snap_guideline(item.g2, gx);
        item.g3 = snap_guideline(item.g3, gy);
        item.g4 = snap_guideline(item.g4, gx);
        item.g5 = snap_guideline(item.g5, gy);
    }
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

// S482 faithful flattening — WPF `DEFAULT_FLATTENING_TOLERANCE = .25`
// (WpfGfx core/common/utils.h:37). Curves are subdivided (de Casteljau) until
// the control points lie within this distance of the chord — the
// `CBezierFlattener` contract (core/geometry/bezierflattener.cpp, m_rTolerance) —
// producing an ERROR-BOUNDED polyline that stays smooth at any scale (NO fixed
// 16-segment faceting; the segment count follows the curve, not a constant).
constexpr double kFlattenTolerance = 0.25;

inline double pt_line_dist(const vaml::Point& c, const vaml::Point& a,
                           const vaml::Point& b) noexcept
{
    const double dx = static_cast<double>(b.x) - static_cast<double>(a.x);
    const double dy = static_cast<double>(b.y) - static_cast<double>(a.y);
    const double len2 = dx * dx + dy * dy;
    double px, py;
    if (len2 <= 1e-12)
    {
        px = a.x;
        py = a.y;
    }
    else
    {
        double t = ((static_cast<double>(c.x) - static_cast<double>(a.x)) * dx
                    + (static_cast<double>(c.y) - static_cast<double>(a.y)) * dy) / len2;
        t = std::clamp(t, 0.0, 1.0);
        px = static_cast<double>(a.x) + t * dx;
        py = static_cast<double>(a.y) + t * dy;
    }
    const double ex = static_cast<double>(c.x) - px;
    const double ey = static_cast<double>(c.y) - py;
    return std::sqrt(ex * ex + ey * ey);
}

inline vaml::Point mid_pt(const vaml::Point& a, const vaml::Point& b) noexcept
{
    return vaml::Point{ 0.5f * (a.x + b.x), 0.5f * (a.y + b.y) };
}

// Recursive de Casteljau cubic flattening to `tol` (bounded depth so a
// pathological control set still terminates).
void flatten_cubic(std::vector<vaml::Point>& out, const vaml::Point& p0,
                   const vaml::Point& c1, const vaml::Point& c2,
                   const vaml::Point& p3, double tol, int depth = 0)
{
    const double flat = std::max(pt_line_dist(c1, p0, p3), pt_line_dist(c2, p0, p3));
    if (flat <= tol || depth >= 18)
    {
        out.push_back(p3);
        return;
    }
    const vaml::Point p01 = mid_pt(p0, c1);
    const vaml::Point p12 = mid_pt(c1, c2);
    const vaml::Point p23 = mid_pt(c2, p3);
    const vaml::Point p012 = mid_pt(p01, p12);
    const vaml::Point p123 = mid_pt(p12, p23);
    const vaml::Point mid = mid_pt(p012, p123);
    flatten_cubic(out, p0, p01, p012, mid, tol, depth + 1);
    flatten_cubic(out, mid, p123, p23, p3, tol, depth + 1);
}

// Recursive de Casteljau quadratic flattening to `tol`.
void flatten_quad(std::vector<vaml::Point>& out, const vaml::Point& p0,
                  const vaml::Point& c, const vaml::Point& p2, double tol,
                  int depth = 0)
{
    const double flat = pt_line_dist(c, p0, p2);
    if (flat <= tol || depth >= 18)
    {
        out.push_back(p2);
        return;
    }
    const vaml::Point p01 = mid_pt(p0, c);
    const vaml::Point p12 = mid_pt(c, p2);
    const vaml::Point mid = mid_pt(p01, p12);
    flatten_quad(out, p0, p01, mid, tol, depth + 1);
    flatten_quad(out, mid, p12, p2, tol, depth + 1);
}

// Flatten one PathStep stream to a list of polyline figures. Mirrors the WPF
// PathFigure/PathSegment geometry: M/LineTo → vertices; Cubic/Quad (+smooth) and
// ArcTo → error-bounded segments; Z → closed.
void flatten_path(const vaml::PathGeometry& pg, std::vector<FlatFigure>& out)
{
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
                flatten_cubic(ff.pts, p0, c1, c2, p3, kFlattenTolerance);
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
                flatten_quad(ff.pts, p0, c, p2, kFlattenTolerance);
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
                // Error-bounded arc flattening: choose the step so the sagitta
                // r*(1-cos(step/2)) <= tolerance (same tolerance the Bezier
                // flattener uses), instead of a fixed pi/12 step.
                const float rmax = std::max(rxs, rys);
                float maxAngle = kPi;
                if (rmax > static_cast<float>(kFlattenTolerance))
                {
                    const float cosHalf = std::clamp(
                        1.0f - static_cast<float>(kFlattenTolerance) / rmax, -1.0f, 1.0f);
                    maxAngle = 2.0f * std::acos(cosHalf);
                }
                if (!(maxAngle > 1e-4f)) maxAngle = 1e-4f;
                int n = static_cast<int>(std::ceil(std::fabs(dtheta) / maxAngle));
                if (n < 1) n = 1;
                if (n > 8192) n = 8192;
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

// S482 faithful FILL-RULE tessellation across MULTIPLE contours — the WPF
// `CTessellator : CScanner` (core/common/tessellate/tessellate.h:49,
// `CGeneralFillTessellator::SendGeometry` -> `CTessellator`, FillTessellator.cpp:215)
// contract. WPF resolves the fill rule (`MilFillMode` Winding=Nonzero /
// Alternate=EvenOdd, wgx_core_types.h:975) on the CPU scan converter
// (`scanner.cpp:1211` `ClassifyWinding` / `ClassifyAlternate`) and tessellates
// the FILLED region into non-overlapping trapezoid bands BEFORE the GPU fills
// them. This ports that: every figure is treated as a CLOSED contour (a fill
// implicitly closes an open figure), the contours are filled TOGETHER under the
// rule, and the filled region is emitted as trapezoid-band triangles. An inner
// contour wound the same as the outer (EvenOdd) therefore PUNCHES a hole instead
// of filling each figure independently (the previous per-figure ear-clip).
void tessellate_fill(const std::vector<FlatFigure>& figs, bool nonzero,
                     std::vector<std::array<vaml::Point, 3>>& tris)
{
    struct BandEdge
    {
        double x0, y0, x1, y1;
        int    dir;   // +1 if it descends (y grows), -1 if it ascends
    };
    std::vector<BandEdge> edges;
    std::vector<double>   ys;
    for (const FlatFigure& ff : figs)
    {
        const std::vector<vaml::Point>& p = ff.pts;
        if (p.size() < 2)
            continue;
        const std::size_t n = p.size();
        for (std::size_t i = 0; i < n; ++i)
        {
            const vaml::Point& a = p[i];
            const vaml::Point& b = p[(i + 1) % n]; // close the contour for fill
            if (a.y == b.y)
                continue; // horizontal edges never change winding -> skip
            BandEdge e;
            e.x0 = a.x; e.y0 = a.y; e.x1 = b.x; e.y1 = b.y;
            e.dir = (b.y > a.y) ? 1 : -1;
            edges.push_back(e);
            ys.push_back(a.y);
            ys.push_back(b.y);
        }
    }
    if (edges.empty())
        return;
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
    if (ys.size() < 2)
        return;

    auto x_at = [](const BandEdge& e, double y) -> double {
        const double dy = e.y1 - e.y0;
        if (std::fabs(dy) < 1e-12)
            return e.x0;
        return e.x0 + (e.x1 - e.x0) * (y - e.y0) / dy;
    };

    auto emit_span = [&](const BandEdge* l, const BandEdge* r, double ya, double yb) {
        const double xLa = x_at(*l, ya), xLb = x_at(*l, yb);
        const double xRa = x_at(*r, ya), xRb = x_at(*r, yb);
        if (std::fabs(xRa - xLa) < 1e-6 && std::fabs(xRb - xLb) < 1e-6)
            return;
        const vaml::Point p0{ static_cast<float>(xLa), static_cast<float>(ya) };
        const vaml::Point p1{ static_cast<float>(xRa), static_cast<float>(ya) };
        const vaml::Point p2{ static_cast<float>(xRb), static_cast<float>(yb) };
        const vaml::Point p3{ static_cast<float>(xLb), static_cast<float>(yb) };
        tris.push_back({ p0, p1, p2 });
        tris.push_back({ p0, p2, p3 });
    };

    for (std::size_t k = 0; k + 1 < ys.size(); ++k)
    {
        const double ya = ys[k];
        const double yb = ys[k + 1];
        if (yb - ya < 1e-9)
            continue;
        const double ymid = 0.5 * (ya + yb);
        struct Crossing { double x; const BandEdge* e; };
        std::vector<Crossing> xs;
        for (const BandEdge& e : edges)
        {
            const double lo = std::min(e.y0, e.y1);
            const double hi = std::max(e.y0, e.y1);
            if (ymid >= lo && ymid < hi)   // half-open ray avoids double-counting
                xs.push_back({ x_at(e, ymid), &e });
        }
        if (xs.size() < 2u)
            continue;
        std::sort(xs.begin(), xs.end(),
                  [](const Crossing& a, const Crossing& b) { return a.x < b.x; });

        if (nonzero)
        {
            int winding = 0;
            const BandEdge* left = nullptr;
            bool in = false;
            for (const Crossing& c : xs)
            {
                winding += c.e->dir;
                const bool nowIn = (winding != 0);
                if (!in && nowIn)      { left = c.e; in = true; }
                else if (in && !nowIn) { emit_span(left, c.e, ya, yb); in = false; }
            }
        }
        else
        {
            for (std::size_t i = 0; i + 1 < xs.size(); i += 2)
                emit_span(xs[i].e, xs[i + 1].e, ya, yb);
        }
    }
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

    if (!usedContentGroup_)
    {
        // Collapse the single alpha-1 leaf into root.items so the flat consumers
        // (gather_local_items fast path) see exactly the flat content (children
        // empty). Byte-identical to the pre-3.7 content for non-group elements.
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

    // S1591 (Stage 2.1) — device-pixel guideline snapping (PushGuidelineSet /
    // PushGuidelineY1 / PushGuidelineY2). The primitive's edges snap to the
    // nearest active guideline's whole-pixel offset BEFORE the model/clip fold,
    // so the recorded geometry carries the snapped, crisp-edge coordinates
    // (WPF `CSnappingFrame::SnapPoint`). A no-guideline push leaves the item
    // byte-identical (the fast path).
    apply_guideline_snapping(item, s.guideX, s.guideY);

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

        // S1591 (S2) — honour the Geometry.Transform DP. A `Shape` under
        // Stretch != None applies its arrange-computed stretch matrix to the
        // rendered geometry (WPF Shape.GetStretchedRenderSizeAndSetStretchMatrix
        // stores it; GenerateGeometry transforms the geometry), carried here as
        // the real `Geometry.Transform`. Apply it to every flattened vertex so
        // the stretched shape rasterizes at the scaled+translated coordinates.
        const vaml::Matrix2D gt = geometry.transform();
        if (!is_transform_identity(gt))
        {
            for (FlatFigure& ff : figs)
                for (vaml::Point& p : ff.pts)
                    vaml::transform_point(gt, p.x, p.y, p.x, p.y);
        }

        if (brush != nullptr && !figs.empty())
        {
            std::vector<std::array<vaml::Point, 3>> tris;
            if (figs.size() == 1u)
            {
                // A SINGLE contour: ear-clip (exact for a simple polygon — the
                // authored Rect / Polygon / Polyline / single-figure icon path).
                tessellate_polygon(figs[0].pts, tris);
            }
            else
            {
                // MULTIPLE contours: fill them TOGETHER under the geometry's
                // FillRule (WPF `MilFillMode` Winding=Nonzero / Alternate=EvenOdd;
                // FillRule.cs maps 0 -> EvenOdd, 1 -> Nonzero). The scanline band
                // tessellator (CTessellator) punches true multi-contour holes
                // instead of filling each figure's AABB.
                tessellate_fill(figs, pg.fill_rule() != 0, tris);
            }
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
    // S1591 (S2) — a Geometry.Transform (the Shape stretch matrix) maps the box.
    vaml::Rect b = geometry.bounds();

    // An ELLIPSE geometry rasterizes a TRUE ellipse, not its bounding box. A
    // RectangleGeometry's fill IS its bounds (handled by the `else` branch below).
    const bool isEllipse = std::strcmp(kind, "EllipseGeometry") == 0;
    const vaml::Matrix2D egt = geometry.transform();
    const bool ehasXf = !is_transform_identity(egt);

    // Apply the box transform ONCE (used by both the non-ellipse fill and the
    // stroke). The ellipse case transforms its centre/radii separately below.
    if (ehasXf && !isEllipse)
        b = egt.rect_transform(b);

    if (brush != nullptr)
    {
        if (isEllipse)
        {
            const auto& eg = static_cast<const vaml::EllipseGeometry&>(geometry);
            vaml::Point c = eg.center();
            float rx = static_cast<float>(eg.radius_x());
            float ry = static_cast<float>(eg.radius_y());
            if (ehasXf)
            {
                // The stretch matrix is scale+translate (axis-aligned), so an
                // ellipse maps to an ellipse: transform the centre, scale radii.
                vaml::transform_point(egt, c.x, c.y, c.x, c.y);
                rx *= std::fabs(egt.m11);
                ry *= std::fabs(egt.m22);
            }
            // Keep the stroke's bounding box in sync with the (possibly
            // transformed) ellipse so an EllipseGeometry outline (r01=0.5) hugs
            // the true ellipse rather than the untransformed AABB.
            b = vaml::Rect{ c.x - rx, c.y - ry, rx * 2.0f, ry * 2.0f };
            push_item(ellipse_item(c.x, c.y, rx, ry, to_color4(brush->color())));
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
    next.opensGroup = false;   // a clip push never opens a content group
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

void DrawingContextVk::PushOpacityMask(vaml::Brush* opacityMask)
{
    // S1591 (Stage 2.3) — WPF `PushOpacityMask` opens a COMPOSITION GROUP whose
    // flattened content is modulated by the brush's coverage (the composition
    // node's `SetAlphaMask`, Visual.cs UpdateOpacityMask -> SourceVisual). The
    // sink records that faithfully: a branchless PushOpacity group whose node
    // carries the mask. A SolidColorBrush coverage is exact (uniform color.a); a
    // per-pixel gradient/image brush mask is the S482/S483 raster substrate
    // (documented forward — the uniform coverage is the honest headless model).
    stack_.push_back(state());
    stack_.back().opensGroup = false;   // reset the copied frame; set below iff grouped
    if (opacityMask == nullptr)
    {
        // A null mask is the identity group (WPF: no mask, fully opaque). Keep the
        // balanced push/pop pair but open no content group.
        return;
    }
    stack_.back().opensGroup = true;
    usedContentGroup_ = true;
    // Seal the enclosing context's in-progress run (content BEFORE the mask keeps
    // its z-order), then open the masked group.
    flush_leaf();
    GroupContext g;
    g.node.alpha = 1.0;                     // the mask modulates coverage, not alpha
    g.node.alphaMaskActive = true;
    g.node.alphaMaskCoverage = static_cast<float>(opacityMask->color().a) / 255.0f;
    g.isRoot = false;
    groupStack_.push_back(std::move(g));
}

void DrawingContextVk::PushOpacity(double opacity)
{
    // S1591 (Stage 3.4): the per-primitive opacity fold is DEMOLISHED — push a
    // balanced State frame (transform/clip only; opacity is no longer folded per
    // item) so Pop() stays paired, then open the faithful COMPOSITION GROUP.
    stack_.push_back(state());
    stack_.back().opensGroup = true;   // this frame IS a group opener (Pop seals it)
    // S1591 (Stage 3.7) — open a real COMPOSITION GROUP. Seal the current leaf run
    // of the enclosing context (so items recorded BEFORE the push keep their place),
    // then push a new content context carrying the push alpha. Its content (drawn
    // now) becomes the group's runs; the group alpha is applied ONCE at composite
    // time (WPF `CompositionNode.SetAlpha`). Nested pushes multiply by nesting.
    usedOpacityGroup_ = true;
    usedContentGroup_ = true;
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
    next.opensGroup = false;   // a transform push never opens a content group
    // The pushed transform composes INNER of the accumulated model (the pushed
    // transform applies first to the geometry, then the parent transform) — the
    // WPF composition-node nesting order.
    next.transform = multiply(state().transform, transform.matrix());
    stack_.push_back(next);
}

void DrawingContextVk::PushGuidelineSet(vaml::GuidelineSet& guidelines)
{
    // S1591 (Stage 2.1) — real device-pixel guideline snapping. WPF
    // `PushGuidelineSet` pushes a `GuidelineSet` whose X/Y guidelines apply to
    // ALL drawing operations until the corresponding Pop (`DrawingContext.cs:379`)
    // — the snapping-frame stack `CSnappingFrame::PushFrame/PopFrame`
    // (guidelinecollection.cpp). The subsequent recorded primitives snap their
    // edges to the nearest guideline's whole-pixel offset (`push_item` ->
    // `apply_guideline_snapping`). The guidelines ACCUMULATE onto the enclosing
    // frame (an inner push sees the outer guidelines too, matching the frame
    // stack); Pop reverts. This opens no content group.
    State next = state();
    next.opensGroup = false;
    for (const double x : guidelines.guidelines_x())
        next.guideX.push_back(x);
    for (const double y : guidelines.guidelines_y())
        next.guideY.push_back(y);
    stack_.push_back(std::move(next));
}

void DrawingContextVk::PushGuidelineY1(double coordinate)
{
    // S1591 (Stage 2.1) — WPF `PushGuidelineY1` (Generated/DrawingContext.cs:391):
    // explicitly push ONE horizontal guideline at `coordinate`. Used by the text
    // engine to snap a run's baseline (`DrawingState.cs:62`). Applies until Pop.
    State next = state();
    next.opensGroup = false;
    next.guideY.push_back(coordinate);
    stack_.push_back(std::move(next));
}

void DrawingContextVk::PushGuidelineY2(double leadingCoordinate, double offsetToDrift)
{
    // S1591 (Stage 2.1) — WPF `PushGuidelineY2` (Generated/DrawingContext.cs:404):
    // push a PAIR of horizontal guidelines — a LEADING guideline at
    // `leadingCoordinate` and a DRIVEN guideline at
    // `leadingCoordinate + offsetToDrift`. Used to keep a decoration (e.g. an
    // underline) a stable rounded gap from a text baseline
    // (`SimpleTextLine.cs:1858`). Applies until Pop.
    State next = state();
    next.opensGroup = false;
    next.guideY.push_back(leadingCoordinate);
    next.guideY.push_back(leadingCoordinate + offsetToDrift);
    stack_.push_back(std::move(next));
}


void DrawingContextVk::PushEffect(vaml::BitmapEffect*, vaml::BitmapEffectInput*)
{
    // S1591 (Stage 2.2) — WPF-source audit result: `BitmapEffect` /
    // `BitmapEffectInput` and `DrawingContext.PushEffect(BitmapEffect, ...)` are
    // `[Obsolete]` in WPF (Media/Effects/BitmapEffect.cs / Generated/DrawingContext.cs)
    // — the legacy hardware-effect substrate superseded by `Visual.Effect`
    // (SetEffect, Visual.cs:1438), which VAML models on the composition node
    // (CompositeNode.effectActive, consumed by composite_tree). The legacy push
    // therefore opens NO group (its raster substrate is the obsolete pipeline, not
    // re-created): the balanced Push/Pop pairing (the observable contract) is
    // preserved and it never seals an enclosing opacity/mask group. This is a
    // SOURCED forward disposition, not a silent drop.
    stack_.push_back(state());
    stack_.back().opensGroup = false;
}

void DrawingContextVk::Pop()
{
    if (stack_.size() > 1)
    {
        // S1591 (Stage 2) — close a content group IFF the frame being popped is a
        // group opener (PushOpacity / PushOpacityMask). A Pop of a
        // PushTransform/PushClip/PushGuideline*/PushEffect frame must NOT seal an
        // enclosing opacity/mask group (WPF pairing: only opacity/mask open a
        // composition group; a nested clip/transform inside a translucent group
        // stays INSIDE that group).
        const bool opensGroup = stack_.back().opensGroup;
        stack_.pop_back();
        if (opensGroup && groupStack_.size() > 1)
        {
            flush_leaf();
            GroupContext done = std::move(groupStack_.back());
            groupStack_.pop_back();
            groupStack_.back().node.children.push_back(std::move(done.node));
        }
    }
}

void DrawingContextVk::Close()
{
    closed_ = true;
}

void DrawingContextVk::DisposeCore()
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
