#pragma once
// S1500 — per-class header for Image (segmented from Element.h).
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


// Image — REAL control (S483). Rides the S400_1/S202_1 icon asset pipeline: it
// resolves its Source (direct asset reference) or IconKey (resource key) through
// the S400_1 Icon machinery and renders the image at its box.
//
// S483 surface:
//   - Source (String, default "") — a packaged icon asset / direct reference.
//   - IconKey (String, default "") — the S360_1 resource key resolved via the
//     S400_1 Icon machinery (wins over Source when both are set, per ADR-015).
//   - Stretch (Int32, default None=0 — reuses the S400_1 IconStretch enum).
//   - Width / Height (Double, default 0 = auto) — the image's logical box.
//
// CLASSIFIER: Image classifies to Monochrome (the image-texture path — mirrors
// the S400_1 Icon; the headless default emits the fallback glyph via
// IconGlyphPlan/IconBestFit; the real atlas quad is the S409_1-style render
// path, recorded NO-GAP not silent).
class VAML_CORE_EXPORT Image final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Image.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Image) }; }
    Image();

    [[nodiscard]] SetResult set_source(std::string value);
    [[nodiscard]] std::string source() const;
    [[nodiscard]] SetResult set_icon_key(std::string value);
    [[nodiscard]] std::string icon_key() const;
    [[nodiscard]] SetResult set_stretch(std::int32_t value);
    [[nodiscard]] std::int32_t stretch() const;
    // Width/Height are the base UIElement WPF-style layout DPs (auto/NaN — the
    // S123 reconciler applies them, recorded NO-GAP not silent).

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

    // --- S1591 / D7 (item C) — Image.OnRender (WPF Image.cs:246) --------------
    // `protected override void OnRender(DrawingContext dc)`:
    //     ImageSource imageSource = Source;
    //     if (imageSource == null) return;
    //     dc.DrawImage(imageSource, new Rect(new Point(), RenderSize));
    // VAML bridges its authored Source/IconKey identity into an IconImageSource
    // (the ImageSource `DrawImage` consumes) and draws it at the arranged ink box;
    // the vulkan render backend resolves the asset (S640/S483). A null/empty
    // Source draws nothing (the WPF null guard).
    void OnRender(DrawingContext& drawingContext) override;
};

} // namespace vaml
