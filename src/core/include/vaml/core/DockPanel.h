#pragma once
// S1500 — per-class header for DockPanel (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/Panel.h" // S1501 - WPF: `public class DockPanel : Panel` (DockPanel.cs:55) // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// DockPanel — REAL panel control (S470, Sprint 11c). The ONLY missing layout
// container (StackPanel S129 / Grid S131 / WrapPanel S134 / Canvas S136 are
// ALREADY REAL). A WPF-faithful dock-stacking panel: each child is docked to an
// edge (Left/Right/Top/Bottom) in document order, consuming that edge's track,
// and the LAST child fills the remaining interior slot.
//
// WPF-FAITHFUL ALGORITHM (S470):
//   * ATTACHED `DockPanel.Dock` DP — Int32 path (enum Dock { Left=0, Top=1,
//     Right=2, Bottom=3 }), owner "DockPanel", globally registered via
//     the S043 attached-aware machinery. `DockPanel::set_dock/get_dock` typed
//     statics store the dock on ANY DependencyObject (a child). DEFAULT = Left (0)
//     — WPF's `DockPanel.Dock` default is Dock.Left; the Fill-slot behavior is the
//     positional LAST-child rule below (LastChildFill, not a Dock value).
//     This RESOLVES the S462-recorded NO-GAP ("DockPanel.Dock float is S470")
//     at its own step.
//   * MeasureOverride: children are offered UNBOUNDED on both axes (the S123
//     infinity rule — a docked child measures at its natural content extent),
//     accumulating the consumed track: Left/Right consume width, Top/Bottom
//     consume height; the LAST child (Fill) takes the REMAINING slot. DesiredSize
//     = Σ consumed tracks. Dirty-respect (S128): re-measure ONLY is_measure_dirty()
//     children.
//   * ArrangeOverride: children are placed at cumulative dock origins, honoring
//     the child's OWN alignment + margin via child->Arrange (S124
//     compute_final_rect). The LAST (Fill) child takes the remaining interior.
//     Dirty-respect: re-arrange ONLY is_arrange_dirty() children.
//
// classify_element/classify_merge_element -> MaterialKind::Solid (the S207/S212
// classifier seam — a DockPanel renders as a solid fill at its arranged box,
// exactly like the other real panels).
class VAML_CORE_EXPORT DockPanel : public Panel
{
public:
    #include "vaml/core/generated/property/ids_DockPanel.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::DockPanel) }; }
    DockPanel();

    // --- ATTACHED DockPanel.Dock (REAL DP, S470) --------------------------
    // The child's dock edge. The key is owned by DockPanel but the value is
    // stored on any DependencyObject (the S043 attached-aware path). Default
    // Left (0) — WPF's DockPanel.Dock default; the Fill-slot is the positional
    // last-child rule, not a Dock value. Typed statics:
    [[nodiscard]] static SetResult set_dock(DependencyObject& obj, std::int32_t value);
    [[nodiscard]] static std::int32_t dock(const DependencyObject& obj);

protected:
    // S470 real panel algorithm (see Element.cpp): MeasureOverride measures
    // children unbounded + accumulates the consumed dock tracks; the last
    // (Fill) child takes the remaining slot. ArrangeOverride places children
    // at cumulative dock origins. Dirty-respect (S128).
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;
};

} // namespace vaml
