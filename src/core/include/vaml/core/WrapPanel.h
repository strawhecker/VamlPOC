#pragma once
// S1500 — per-class header for WrapPanel (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/Panel.h" // S1501 - WPF: `public class WrapPanel : Panel` (WrapPanel.cs:22) // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// WrapPanel — REAL panel control (S134). Flows children along the wrap axis
// (WrapDirection Horizontal: left-to-right rows; Vertical: top-to-bottom
// columns), WRAPPING to a new row/column when the boundary is exceeded, with
// each row/column ALIGNED (children share a line and align within its extent).
//
// NATURAL-WIDTH MEASURE BASIS: children are measured at NATURAL (unbounded)
// size so the wrap decision uses content-correct extents (the S123 infinity
// rule — a Stretch child given infinite wraps to content, never fabricates a
// size against infinity). At arrange each child is placed into its row/column
// slot = {cursor, rowOrigin, natural flow extent, row extent}, and child->Arrange
// (S124 compute_final_rect) honors the child's OWN alignment + Margin inside
// that slot — a Stretch child fills the row's cross extent while keeping its
// natural flow extent (the "aligned rows" headline).
//
// WrapDirection rides the Int32 value path (reuses the Orientation enum type:
// Vertical=0, Horizontal=1) with DEFAULT HORIZONTAL (WPF-faithful). The
// property name is "WrapDirection" (owner "WrapPanel") — deliberately NOT
// "Orientation", which StackPanel already owns in the global registry (a
// same-name pair under a different owner would be ambiguous to the S091
// dotted-key resolution). The flow/wrap/align algorithm lives in Element.cpp.
class VAML_CORE_EXPORT WrapPanel : public Panel
{
public:
    #include "vaml/core/generated/property/ids_WrapPanel.inc"
    WrapPanel();

    // --- WrapDirection (REAL DP; default Horizontal, not inherited) -------
    // Also settable via Set/Get(PropertyId("WrapDirection")).
    [[nodiscard]] SetResult set_wrap_direction(Orientation o);
    [[nodiscard]] Orientation wrap_direction() const;

protected:
    // S134 real panel algorithm (see Element.cpp): measure children at natural
    // unbounded size, wrap when the flow axis exceeds `available`; DesiredSize
    // = {max row width, Σ row heights} (Horizontal) / {Σ col widths, max col
    // height} (Vertical); arrange lays children into row/column slots honoring
    // each child's own alignment within the row extent. Dirty-respect (S128):
    // re-measure/re-arrange ONLY dirty children.
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;
};

} // namespace vaml
