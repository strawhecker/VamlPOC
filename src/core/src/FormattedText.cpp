// VAML FormattedText implementation â€” metric reads via the S400 TextLayout seam
// (real layout; no fabricated numbers). See FormattedText.h header contract.
#include "vaml/core/FormattedText.h"

#include "vaml/core/TextLayout.h" // text_layout_plan / default_text_metric / TextGlyphMetrics

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

namespace vaml {

namespace {

// Runs the real S400 layout seam for this run's inputs. Pure + headless.
[[nodiscard]] TextLayoutPlan layout_for(const std::string& text,
                                        double             emSize,
                                        float              availableWidth,
                                        double             lineHeight)
{
    const float fontSize = static_cast<float>(emSize);
    const TextGlyphMetrics metrics = [fontSize](std::uint32_t codepoint)
    {
        return default_text_metric(codepoint, fontSize);
    };
    // WPF default line height is 1.2em; an explicit LineHeight (px) converts to em.
    const float lineHeightEm =
        (lineHeight > 0.0 && emSize > 0.0) ? static_cast<float>(lineHeight / emSize) : 1.2f;
    return text_layout_plan(text, fontSize, availableWidth, metrics, lineHeightEm);
}

} // namespace

FormattedText::FormattedText(std::string text, double emSize)
    : text_(std::move(text)), emSize_(emSize)
{
}

FormattedText::FormattedText(std::string text, double emSize, std::shared_ptr<Brush> foreground)
    : text_(std::move(text)), emSize_(emSize), foreground_(std::move(foreground))
{
}

float FormattedText::layout_available_width() const
{
    return maxTextWidth_ > 0.0 ? static_cast<float>(maxTextWidth_)
                               : std::numeric_limits<float>::infinity();
}

// FormattedText.cs:1487 Width
double FormattedText::width() const
{
    return static_cast<double>(layout_for(text_, emSize_, layout_available_width(), lineHeight_).measuredWidth);
}

// FormattedText.cs:1419 Height
double FormattedText::height() const
{
    return static_cast<double>(layout_for(text_, emSize_, layout_available_width(), lineHeight_).measuredHeight);
}

// FormattedText.cs Extent (horizontal extent of the run).
double FormattedText::extent() const
{
    return width();
}

// FormattedText.cs:1442 Baseline. Ascent stand-in = the seam's line height; the
// true font ascent arrives with the GlyphTypeface (font backend) translation.
double FormattedText::baseline() const
{
    return static_cast<double>(layout_for(text_, emSize_, layout_available_width(), lineHeight_).lineHeight);
}

// FormattedText.cs:1510 MinWidth (narrowest laid-out line).
double FormattedText::min_width() const
{
    const TextLayoutPlan plan = layout_for(text_, emSize_, layout_available_width(), lineHeight_);
    float narrowest = std::numeric_limits<float>::infinity();
    for (const TextLayoutLine& line : plan.lines)
    {
        narrowest = std::min(narrowest, line.width);
    }
    return std::isfinite(narrowest) ? static_cast<double>(narrowest) : 0.0;
}

// ---- Set* surface (FormattedText.cs mutators) ----
void FormattedText::SetForegroundBrush(std::shared_ptr<Brush> foreground) { foreground_ = std::move(foreground); }
void FormattedText::SetFontFamily(std::string family) { fontFamily_ = std::move(family); }
void FormattedText::SetFontSize(double emSize) { emSize_ = emSize; }
void FormattedText::SetFontWeight(int weight) { fontWeight_ = weight; }
void FormattedText::SetFontStyle(int style) { fontStyle_ = style; }
void FormattedText::SetFontStretch(int stretch) { fontStretch_ = stretch; }
void FormattedText::SetMaxTextWidth(double maxWidth) { maxTextWidth_ = maxWidth; }
void FormattedText::SetMaxTextHeight(double maxHeight) { maxTextHeight_ = maxHeight; }
void FormattedText::SetLineHeight(double lineHeight) { lineHeight_ = lineHeight; }
void FormattedText::SetFlowDirection(FlowDirection direction) { flowDirection_ = direction; }
void FormattedText::SetTrimming(int trimming) { trimming_ = trimming; }

} // namespace vaml
