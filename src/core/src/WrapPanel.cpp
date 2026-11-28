// VAML WrapPanel - S134 real panel algorithm; S1580_1.0 WPF-faithful port.
//
// WPF ground truth (E:\GitRepos\wpf ...\PresentationFramework\System\Windows\
// Controls\WrapPanel.cs):
//   MeasureOverride  :210-266
//   ArrangeOverride  :271-327
//   arrangeLine      :329-350
//   UVSize           :174-204
//   IsWidthHeightValid :65-69
// The UV-size line packing, the "child wider than the constraint => own line"
// branch, and the ItemWidth/ItemHeight layout-partition semantics are
// transcribed 1:1 (source wins over the accepted plan's "rename only").
//
// Stripped (non-product machinery ONLY): telemetry (ControlsTraceLogger) and
// the metadata comment blocks. The DoubleUtil tolerance is replaced by plain
// float comparison (exact for the discrete sizes layout uses).
#include "vaml/core/WrapPanel.h"

#include "vaml/core/PropertyAddOwnerBindings.h" // ensure_all_element_properties_registered

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace vaml {

namespace {

// WPF WrapPanel.UVSize (WrapPanel.cs:174-204): U is the flow axis, V the cross
// axis; Width()/Height() project through the Orientation.
struct UVSize
{
    Orientation orientation;
    float U = 0.0f;
    float V = 0.0f;

    explicit UVSize(Orientation o) : orientation(o) {}
    UVSize(Orientation o, float width, float height) : orientation(o)
    {
        SetWidth(width);
        SetHeight(height);
    }

    [[nodiscard]] float Width() const { return orientation == Orientation::Horizontal ? U : V; }
    [[nodiscard]] float Height() const { return orientation == Orientation::Horizontal ? V : U; }
    void SetWidth(float w) { if (orientation == Orientation::Horizontal) U = w; else V = w; }
    void SetHeight(float h) { if (orientation == Orientation::Horizontal) V = h; else U = h; }
};

} // namespace

WrapPanel::WrapPanel()
{
    // S1580_1.0 - register every declarer the AddOwner table references and
    // apply it once, so the Orientation alias resolves to THIS panel's
    // Horizontal override (WrapPanel.cs:132-138). Idempotent.
    (void)ensure_all_element_properties_registered();
}

// WPF WrapPanel.cs:147-151 Orientation { get => _orientation; set => SetValue }
// backed by the AddOwner default Horizontal (WrapPanel.cs:132-138).
SetResult WrapPanel::set_orientation(Orientation o)
{
    return Set(::vaml::ids::WrapPanel::Orientation, Value::Int32(static_cast<std::int32_t>(o)));
}
Orientation WrapPanel::orientation() const
{
    return static_cast<Orientation>(
        Get(::vaml::ids::WrapPanel::Orientation).get<std::int32_t>());
}

// WPF WrapPanel.cs:74-127 ItemWidth / ItemHeight (double, NaN, AffectsMeasure).
SetResult WrapPanel::set_item_width(double width)
{
    return Set(::vaml::ids::WrapPanel::ItemWidth, Value::Double(width));
}
double WrapPanel::item_width() const
{
    return Get(::vaml::ids::WrapPanel::ItemWidth).get<double>();
}
SetResult WrapPanel::set_item_height(double height)
{
    return Set(::vaml::ids::WrapPanel::ItemHeight, Value::Double(height));
}
double WrapPanel::item_height() const
{
    return Get(::vaml::ids::WrapPanel::ItemHeight).get<double>();
}

OwnerID WrapPanel::owner_type_id() const noexcept
{
    return OwnerID{static_cast<std::uint16_t>(OwnerIDS::WrapPanel)};
}

// WPF WrapPanel.cs:210-266.
Size WrapPanel::MeasureOverride(const Size& available)
{
    const Orientation orient = orientation();
    UVSize curLineSize(orient);
    UVSize panelSize(orient);
    UVSize uvConstraint(orient, available.width, available.height);

    const double itemWidthD = item_width();
    const double itemHeightD = item_height();
    const bool itemWidthSet = !std::isnan(itemWidthD);
    const bool itemHeightSet = !std::isnan(itemHeightD);
    const float itemWidth = itemWidthSet ? static_cast<float>(itemWidthD) : 0.0f;
    const float itemHeight = itemHeightSet ? static_cast<float>(itemHeightD) : 0.0f;

    const Size childConstraint{
        itemWidthSet ? itemWidth : available.width,
        itemHeightSet ? itemHeight : available.height };

    for (std::size_t i = 0; i < child_count(); ++i)
    {
        UIElement* child = child_at(i);
        if (child == nullptr) { continue; }

        child->Measure(childConstraint);

        const Size ds = child->desired_size();
        UVSize sz(orient,
            itemWidthSet ? itemWidth : ds.width,
            itemHeightSet ? itemHeight : ds.height);

        if (curLineSize.U + sz.U > uvConstraint.U) // switch to a new line
        {
            panelSize.U = std::max(curLineSize.U, panelSize.U);
            panelSize.V += curLineSize.V;
            curLineSize = sz;

            if (sz.U > uvConstraint.U) // wider than constraint => own line
            {
                panelSize.U = std::max(sz.U, panelSize.U);
                panelSize.V += sz.V;
                curLineSize = UVSize(orient);
            }
        }
        else
        {
            curLineSize.U += sz.U;
            curLineSize.V = std::max(sz.V, curLineSize.V);
        }
    }

    panelSize.U = std::max(curLineSize.U, panelSize.U);
    panelSize.V += curLineSize.V;
    return Size{ panelSize.Width(), panelSize.Height() };
}

// WPF WrapPanel.cs:271-327. Transcribed index-for-index, including the inline
// ++i on the "wider than constraint => own line" branch (:306) and the
// subsequent firstInLine = i (:311).
Size WrapPanel::ArrangeOverride(Size finalSize)
{
    const Orientation orient = orientation();
    std::size_t firstInLine = 0;

    const double itemWidthD = item_width();
    const double itemHeightD = item_height();
    const bool itemWidthSet = !std::isnan(itemWidthD);
    const bool itemHeightSet = !std::isnan(itemHeightD);
    const float itemWidth = itemWidthSet ? static_cast<float>(itemWidthD) : 0.0f;
    const float itemHeight = itemHeightSet ? static_cast<float>(itemHeightD) : 0.0f;

    float accumulatedV = 0.0f;
    const float itemU = (orient == Orientation::Horizontal ? itemWidth : itemHeight);
    UVSize curLineSize(orient);
    UVSize uvFinalSize(orient, finalSize.width, finalSize.height);
    const bool useItemU = (orient == Orientation::Horizontal ? itemWidthSet : itemHeightSet);

    std::size_t i = 0;
    while (i < child_count())
    {
        UIElement* child = child_at(i);
        if (child == nullptr) { ++i; continue; }

        const Size ds = child->desired_size();
        UVSize sz(orient,
            itemWidthSet ? itemWidth : ds.width,
            itemHeightSet ? itemHeight : ds.height);

        if (curLineSize.U + sz.U > uvFinalSize.U) // switch to a new line
        {
            arrange_line(accumulatedV, curLineSize.V, firstInLine, i, useItemU, itemU);
            accumulatedV += curLineSize.V;
            curLineSize = sz;

            if (sz.U > uvFinalSize.U) // wider than constraint => own line
            {
                arrange_line(accumulatedV, sz.V, i, i + 1, useItemU, itemU);
                ++i; // WPF :306 arrangeLine(..., i, ++i, ...)
                accumulatedV += sz.V;
                curLineSize = UVSize(orient);
            }
            firstInLine = i; // WPF :311
        }
        else
        {
            curLineSize.U += sz.U;
            curLineSize.V = std::max(sz.V, curLineSize.V);
        }
        ++i; // for-increment
    }

    if (firstInLine < child_count())
    {
        arrange_line(accumulatedV, curLineSize.V, firstInLine, child_count(), useItemU, itemU);
    }

    return finalSize;
}

// WPF WrapPanel.cs:329-350.
void WrapPanel::arrange_line(float v, float lineV, std::size_t start, std::size_t end,
                             bool useItemU, float itemU)
{
    const Orientation orient = orientation();
    float u = 0.0f;
    const bool isHorizontal = (orient == Orientation::Horizontal);

    for (std::size_t i = start; i < end; ++i)
    {
        UIElement* child = child_at(i);
        if (child == nullptr) { continue; }

        const Size ds = child->desired_size();
        const UVSize childSize(orient, ds.width, ds.height);
        const float layoutSlotU = useItemU ? itemU : childSize.U;

        const Rect slot{
            isHorizontal ? u : v,
            isHorizontal ? v : u,
            isHorizontal ? layoutSlotU : lineV,
            isHorizontal ? lineV : layoutSlotU };

        // UIElement::Arrange self-gates on arrange-dirty (S128 dirty-respect).
        child->Arrange(slot);
        u += layoutSlotU;
    }
}

} // namespace vaml