#pragma once
// S1500 — per-class header for StatusBar (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Control.h"     // S1582 C — WPF `StatusBar : Control` base-fidelity re-base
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


// StatusBar — REAL control (S485). A docking item host that lays out its
// children along an edge (reuses the S470 DockPanel dock pattern; StatusBar
// items may be docked left/right). Classifier -> Solid.
class VAML_CORE_EXPORT StatusBar final : public Control
{
public:
    #include "vaml/core/generated/property/ids_StatusBar.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::StatusBar) }; }
    StatusBar();

    // --- Attached StatusBar.Dock (REAL DP, S485) --------------------------
    // The item's dock edge (Left=0 / Right=1, the WPF StatusBar left/right
    // dock). Stored on the child (the S043 attached-aware path). Typed statics.
    [[nodiscard]] static SetResult set_dock(DependencyObject& obj, std::int32_t value);
    [[nodiscard]] static std::int32_t dock(const DependencyObject& obj);

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    // StatusBar uses the generic children() list (a bar hosts many items).
};

} // namespace vaml
