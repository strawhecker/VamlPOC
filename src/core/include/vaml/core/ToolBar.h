#pragma once
// S1500 — per-class header for ToolBar (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ToolBar — REAL control (11k-2). The app's ToolbarControl basis: an
// ItemsControl-faithful strip that lays out its children along an orientation.
// WPF-faithful branch: ToolBar : ItemsControl (its own Orientation/Band/
// BandIndex/IsOverflowOpen/HasOverflowItems surface). The overflow menu +
// templated item chrome is the S649/11k-11 continuation (recorded NO-GAP not
// silent); the strip layout + the ToolBar DPs are the real 11k-2 surface.
class VAML_CORE_EXPORT ToolBar final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_ToolBar.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ToolBar) }; }
    ToolBar();

    // --- Orientation (REAL DP; Int32, default Horizontal=1) ---------------
    [[nodiscard]] SetResult set_orientation(Orientation o);
    [[nodiscard]] Orientation orientation() const;

    // --- Band / BandIndex / IsOverflowOpen / HasOverflowItems (REAL DPs) --
    [[nodiscard]] SetResult set_band(std::int32_t v);
    [[nodiscard]] std::int32_t band() const;
    [[nodiscard]] SetResult set_band_index(std::int32_t v);
    [[nodiscard]] std::int32_t band_index() const;
    [[nodiscard]] SetResult set_is_overflow_open(bool value);
    [[nodiscard]] bool is_overflow_open() const;
    [[nodiscard]] SetResult set_has_overflow_items(bool value);
    [[nodiscard]] bool has_overflow_items() const;

protected:
    // 11k-2 real ToolBar algorithm: a dock-like strip layout along the
    // orientation (children stack along the flow axis — the StackPanel-style
    // strip). The S123 finalizer applies the stretch-vs-wrap. The overflow
    // chrome is the S649 continuation.
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;
};

} // namespace vaml
