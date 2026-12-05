#pragma once
// S1500 — per-class header for Polyline (segmented from Element.h).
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
#include "vaml/core/Shape.h"

namespace vaml {


class VAML_CORE_EXPORT Polyline : public Shape
{
public:
    #include "vaml/core/generated/property/ids_Polyline.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Polyline) }; }
    Polyline();

    // `Points` — authored point list (see Polygon). Open (no closing figure).
    [[nodiscard]] SetResult set_points(std::string points);
    [[nodiscard]] const std::vector<std::pair<float, float>>& points() const noexcept;
    [[nodiscard]] bool parsed() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    // WPF Polyline.DefiningGeometry (Polyline.cs:92) — the authored `Points` as an
    // OPEN PathGeometry (no closing figure). Drawn by the inherited Shape.OnRender.
    [[nodiscard]] std::shared_ptr<Geometry> defining_geometry() const override;

private:
    std::shared_ptr<void> state_;
};

} // namespace vaml
