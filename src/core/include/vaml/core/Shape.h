#pragma once
// S1500 — per-class header for Shape (segmented from Element.h).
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
// SHAPE — the WPF-faithful abstract geometry-leaf base (Shape.cs). A Shape is
// a UIElement that draws a stroked/filled geometry: it carries the shared
// Fill/Stroke/StrokeThickness DPs (on the abstract base, exactly like WPF) +
// the authored measure hint. Rectangle/Ellipse/Line (S11d) keep their
// equivalent DP surface (a Shape-equivalent, recorded in the S649
// continuation); the S551 leaves Path/Polygon/Polyline derive this REAL base so
// the WPF Shape ancestry is honored (ADR: the DAG's closure-under-ancestry
// invariant). NOT an authorable factory element (abstract — the 11k-4
// precedent keeps abstract bases unregistered).
//
// CLASSIFIER: Path/Polygon/Polyline -> Solid via the S551 arm (the authored
// points/geometry raster token), Rectangle/Ellipse/Line -> the existing S482
// arms. The curved outline is the S209/S649 curved-shape continuation (recorded
// NO-GAP not silent).
class VAML_CORE_EXPORT Shape : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Shape.inc"
    Shape() = default;
    ~Shape() override;

    [[nodiscard]] SetResult set_fill(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> fill() const;
    [[nodiscard]] SetResult set_stroke(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> stroke() const;
    [[nodiscard]] SetResult set_stroke_thickness(double value);
    [[nodiscard]] double stroke_thickness() const;

protected:
    // A shape's authored measure hint (the intrinsic box): the base reports the
    // S123 reconciler's Width/Height-driven box; concrete leaves (Path from its
    // Data bounds, Polygon/Polyline from their Points) override.
    [[nodiscard]] virtual vaml::Size MeasureShape(const vaml::Size& available) const;
};

} // namespace vaml
