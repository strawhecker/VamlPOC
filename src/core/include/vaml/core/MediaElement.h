#pragma once
// S1500 — per-class header for MediaElement (segmented from Element.h).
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


// MediaElement — REAL (S554). Media surface + the Media* routed identities.
class VAML_CORE_EXPORT MediaElement final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_MediaElement.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::MediaElement) }; }
    MediaElement();

    [[nodiscard]] SetResult set_source(std::string value);
    [[nodiscard]] std::string source() const;
    [[nodiscard]] SetResult set_volume(double value);
    [[nodiscard]] double volume() const;
    [[nodiscard]] SetResult set_muted(bool value);
    [[nodiscard]] bool muted() const;

    // --- Media* notification ------------------------------------------------
    [[nodiscard]] vaml::Signal<void()>& media_opened() { return onMediaOpened_; }
    [[nodiscard]] vaml::Signal<void()>& media_ended() { return onMediaEnded_; }
    [[nodiscard]] vaml::Signal<void()>& media_failed() { return onMediaFailed_; }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onMediaOpened_;
    vaml::Signal<void()> onMediaEnded_;
    vaml::Signal<void()> onMediaFailed_;
};

} // namespace vaml
