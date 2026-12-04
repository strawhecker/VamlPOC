#pragma once
// S1500 — per-class header for StackPanel (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/Panel.h" // S1501 — WPF: `public class StackPanel : Panel, IScrollInfo, IStackMeasure` (Stack.cs:49) // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


class VAML_CORE_EXPORT StackPanel : public Panel
{
public:
    #include "vaml/core/generated/property/ids_StackPanel.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::StackPanel) }; }
    StackPanel();

    // --- Orientation (REAL DP; default Vertical, not inherited) -----------
    // Typed round-trip on the Int32 value path, mirroring the alignment +
    // Visibility conventions. Also settable via Set/Get(PropertyId("Orientation")).
    [[nodiscard]] SetResult set_orientation(Orientation o);
    [[nodiscard]] Orientation orientation() const;

protected:
    // S129 real panel algorithm (see Element.cpp): MeasureOverride is
    // orientation-aware (vertical: {max child w, Σ child h}; horizontal:
    // {Σ child w, max child h}) and re-measures ONLY dirty children (S128);
    // ArrangeOverride stacks children and gives the LAST child the remaining
    // track (last-child-stretch), re-arranging ONLY dirty children (S128).
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;
};

} // namespace vaml
