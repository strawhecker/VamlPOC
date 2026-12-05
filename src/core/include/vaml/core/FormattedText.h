#pragma once
// VAML FormattedText â€” 1:1 with PresentationCore System/Windows/Media/
// FormattedText.cs. A concrete text-run value object: it stores the text + the
// font/brush/constraint INPUTS (the WPF-Faithful `Set*` surface) and computes
// its measured metrics via the S400 TextLayout seam (`text_layout_plan` +
// `default_text_metric`) â€” NOT fabricated numbers and NOT a stub. The vulkan
// renderer consumes this object via DrawingContext::DrawText.
//
// PORT MODEL (faithful to this codebase, not a divergence introduced here):
//   * FontFamily is modeled as a String (Control.FontFamily DP, see TextBlock.h).
//   * FontWeight / FontStyle / FontStretch are modeled as Int32 (TextBlock.h:
//     "FontWeight (Int32, default Normal=0)").
//   * CultureInfo / NumberSubstitution / TextDecorationCollection / Typeface are
//     NOT yet modeled anywhere in core; the WPF `Set*` overloads that take them
//     are marked [MINIMAL REAL] below and resolve when those types are
//     translated (each their own step) â€” never silently dropped from layout.
//
// [MINIMAL REAL] FormattedText â€” RESOLVED BY S409_1 (TextBlock/DrawText render).
//   Do NOT extend silently; do NOT backfill. The metric reads below are the real
//   S400 seam, kept-and-extended (not throwaway).

#include "vaml/core/export.h"
#include "vaml/core/FlowDirection.h"
#include "vaml/core/Geometry.h" // Point, Size

#include <memory>
#include <string>

namespace vaml {

class Brush;
class Geometry;

class VAML_CORE_EXPORT FormattedText
{
public:
    // FormattedText.cs:381/412 â€” ctors (Text, emSize [, foreground]).
    explicit FormattedText(std::string text, double emSize);
    FormattedText(std::string text, double emSize, std::shared_ptr<Brush> foreground);

    // FormattedText.cs:460 â€” public string Text { get; }
    [[nodiscard]] const std::string& Text() const noexcept { return text_; }

    // ---- measured metrics: FormattedText.cs:1487/1419/1442/1510 ----
    // Width / Height / Baseline are computed by the S400 seam (real layout),
    // honoring MaxTextWidth (formatted constraint) when set.
    [[nodiscard]] double width() const;
    [[nodiscard]] double height() const;
    [[nodiscard]] double baseline() const;
    [[nodiscard]] double extent() const;
    [[nodiscard]] double min_width() const;

    // ---- Set* surface: FormattedText.cs (formatted-input mutators) ----
    void SetForegroundBrush(std::shared_ptr<Brush> foreground);
    void SetFontFamily(std::string family);
    void SetFontSize(double emSize);
    void SetFontWeight(int weight);
    void SetFontStyle(int style);
    void SetFontStretch(int stretch);
    void SetMaxTextWidth(double maxWidth);
    void SetMaxTextHeight(double maxHeight);
    void SetLineHeight(double lineHeight);
    void SetFlowDirection(FlowDirection direction);
    void SetTrimming(int trimming);

    // ---- getters (mirror the stored inputs) ----
    [[nodiscard]] const std::shared_ptr<Brush>& foreground_brush() const noexcept { return foreground_; }
    [[nodiscard]] const std::string& font_family() const noexcept { return fontFamily_; }
    [[nodiscard]] double font_size() const noexcept { return emSize_; }
    [[nodiscard]] int font_weight() const noexcept { return fontWeight_; }
    [[nodiscard]] int font_style() const noexcept { return fontStyle_; }
    [[nodiscard]] int font_stretch() const noexcept { return fontStretch_; }
    [[nodiscard]] double max_text_width() const noexcept { return maxTextWidth_; }
    [[nodiscard]] double max_text_height() const noexcept { return maxTextHeight_; }
    [[nodiscard]] double line_height() const noexcept { return lineHeight_; }
    [[nodiscard]] FlowDirection flow_direction() const noexcept { return flowDirection_; }

private:
    // The layout width the seam is fed: the explicit MaxTextWidth when set (> 0),
    // else an unbounded width so the run measures to its natural extent.
    [[nodiscard]] float layout_available_width() const;

    std::string            text_;
    double                 emSize_        = 12.0;   // WPF SystemFonts default em size basis
    std::string            fontFamily_;             // String (port model)
    int                    fontWeight_    = 0;      // Int32, Normal=0 (port model)
    int                    fontStyle_     = 0;      // Int32, Normal=0 (port model)
    int                    fontStretch_   = 0;      // Int32, Normal=0 (port model)
    std::shared_ptr<Brush> foreground_;             // null => default black at draw
    double                 maxTextWidth_  = 0.0;    // 0 => unbounded
    double                 maxTextHeight_ = 0.0;    // 0 => unbounded
    double                 lineHeight_    = 0.0;    // 0 => fontSize * 1.2 (seam default)
    FlowDirection          flowDirection_ = FlowDirection::LeftToRight;
    int                    trimming_      = 0;      // TextTrimming Int32 (None=0)
};

} // namespace vaml
