#pragma once
// S1500 — per-class header for TextBlock (segmented from Element.h).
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


// TextBlock — REAL control (S400). 11k-1 (dep:S400) RETIRES the invented `Text`
// name (S087) and re-bases the authored text leaf onto the WPF-true `TextBlock`
// (TextBlock : FrameworkElement — NOT a Control; in VAML the framework-element
// branch IS UIElement, so TextBlock : UIElement is the faithful mapping). The
// semantic content carries over unchanged under the correct name: re-based onto
// UIElement so it participates in the visual tree + Measure/Arrange layout, and
// supplies a REAL per-control material (MaterialKind::Text via the S400
// classifier) so the S207 encoder + the vulkan build_text_glyph_items emit SDF
// glyph quads. S167_1 corrective convention: the S400 Text history is
// SUPERSEDED BY 11k-1 (TextBlock), preserved, never edited to hide the error.
//
// WPF-FAITHFUL surface (title alignment, review-confirmed):
//   - Text   (String, default "") — the content. `<TextBlock>label</TextBlock>`
//     inline content lands here via the reader's TextBlock content routing
//     (WPF IAddChild behavior, 11k-1).
//   - FontSize (Double, default 12 — SystemFonts.ThemeMessageFontSize @96 DPI) — glyph em size.
//   - FontWeight (Int32, default Normal=0 — reuses the S206 convention).
//   - Foreground (BrushId, default 0 = a resolved default opaque black) — the
//     WPF-faithful "foreground is a BRUSH" read: WPF TextBlock.Foreground is a
//     Brush (TextElement.ForegroundProperty.AddOwner). A BrushId maps to a
//     registered brush via the S364 SolidColorBrush; an unresolvable id falls
//     back to opaque black + reports through the S250_1 diagnostics channel
//     (NO silent — mirrors binding diagnostics). ADR-011 held (render stays
//     vulkan; the Brush itself is core data).
//
// MEASURE/ARRANGE (the S123/S127 seams): MeasureOverride runs text_layout_plan
// with default_text_metric (a fontSize-based estimate, device-free) so the
// TextBlock measures to its WRAPPED line extent; the real per-glyph advance +
// UV data come from the vulkan SDF atlas at RENDER time (build_text_glyph_items),
// where the wrap is RE-COMPUTED with the REAL advances — the Measure basis and
// the render basis use the same wrap RULE, so the box they occupy matches.
// NO-GAP: real atlas-driven metrics + glyph UVs + the Text material are
// authored at the renderer (S400 build_text_glyph_items), NOT silently
// backfilled here. The TextBlock font/padding DP-owner split (its own DPs, not
// Control's) is 11k-8's scope — not pre-empted here.
// [MINIMAL REAL] TextBlock — RESOLVED BY 11k-1 (S087 seed → TextBlock; S400 real
// content re-based). Do NOT extend silently; do NOT backfill.
// WPF-faithful finality (Source: Controls\TextBlock.cs): the CLASS is NOT sealed
// (`public class TextBlock : FrameworkElement, IContentHost, IAddChildInternal,
// IServiceProvider` — TextBlock.cs:44) while the METHOD IS sealed
// (`protected sealed override void OnRender(DrawingContext ctx)` — :1475).
// Translated exactly: non-final class + `final` OnRender (the prior `class
// TextBlock final` conflated the two and forbade derivation WPF allows).
class VAML_CORE_EXPORT TextBlock : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_TextBlock.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::TextBlock) }; }
    TextBlock();
    [[nodiscard]] SetResult set_text(std::string value);
    [[nodiscard]] std::string text() const;

    // --- FontSize (REAL DP; Double, default 12 — theme-message-font @96 DPI, validated >= 0) ---
    [[nodiscard]] SetResult set_font_size(double value);
    [[nodiscard]] double font_size() const;

    // --- FontWeight (REAL DP; Int32, default Normal=0) -------------------
    // Reuses the S206 glyph convention (Normal=0). Not authoritative yet — the
    // embedded font is single-weight; the DP is the WPF-faithful surface the
    // future multi-weight font resolves. Recorded, not silent.
    [[nodiscard]] SetResult set_font_weight(std::int32_t value);
    [[nodiscard]] std::int32_t font_weight() const;

    // --- Foreground (REAL DP; Brush OBJECT, default shared opaque black) ---
    // S643b-1 (closes D1): the WPF-faithful read — Foreground IS a Brush object
    // (TextBlock.ForegroundProperty AddOwner of the TextElement brush DP). The
    // DP holds a std::shared_ptr<Brush>; the renderer reads brush->color()
    // directly (resolve_foreground_brush). The int32 BrushId accessor is
    // REMOVED (WPF never exposes an int brush accessor).
    [[nodiscard]] SetResult set_foreground(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> foreground() const;

protected:
    // S400 real TextBlock algorithm (see Element.cpp): MeasureOverride runs the
    // S400 text_layout_plan (default_text_metric basis, device-free) and returns
    // the wrapped extent {measuredWidth, measuredHeight}. ArrangeOverride is the
    // base no-op (a leaf places nothing). The render-time glyph emitter
    // (build_text_glyph_items, vulkan) re-runs the same wrap rule with the REAL
    // atlas advances.
    vaml::Size MeasureOverride(const vaml::Size& available) override;

    // --- S1591 / D7 (item C) — TextBlock.OnRender (WPF TextBlock.cs:1475) ------
    // `sealed override void OnRender(DrawingContext ctx)`: draws the content's
    // text lines. VAML builds a FormattedText from the Text/FontSize/Foreground
    // DPs and routes it through the WPF public-non-virtual DrawingContext::DrawText,
    // which the S1591 sink backend turns into the real per-glyph SDF atlas quads
    // (S400 wrap engine + S409_1 atlas emitter). `final` == the WPF `sealed
    // override` (TextBlock.cs:1475) — the METHOD is sealed, the class is not.
    void OnRender(DrawingContext& drawingContext) final;
};

} // namespace vaml
