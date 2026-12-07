#pragma once
// S1500 — per-class header for TickBar (segmented from Element.h).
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

// TickBarPlacement (WPF Primitives\TickBar.cs:18-44) — how the tick bar is
// positioned relative to its target (exact ordinals: Left=0, Top=1, Right=2,
// Bottom=3).
enum class TickBarPlacement
{
    Left   = 0,
    Top    = 1,
    Right  = 2,
    Bottom = 3,
};

class VAML_CORE_EXPORT TickBar : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_TickBar.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::TickBar) }; }
    TickBar();

    // `Minimum`/`Maximum` (Double) + `IsDirectionReversed` (Bool) — the tick
    // population contract (Slider/ScrollBar precedent). NOTE: WPF TickBar has NO
    // `Frequency` DP (Primitives\TickBar.cs) — the prior VAML `Frequency` pair was
    // a PHANTOM and is DESTROYED (Rule 4); the real member is `TickFrequency`
    // (TickBar.cs:190-209, a Slider AddOwner), below.
    [[nodiscard]] SetResult set_minimum(double value);
    [[nodiscard]] double minimum() const;
    [[nodiscard]] SetResult set_maximum(double value);
    [[nodiscard]] double maximum() const;
    [[nodiscard]] SetResult set_is_direction_reversed(bool value);
    [[nodiscard]] bool is_direction_reversed() const;

    // --- Fill (Brush, default null) — WPF TickBar.cs:73-95 ---------------
    [[nodiscard]] SetResult set_fill(std::shared_ptr<Brush> value);
    [[nodiscard]] std::shared_ptr<Brush> fill() const;

    // --- Placement (TickBarPlacement, default Top=1) — TickBar.cs:265-289 --
    [[nodiscard]] SetResult set_placement(TickBarPlacement value);
    [[nodiscard]] TickBarPlacement placement() const;

    // --- ReservedSpace (double, default 0) — TickBar.cs:298-321 ----------
    [[nodiscard]] SetResult set_reserved_space(double value);
    [[nodiscard]] double reserved_space() const;

    // --- TickFrequency (double, default 1.0) — Slider.TickFrequency AddOwner
    //     (TickBar.cs:190-209). --------------------------------------------
    [[nodiscard]] SetResult set_tick_frequency(double value);
    [[nodiscard]] double tick_frequency() const;

    // --- Ticks (DoubleCollection) — Slider.Ticks AddOwner (TickBar.cs:216-239).
    //     The authored value rides the shared Object carrier; parsed to doubles. -
    [[nodiscard]] SetResult set_ticks(const DoubleCollection& value);
    [[nodiscard]] DoubleCollection ticks() const;

    // --- SelectionStart / SelectionEnd (double) — Slider AddOwner ---------
    [[nodiscard]] SetResult set_selection_start(double value);
    [[nodiscard]] double selection_start() const;
    [[nodiscard]] SetResult set_selection_end(double value);
    [[nodiscard]] double selection_end() const;

    // --- IsSelectionRangeEnabled (bool) — Slider AddOwner -----------------
    [[nodiscard]] SetResult set_is_selection_range_enabled(bool value);
    [[nodiscard]] bool is_selection_range_enabled() const;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    // WPF TickBar.cs:346-660 — draw the ticks + selection ticks.
    void OnRender(DrawingContext& drawingContext) override;
};

} // namespace vaml
