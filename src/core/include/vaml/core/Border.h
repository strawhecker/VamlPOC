#pragma once
// S1500 — per-class header for Border (segmented from Element.h).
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


// Border — REAL control (S481). A WPF-faithful single-content decorator that
// draws a border (BorderBrush/BorderThickness/CornerRadius) around its single
// child, with Padding between the border and the content. This is the FIRST
// production user of the dormant `MaterialKind::Border` + `border_rect(...)`
// path — the S205 Border pipeline is made LIVE at S481 (a real NO-GAP closure).
//
// S481 surface:
//   - BorderBrush (BrushId, default 0) — the stroke brush (resolved via the
//     S364 brush read, mirrors Text).
//   - BorderThickness (Thickness, default 0) — the four-edge stroke width.
//   - CornerRadius (Thickness, default 0) — the corner rounding (a uniform/2-
//     value thickness; the stroke path uses the vertical-slice box).
//   - Padding (Thickness, default 0) — the inset between border and content.
//   - Single content child (Window-faithful slot: set_content/content()).
//
// MEASURE/ARRANGE: MeasureOverride measures the single child + insets by
// Padding/BorderThickness; ArrangeOverride arranges the child into the inner
// slot (the base bezel is drawn by the classifier). The classifier emits the
// Border material (border_rect) at the arranged box — the FIRST live Border.
class VAML_CORE_EXPORT Border final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Border.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Border) }; }
    Border();

    // --- Background (REAL DP; Brush OBJECT, default null) -------------------
    // WPF Border.Background = Panel.BackgroundProperty.AddOwner(typeof(Border))
    // (Border.cs). Null by default (no fill).
    [[nodiscard]] SetResult set_background(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> background() const;

    // --- BorderBrush (REAL DP; Brush OBJECT, default shared opaque black) --
    // S643b-1 (closes D1): the WPF-faithful stroke brush object read.
    [[nodiscard]] SetResult set_border_brush(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> border_brush() const;

    // --- BorderThickness (REAL DP; Thickness, default 0) ------------------
    [[nodiscard]] SetResult set_border_thickness(vaml::Thickness value);
    [[nodiscard]] vaml::Thickness border_thickness() const;

    // --- CornerRadius (REAL DP; Thickness, default 0) ---------------------
    [[nodiscard]] SetResult set_corner_radius(vaml::Thickness value);
    [[nodiscard]] vaml::Thickness corner_radius() const;

    // --- Padding (REAL DP; Thickness, default 0) --------------------------
    [[nodiscard]] SetResult set_padding(vaml::Thickness value);
    [[nodiscard]] vaml::Thickness padding() const;

    // --- Content child (WPF-faithful single-content slot) -----------------
    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;
    // WPF Border.OnRender (Border.cs) — draws Background + border, selecting the
    // SIMPLE rectangle/line path or the COMPLEX geometry path exactly as WPF's
    // _useComplexRenderCodePath decision (Border.cs ArrangeOverride).
    void OnRender(DrawingContext& drawingContext) override;

private:
    UIElement* content_ = nullptr;
};

} // namespace vaml
