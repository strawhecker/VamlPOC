#pragma once
// S1500 — per-class header for ToolBarTray (segmented from Element.h).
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


// ToolBarTray — REAL control (11k-2). The ToolBar host: a Panel-faithful
// container that lays its ToolBar children out along the tray orientation.
// WPF-faithful branch: ToolBarTray : Panel (own Orientation/IsLocked surface).
class VAML_CORE_EXPORT ToolBarTray final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_ToolBarTray.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ToolBarTray) }; }
    ToolBarTray();

    // --- Orientation (REAL DP; Int32, default Horizontal=1) ---------------
    [[nodiscard]] SetResult set_orientation(Orientation o);
    [[nodiscard]] Orientation orientation() const;

    // --- IsLocked (REAL DP; Bool via Int32, default false) ----------------
    [[nodiscard]] SetResult set_is_locked(bool value);
    [[nodiscard]] bool is_locked() const;

    // --- Background (REAL DP; Brush, default null) — WPF ToolBarTray.cs:71-79,
    //     Panel.BackgroundProperty.AddOwner(ToolBarTray). Null = no fill. ------
    [[nodiscard]] SetResult set_background(std::shared_ptr<Brush> value);
    [[nodiscard]] std::shared_ptr<Brush> background() const;

protected:
    // ToolBarTray.cs:324-334 — paint the background brush across the render box.
    void OnRender(DrawingContext& drawingContext) override;

    // 11k-2 real ToolBarTray algorithm: lays its ToolBar children along the
    // tray orientation (a StackPanel-style host). The S123 finalizer applies
    // the stretch-vs-wrap.
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;
};

} // namespace vaml
