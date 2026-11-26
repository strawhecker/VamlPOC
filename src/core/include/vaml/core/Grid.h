#pragma once
// S1500 — per-class header for Grid (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/Panel.h" // S1501 — WPF: `public class Grid : Panel, IAddChild` (Grid.cs:30) // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// Grid — REAL panel control (S131). RESOLVES the S087 MINIMAL REAL seed at its
// own sprint (NO-GAP, not a backfill). Re-based onto UIElement (was
// DependencyObject) so it participates in the visual tree + Measure/Arrange.
//
// S131 delivers the row/column DEFINITION model + Absolute/Auto/Star
// resolution + the BASIC no-span cell measure/arrange. Span support
// (RowSpan/ColumnSpan) + the extended two-pass math is S132's NAMED scope;
// the exhaustive star+span suite is S133 — recorded NO-GAP, not silent.
//
// TRACK DEFINITIONS ride the registerable rows/columns vectors (below), so a
// Grid can be declared in VAML as Grid.RowDefinitions / Grid.ColumnDefinitions
// child collections of RowDefinition/ColumnDefinition objects. Children are
// placed into cells via the ATTACHED Grid.Row / Grid.Column DPs.
//
// NO-GAP hand-off (recorded, not silent): S132 = RowSpan/ColumnSpan + the
// extended measure/arrange math (cells consumed by spans, two-pass); S133 =
// exhaustive star-sizing + span test suite.
class VAML_CORE_EXPORT Grid : public Panel
{
public:
    #include "vaml/core/generated/property/ids_Grid.inc"
    Grid();
    // S131: the pimpl owns the row/column definition vectors, so the
    // destructor must be out-of-line (default) for Impl to be complete here.
    ~Grid() override;

    // --- Track definitions (REAL, S131) ----------------------------------
    // Row/column definitions are owned vectors managed by the Grid. Default:
    // one Auto-size row + one Auto-size column (a Grid with no definitions
    // still has a single implicit Auto track). Setters take an owned vector;
    // getters return a const view for inspection.
    void set_row_definitions(std::vector<RowDefinition> rows);
    void set_column_definitions(std::vector<ColumnDefinition> cols);
    [[nodiscard]] const std::vector<RowDefinition>& row_definitions() const noexcept;
    [[nodiscard]] const std::vector<ColumnDefinition>& column_definitions() const noexcept;

    // --- ATTACHED Grid.Row / Grid.Column (REAL DPs, S131) ----------------
    // The cell position of a child. These are ATTACHED properties: the key is
    // owned by Grid but the value is stored on any DependencyObject (the S043
    // attached-aware path). Default 0 (a child with no explicit cell lands in
    // row 0, column 0). Int32 value path; globally registered under owner
    // "Grid" via the S043 attached-aware machinery. Typed statics.
    // NOTE: Grid.Row/Column select the ANCHOR cell; a child whose
    // RowSpan/ColumnSpan (S132) > 1 fills the merged cell starting at the
    // anchor.
    [[nodiscard]] static SetResult set_row(DependencyObject& obj, std::int32_t value);
    [[nodiscard]] static std::int32_t row(const DependencyObject& obj);
    [[nodiscard]] static SetResult set_column(DependencyObject& obj, std::int32_t value);
    [[nodiscard]] static std::int32_t column(const DependencyObject& obj);

    // --- ATTACHED Grid.RowSpan / Grid.ColumnSpan (REAL DPs, S132) --------
    // The number of rows/columns a child CELL SPANS (RowSpan rows × ColumnSpan
    // columns). S132 extends the S131 basic no-span cells with the span
    // dimension ("cells consumed by spans") + the span-aware two-pass math.
    // Same S043 attached-aware model as Grid.Row/Grid.Column (value stored on
    // the child). Default 1 (a child without an explicit span occupies exactly
    // one cell). Spans clamp to ≥ 1 and to grid bounds. Typed statics:
    [[nodiscard]] static SetResult set_row_span(DependencyObject& obj, std::int32_t value);
    [[nodiscard]] static std::int32_t row_span(const DependencyObject& obj);
    [[nodiscard]] static SetResult set_column_span(DependencyObject& obj, std::int32_t value);
    [[nodiscard]] static std::int32_t column_span(const DependencyObject& obj);

protected:
    // S131/S132 real panel algorithm (see Element.cpp): MeasureOverride resolves
    // row/col track lengths (span-aware two-pass, S132) then measures each
    // child into its (merged or single) cell, re-measuring ONLY dirty children
    // (S128); ArrangeOverride places each child into its cell/merged-span rect,
    // re-arranging ONLY dirty children (S128).
    // row/col track lengths then measures each non-spanning child into its
    // cell, re-measuring ONLY dirty children (S128); ArrangeOverride places
    // each cell child at its cell origin + size, re-arranging ONLY dirty
    // children (S128). Basic no-span scope: spans are S132's named step.
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    // S146 (refactor gate): the pimpl is COLLAPSED — the owned row/column
    // definition vectors are now plain by-value members (no Impl heap node, no
    // impl_-> trampoline). A default-constructed Grid has ONE implicit Auto row
    // + ONE implicit Auto column (track definitions are created by the ctor).
    std::vector<RowDefinition>     rows_;
    std::vector<ColumnDefinition>  cols_;
};

} // namespace vaml
