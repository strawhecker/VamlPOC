#pragma once
// S1500 — per-class header for InkCanvas (segmented from Element.h).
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
// DRAWING / MEDIA / EMBEDDED TAIL (S554, dep:S553). InkCanvas/InkPresenter (the
// DONE-classified stylus/mouse stroke surface + the Strokes DP), MediaElement
// (Source/Volume/IsMuted + the Media* routed events). WebBrowser/ViewPort3D are
// RE-AFFIRMED dependencies on the S520 import/inject seam (a host-linked foreign
// surface, NOT a VAML-owned native type) — reclassified OUT-OF-SCOPE(11m) in the
// DAG at S559 (recorded NO-GAP not silent).
// ===========================================================================
class VAML_CORE_EXPORT InkCanvas final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_InkCanvas.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::InkCanvas) }; }
    InkCanvas();

    // `Strokes` — the authored stroke collection (a real data surface: the
    // stylus/mouse strokes the canvas collects, authored as a token list). The
    // strokes are REAL authored data consumed by the renderer as the ink path;
    // the S649 continuation owns the per-stroke stroke-pen sculpting.
    [[nodiscard]] SetResult set_strokes(std::string value);
    [[nodiscard]] std::string strokes() const;
    [[nodiscard]] SetResult set_active_stroke(std::string value);
    [[nodiscard]] std::string active_stroke() const;
    // S643b-1 (closes D1): Background as a Brush OBJECT (InkCanvas.Background
    // is a Brush in WPF). The int32 accessor is REMOVED.
    [[nodiscard]] SetResult set_background(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> background() const;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

} // namespace vaml
