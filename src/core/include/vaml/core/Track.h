#pragma once
// S1500 — per-class header for Track (segmented from Element.h).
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


// ===========================================================================
// TRACK / TICKBAR — the slider/scrollbar chrome surface (S551). `Track` is the
// division between the two repeat buttons (a slider/scrollbar's channel);
// `TickBar` renders the tick marks. Real UIElements classifying Solid (the
// chrome vertical-slice).
// ===========================================================================
class VAML_CORE_EXPORT Track : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Track.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Track) }; }
    Track();

    // `Minimum`/`Maximum`/`Value` (Double) — the spanned range the track
    // presents (the Slider/ScrollBar precedent).
    [[nodiscard]] SetResult set_minimum(double value);
    [[nodiscard]] double minimum() const;
    [[nodiscard]] SetResult set_maximum(double value);
    [[nodiscard]] double maximum() const;
    [[nodiscard]] SetResult set_value(double value);
    [[nodiscard]] double value() const;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

} // namespace vaml
