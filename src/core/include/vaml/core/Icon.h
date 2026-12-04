#pragma once
// S1500 — per-class header for Icon (segmented from Element.h).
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


// Icon — the REAL S400_1 control (per ADR-015). The DP surface + the resolution
// contract live here (core, ADR-011 control logic); the RENDER side (the quad
// UVs through the cached icon provider + the best-fit + the fallback glyph) is
// the vulkan/presentation step, consumed at the classifier. NO-GAP recorded
// (not silent):
//   - IconKey -> resolve_icon (S360_1) -> the icon asset (S202_1 raster).
//   - The S213_1 DPI best-fit (logical size × last_framebuffer_scale) + the
//     cached IconBestFitCache decision + the monochrome sample = the RENDER
//     step this control feeds with its DPs.
//   - The FALLBACK GLYPH + structured diagnostic for a missing/unsupported/
//     out-of-set asset = the render/classifier step (mirrors binding
//     diagnostics via the S250_1 channel; NEVER silent, NEVER a crash).
class VAML_CORE_EXPORT Icon final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Icon.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Icon) }; }
    Icon();

    // --- IconKey (REAL DP; String, default "") -----------------------------
    [[nodiscard]] SetResult set_icon_key(std::string value);
    [[nodiscard]] std::string icon_key() const;

    // --- Source (REAL DP; String, default "") ------------------------------
    [[nodiscard]] SetResult set_source(std::string value);
    [[nodiscard]] std::string source() const;

    // --- TintMode (REAL DP; Int32, default Preserve=0) ---------------------
    [[nodiscard]] SetResult set_tint_mode(std::int32_t value);
    [[nodiscard]] std::int32_t tint_mode() const;

    // --- Foreground (REAL DP; Brush OBJECT, default shared opaque black) ---
    // S643b-1 (closes D1): the Monochrome tint color as a Brush OBJECT.
    [[nodiscard]] SetResult set_foreground(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> foreground() const;

    // --- Width (REAL DP; Double, default 0 = auto) -------------------------
    [[nodiscard]] SetResult set_width(double value);
    [[nodiscard]] double width() const;

    // --- Height (REAL DP; Double, default 0 = auto) ------------------------
    [[nodiscard]] SetResult set_height(double value);
    [[nodiscard]] double height() const;

    // --- Stretch (REAL DP; Int32, default None=0) --------------------------
    [[nodiscard]] SetResult set_stretch(std::int32_t value);
    [[nodiscard]] std::int32_t stretch() const;

protected:
    // S400_1 real Icon algorithm (see Element.cpp): MeasureOverride honors the
    // Width/Height DPs (0 = the authored natural size when the asset resolves;
    // a bounded offer wraps to the DP extent or the natural size). The base
    // ArrangeOverride is the no-op (a leaf places nothing); the render quad is
    // emitted by the vulkan classifier.
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

} // namespace vaml
