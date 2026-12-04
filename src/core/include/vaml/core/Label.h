#pragma once
// S1500 — per-class header for Label (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ContentControl.h" // S1582 C — WPF `Label : ContentControl : Control` (base-fidelity re-base)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ---------------------------------------------------------------------------
// SPRINT 11d (S480–S486) — the core display + input controls. All are REAL
// re-based UIElements (not seeds): each participates in the visual tree +
// Measure/Arrange + the classifier (ADR-011 — "how to render" stays out of
// core; the render material is authored at the vulkan/presentation classifier).
// None of these adds a new MaterialKind; they reuse Solid / Border / Text /
// Monochrome. No ContentControl base class is introduced here (the control-
// content abstraction is the S649 continuation, recorded NO-GAP not silent).
// ---------------------------------------------------------------------------

// Label — REAL control (S480). S1582 C base-fidelity re-base: WPF
// `Label : ContentControl : Control` (WPF Label.cs). Previously mis-based on
// FrameworkElement, which made every Control-inherited DP (FontSize/FontFamily/
// HorizontalContentAlignment) unreachable through Label's real ancestry — the
// legacy universal-tail resolver masked it. It is now a real ContentControl; its
// Content DP is rendered through the S400 Text glyph path.
//
// S480 surface:
//   - Content (String, default "") — the label text.
//   - FontSize (Double, default 12 — theme-message-font @96 DPI, validated >= 0).
//   - FontFamily (String, default "") — a font family name (the embedded font
//     is single-weight; the DP is the WPF-faithful surface).
//   - Foreground (BrushId, default 0) — the WPF-faithful brush read (mirrors
//     Text; unresolved -> opaque black + diagnostic).
//   - HorizontalContentAlignment (Int32, default Left=0 — reuses the S122
//     alignment convention).
//
// MEASURE: MeasureOverride wraps the Content via the S400 text_layout_plan
// (the S400 basis) so the Label sizes to its wrapped text extent. The render
// material is the CLASSIFIER's (Solid at the vertical slice; the content glyphs
// defactor to the S400 Text path, recorded NO-GAP not silent).
class VAML_CORE_EXPORT Label final : public ContentControl
{
public:
    #include "vaml/core/generated/property/ids_Label.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Label) }; }
    Label();

    // --- Content (REAL DP; String, default "") ----------------------------
    [[nodiscard]] SetResult set_content(std::string value);
    [[nodiscard]] std::string content() const;

    // --- FontSize (REAL DP; Double, default 12 — theme-message-font @96 DPI, validated >= 0) --
    [[nodiscard]] SetResult set_font_size(double value);
    [[nodiscard]] double font_size() const;

    // --- FontFamily (REAL DP; String, default "") -------------------------
    [[nodiscard]] SetResult set_font_family(std::string value);
    [[nodiscard]] std::string font_family() const;

    // --- Foreground (REAL DP; Brush OBJECT, default shared opaque black) ---
    // S643b-1 (closes D1): the WPF-faithful brush-object read.
    [[nodiscard]] SetResult set_foreground(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> foreground() const;

    // --- HorizontalContentAlignment (REAL DP; Int32, default Left=0) ------
    [[nodiscard]] SetResult set_horizontal_content_alignment(std::int32_t value);
    [[nodiscard]] std::int32_t horizontal_content_alignment() const;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

} // namespace vaml
