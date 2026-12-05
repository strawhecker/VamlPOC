#include "vaml/core/Element.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/Element.h"
#include "vaml/core/ControlTemplate.h"   // S364/S365 — the Button's default template + visual states
#include "vaml/core/ContentPresenter.h"  // S500 — the per-item ContentPresenter host
#include "vaml/core/DataTemplate.h"      // S500 — the authored per-item DataTemplate
#include "vaml/core/Scaffolding.h"       // S550 — derived-base + scaffolding types (item/header/presenter/panel)
#include "vaml/core/EventTriggerBehavior.h" // S502 — the interactivity EventTrigger (authorable element)
#include "vaml/core/InvokeCommandAction.h"  // S502 — the InvokeCommandAction (authorable element)
#include "vaml/core/BindingExpression.h" // S500 — per-item live binding intents
#include "vaml/core/Brush.h"             // S453 — SolidColorBrush (authored resource type)
#include "vaml/core/VectorDrawing.h"     // 11k-4 — the vector/drawing/geometry resource types
#include "vaml/core/Viewport3D.h"        // 11n-5 — the 3D scene root + camera family
#include "vaml/core/Geometry3D.h"        // 11n-5 — Geometry3D / MeshGeometry3D
#include "vaml/core/Model3D.h"           // 11n-5 — Model3D / GeometryModel3D / Model3DGroup
#include "vaml/core/Visual3D.h"          // 11n-5 — Visual3D / ModelVisual3D
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/DrawingContext.h"   // S1591 — Pen/Point/Rect + DrawRectangle/DrawLine/DrawGeometry (Border.OnRender)
#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/FocusManager.h"      // S325/S402 — KeyCode (the TextBox edits on)
#include "vaml/core/Geometry.h"
#include "vaml/core/GridLength.h"
#include "vaml/core/LayoutSlot.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/ResourceDictionary.h" // 11j-2 — ResourceDictionaryHolder owns a ResourceDictionary
#include "vaml/core/RoutedEvent.h"       // S320/S321 — ClickEvent (the Button's routed event)
#include "vaml/core/Style.h"             // S453/S454 — Style (authored resource type)
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
Border::Border()
{
    ensure_border_properties_registered();
}

VAML_CORE_EXPORT
SetResult Border::set_background(std::shared_ptr<Brush> brush)
{
    // WPF Border.Background: null is a legal value (no fill) — do NOT substitute
    // the opaque-black default here (that convention is BorderBrush-only).
    return Set(::vaml::ids::Border::Background, Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Border::background() const
{
    const Value v = Get(::vaml::ids::Border::Background);
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return nullptr;
}

VAML_CORE_EXPORT
SetResult Border::set_border_brush(std::shared_ptr<Brush> brush)
{
    if (!brush)
        brush = default_black_brush();
    return Set(::vaml::ids::Border::BorderBrush, Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Border::border_brush() const
{
    const Value v = Get(::vaml::ids::Border::BorderBrush);
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Border::set_border_thickness(vaml::Thickness value)
{
    return Set(::vaml::ids::Border::BorderThickness, Value::Thickness(value));
}

VAML_CORE_EXPORT
vaml::Thickness Border::border_thickness() const
{
    return Get(::vaml::ids::Border::BorderThickness).get<vaml::Thickness>();
}

VAML_CORE_EXPORT
SetResult Border::set_corner_radius(vaml::Thickness value)
{
    return Set(::vaml::ids::Border::CornerRadius, Value::Thickness(value));
}

VAML_CORE_EXPORT
vaml::Thickness Border::corner_radius() const
{
    return Get(::vaml::ids::Border::CornerRadius).get<vaml::Thickness>();
}

VAML_CORE_EXPORT
SetResult Border::set_padding(vaml::Thickness value)
{
    // 11s: Padding is re-added owner-qualified under Border's real WPF owner
    // (distinct from Control.Padding; see register_border_properties).
    return Set(::vaml::ids::Border::Padding, Value::Thickness(value));
}

VAML_CORE_EXPORT
vaml::Thickness Border::padding() const
{
    return Get(::vaml::ids::Border::Padding).get<vaml::Thickness>();
}

VAML_CORE_EXPORT
void Border::set_content(std::unique_ptr<UIElement> child)
{
    // WPF-faithful single-content slot (mirrors Window): replace any prior.
    if (!child)
    {
        InvalidateMeasure();
        InvalidateArrange();
        return;
    }
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
UIElement* Border::content() const noexcept
{
    return content_;
}

VAML_CORE_EXPORT
Size Border::MeasureOverride(const Size& available)
{
    // The S481 real Border algorithm: measure the single content child within
    // the offered box minus the Padding + BorderThickness insets; report the
    // child's desired size PLUS the insets (the border box wraps its content).
    const vaml::Thickness bt = border_thickness();
    const vaml::Thickness pd = padding();
    const float insetW = bt.left + bt.right + pd.left + pd.right;
    const float insetH = bt.top + bt.bottom + pd.top + pd.bottom;
    Size inner{ std::isfinite(available.width) && available.width > 0.0f ? std::max(0.0f, available.width - insetW) : 0.0f,
                std::isfinite(available.height) && available.height > 0.0f ? std::max(0.0f, available.height - insetH) : 0.0f };
    if (content_)
        content_->Measure(inner);
    const float cw = content_ ? content_->desired_size().width : 0.0f;
    const float ch = content_ ? content_->desired_size().height : 0.0f;
    return Size{ std::max(0.0f, cw + insetW), std::max(0.0f, ch + insetH) };
}

VAML_CORE_EXPORT
vaml::Size Border::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    // Arrange the single content child into the INNER slot (behind the border +
    // padding). The border bezel itself is drawn by the classifier (S481 —
    // MaterialKind::Border at the arranged box).
    if (!content_)
        return finalSize;
    const vaml::Thickness bt = border_thickness();
    const vaml::Thickness pd = padding();
    const float ox = bt.left + pd.left;
    const float oy = bt.top + pd.top;
    const float ow = std::max(0.0f, finalSlot.width - (bt.left + bt.right + pd.left + pd.right));
    const float oh = std::max(0.0f, finalSlot.height - (bt.top + bt.bottom + pd.top + pd.bottom));
    content_->Arrange(vaml::Rect{ finalSlot.x + ox, finalSlot.y + oy, ow, oh });
    return finalSize;
}

// ---------------------------------------------------------------------------
// Border.OnRender (Border.cs) — WPF-faithful background + border rendering.
//
// WPF computes `_useComplexRenderCodePath` in ArrangeOverride and caches the
// resulting StreamGeometry; here we recompute the identical decision + geometry
// at render time (the encoder rebuilds DrawItems each pass, so no cache is
// needed and the observable output is identical). The WPF GenerateGeometry arc
// figure is reproduced verbatim in MiniLanguage form for the complex path.
// ---------------------------------------------------------------------------
namespace {

constexpr double kBordEps = 1e-6;
inline bool bord_zero(double v) noexcept { return std::abs(v) < kBordEps; }
inline bool bord_close(double a, double b) noexcept { return std::abs(a - b) < kBordEps; }

// WPF Border.Radii (Border.cs private struct): the 8 corner radii after
// inflating (outer) or deflating (inner) by half the border thickness.
struct BorderRadii
{
    double leftTop = 0.0, topLeft = 0.0, topRight = 0.0, rightTop = 0.0,
           rightBottom = 0.0, bottomRight = 0.0, bottomLeft = 0.0, leftBottom = 0.0;
};

BorderRadii make_border_radii(double tl, double tr, double br, double bl,
                              const Thickness& borders, bool outer) noexcept
{
    const double left = 0.5 * borders.left;
    const double top = 0.5 * borders.top;
    const double right = 0.5 * borders.right;
    const double bottom = 0.5 * borders.bottom;
    BorderRadii r;
    if (outer)
    {
        if (bord_zero(tl)) { r.leftTop = r.topLeft = 0.0; } else { r.leftTop = tl + left; r.topLeft = tl + top; }
        if (bord_zero(tr)) { r.topRight = r.rightTop = 0.0; } else { r.topRight = tr + top; r.rightTop = tr + right; }
        if (bord_zero(br)) { r.rightBottom = r.bottomRight = 0.0; } else { r.rightBottom = br + right; r.bottomRight = br + bottom; }
        if (bord_zero(bl)) { r.bottomLeft = r.leftBottom = 0.0; } else { r.bottomLeft = bl + bottom; r.leftBottom = bl + left; }
    }
    else
    {
        r.leftTop = std::max(0.0, tl - left); r.topLeft = std::max(0.0, tl - top);
        r.topRight = std::max(0.0, tr - top); r.rightTop = std::max(0.0, tr - right);
        r.rightBottom = std::max(0.0, br - right); r.bottomRight = std::max(0.0, br - bottom);
        r.bottomLeft = std::max(0.0, bl - bottom); r.leftBottom = std::max(0.0, bl - left);
    }
    return r;
}

// WPF Border.GenerateGeometry — append ONE closed figure to `s` as a
// MiniLanguage path, in element space offset by (ox, oy), extent (w, h), with
// the resolved corner radii (clockwise arcs), exactly reproducing the key-point
// overlap resolution + four ArcTo segments of the WPF source.
void generate_border_figure(std::string& s, double ox, double oy, double w, double h,
                            const BorderRadii& radii)
{
    double topLeftX = radii.leftTop,    topLeftY = 0.0;
    double topRightX = w - radii.rightTop, topRightY = 0.0;
    double rightTopX = w,               rightTopY = radii.topRight;
    double rightBottomX = w,            rightBottomY = h - radii.bottomRight;
    double bottomRightX = w - radii.rightBottom, bottomRightY = h;
    double bottomLeftX = radii.leftBottom, bottomLeftY = h;
    double leftBottomX = 0.0,           leftBottomY = h - radii.bottomLeft;
    double leftTopX = 0.0,              leftTopY = radii.topLeft;

    // overlap resolution (Border.cs GenerateGeometry)
    if (topLeftX > topRightX) { const double v = radii.leftTop / (radii.leftTop + radii.rightTop) * w; topLeftX = v; topRightX = v; }
    if (rightTopY > rightBottomY) { const double v = radii.topRight / (radii.topRight + radii.bottomRight) * h; rightTopY = v; rightBottomY = v; }
    if (bottomRightX < bottomLeftX) { const double v = radii.leftBottom / (radii.leftBottom + radii.rightBottom) * w; bottomRightX = v; bottomLeftX = v; }
    if (leftBottomY < leftTopY) { const double v = radii.topLeft / (radii.topLeft + radii.bottomLeft) * h; leftBottomY = v; leftTopY = v; }

    const auto pt = [ox, oy](double x, double y) {
        return std::to_string(x + ox) + "," + std::to_string(y + oy);
    };
    const auto arc = [&s, &pt](double rx, double ry, double x, double y) {
        if (!bord_zero(rx) || !bord_zero(ry))
            s += " A " + std::to_string(rx) + "," + std::to_string(ry) + " 0 0,1 " + pt(x, y);
    };

    s += "M " + pt(topLeftX, topLeftY);
    s += " L " + pt(topRightX, topRightY);
    arc(w - topRightX, rightTopY - 0.0, rightTopX, rightTopY);
    s += " L " + pt(rightBottomX, rightBottomY);
    arc(w - bottomRightX, h - rightBottomY, bottomRightX, bottomRightY);
    s += " L " + pt(bottomLeftX, bottomLeftY);
    arc(bottomLeftX - 0.0, h - leftBottomY, leftBottomX, leftBottomY);
    s += " L " + pt(leftTopX, leftTopY);
    arc(topLeftX - 0.0, leftTopY - 0.0, topLeftX, topLeftY);
    s += " Z";
}

} // namespace

VAML_CORE_EXPORT
void Border::OnRender(DrawingContext& drawingContext)
{
    const vaml::Rect ir = ink_rect();
    const double ox = ir.x, oy = ir.y, w = ir.width, h = ir.height;

    const vaml::Thickness border = border_thickness();
    const vaml::Thickness cr = corner_radius();
    // VAML models WPF CornerRadius as a Thickness (left/top/right/bottom hold
    // TopLeft/TopRight/BottomRight/BottomLeft); the uniform case (the norm) only
    // reads TopLeft, exactly like WPF's simple path.
    const double crTL = cr.left, crTR = cr.top, crBR = cr.right, crBL = cr.bottom;
    const bool roundedCorners = !bord_zero(crTL);
    const bool uniformCorners =
        bord_close(crTL, crTR) && bord_close(crTL, crBR) && bord_close(crTL, crBL);
    const bool uniformBorders =
        bord_close(border.left, border.top) && bord_close(border.left, border.right) &&
        bord_close(border.left, border.bottom);
    const bool borderZero = bord_zero(border.left) && bord_zero(border.top) &&
                            bord_zero(border.right) && bord_zero(border.bottom);

    std::shared_ptr<Brush> bb = border_brush(); // WPF BorderBrush (VAML default: opaque black)
    std::shared_ptr<Brush> bg = background();    // WPF Background (default null)

    // WPF _useComplexRenderCodePath (Border.cs ArrangeOverride).
    bool useComplex = !uniformCorners;
    if (!useComplex && bb)
    {
        const bool isSolid = bb->is_solid_color_brush();
        const unsigned alpha = bb->color().a;
        useComplex = !isSolid
                  || (alpha < 0xFFu && !uniformBorders)
                  || (!bord_zero(crTL) && !uniformBorders);
    }

    if (useComplex)
    {
        const vaml::Rect inner{
            static_cast<float>(ox + border.left), static_cast<float>(oy + border.top),
            static_cast<float>(std::max(0.0, static_cast<double>(w) - border.left - border.right)),
            static_cast<float>(std::max(0.0, static_cast<double>(h) - border.top - border.bottom)) };

        // Border geometry: outer figure (bound rect, outer radii) with the inner
        // figure (inner rect, inner radii) subtracted (even-odd) — Border.cs.
        if (bb && !bord_zero(w) && !bord_zero(h))
        {
            std::string s;
            generate_border_figure(s, ox, oy, w, h,
                                   make_border_radii(crTL, crTR, crBR, crBL, border, true));
            if (!bord_zero(inner.width) && !bord_zero(inner.height))
            {
                generate_border_figure(s, inner.x, inner.y, inner.width, inner.height,
                                       make_border_radii(crTL, crTR, crBR, crBL, border, false));
            }
            PathGeometry pg;
            (void)pg.set_figures(s);
            drawingContext.DrawGeometry(bb.get(), Pen{}, pg);
        }
        // Background geometry (inner rect, inner radii) — Border.cs.
        if (bg && !bord_zero(inner.width) && !bord_zero(inner.height))
        {
            std::string s;
            generate_border_figure(s, inner.x, inner.y, inner.width, inner.height,
                                   make_border_radii(crTL, crTR, crBR, crBL, border, false));
            PathGeometry pg;
            (void)pg.set_figures(s);
            drawingContext.DrawGeometry(bg.get(), Pen{}, pg);
        }
    }
    else
    {
        // SIMPLE path — Border.cs OnRender simple branch.
        if (!borderZero && bb)
        {
            if (uniformBorders)
            {
                const double half = static_cast<double>(border.left) * 0.5;
                const vaml::Rect rect{
                    static_cast<float>(ox + half), static_cast<float>(oy + half),
                    static_cast<float>(static_cast<double>(w) - border.left),
                    static_cast<float>(static_cast<double>(h) - border.left) };
                const Pen pen{ bb, static_cast<double>(border.left) };
                if (roundedCorners)
                    drawingContext.DrawRoundedRectangle(nullptr, pen, rect, crTL, crTL);
                else
                    drawingContext.DrawRectangle(nullptr, pen, rect);
            }
            else
            {
                if (border.left > 0.0f)
                {
                    const double half = static_cast<double>(border.left) * 0.5;
                    drawingContext.DrawLine(Pen{ bb, static_cast<double>(border.left) },
                        Point{ static_cast<float>(ox + half), static_cast<float>(oy) },
                        Point{ static_cast<float>(ox + half), static_cast<float>(oy + h) });
                }
                if (border.right > 0.0f)
                {
                    const double half = static_cast<double>(border.right) * 0.5;
                    drawingContext.DrawLine(Pen{ bb, static_cast<double>(border.right) },
                        Point{ static_cast<float>(ox + w - half), static_cast<float>(oy) },
                        Point{ static_cast<float>(ox + w - half), static_cast<float>(oy + h) });
                }
                if (border.top > 0.0f)
                {
                    const double half = static_cast<double>(border.top) * 0.5;
                    drawingContext.DrawLine(Pen{ bb, static_cast<double>(border.top) },
                        Point{ static_cast<float>(ox), static_cast<float>(oy + half) },
                        Point{ static_cast<float>(ox + w), static_cast<float>(oy + half) });
                }
                if (border.bottom > 0.0f)
                {
                    const double half = static_cast<double>(border.bottom) * 0.5;
                    drawingContext.DrawLine(Pen{ bb, static_cast<double>(border.bottom) },
                        Point{ static_cast<float>(ox), static_cast<float>(oy + h - half) },
                        Point{ static_cast<float>(ox + w), static_cast<float>(oy + h - half) });
                }
            }
        }

        // Background in the rectangle inside the border (Border.cs).
        if (bg)
        {
            const vaml::Point ptTL{ static_cast<float>(ox + border.left), static_cast<float>(oy + border.top) };
            const vaml::Point ptBR{ static_cast<float>(ox + w - border.right), static_cast<float>(oy + h - border.bottom) };
            if (ptBR.x > ptTL.x && ptBR.y > ptTL.y)
            {
                const vaml::Rect bgRect{ ptTL.x, ptTL.y, ptBR.x - ptTL.x, ptBR.y - ptTL.y };
                if (roundedCorners)
                {
                    const double innerCornerRadius = std::max(0.0, crTL - 0.5 * border.top);
                    drawingContext.DrawRoundedRectangle(bg.get(), Pen{}, bgRect, innerCornerRadius, innerCornerRadius);
                }
                else
                {
                    drawingContext.DrawRectangle(bg.get(), Pen{}, bgRect);
                }
            }
        }
    }
}

} // namespace vaml
