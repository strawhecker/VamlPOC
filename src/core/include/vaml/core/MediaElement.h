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
#include "vaml/core/MediaPlayer.h"    // MediaState (MediaElement.cs MediaState DPs) + the player OnRender hands to DrawVideo
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {

// Forward: the playback object OnRender hands to DrawingContext::DrawVideo
// (MediaPlayer.cs is the WPF type; owned lazily when a Source is authored).
class MediaPlayer;

// MediaElement — REAL (S554). Media surface + the Media* routed identities.
class VAML_CORE_EXPORT MediaElement final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_MediaElement.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::MediaElement) }; }
    MediaElement();
    ~MediaElement() override;

    [[nodiscard]] SetResult set_source(std::string value);
    [[nodiscard]] std::string source() const;
    [[nodiscard]] SetResult set_volume(double value);
    [[nodiscard]] double volume() const;
    // WPF `MediaElement.IsMuted` (MediaElement.cs:154 — `IsMutedProperty`).
    // EXACT-NAME: the prior VAML spelling `Muted` was a different (name, owner)
    // DP identity and is DESTROYED (Rule 4).
    [[nodiscard]] SetResult set_is_muted(bool value);
    [[nodiscard]] bool is_muted() const;

    // WPF MediaElement transport/behavior DPs (MediaElement.cs:141/167/180/193) —
    // 1:1 (name, owner) identity; wired to the lazily-created MediaPlayer below.
    [[nodiscard]] SetResult set_balance(double value);
    [[nodiscard]] double balance() const;
    [[nodiscard]] SetResult set_scrubbing_enabled(bool value);
    [[nodiscard]] bool scrubbing_enabled() const;
    [[nodiscard]] SetResult set_loaded_behavior(MediaState value);
    [[nodiscard]] MediaState loaded_behavior() const;
    [[nodiscard]] SetResult set_unloaded_behavior(MediaState value);
    [[nodiscard]] MediaState unloaded_behavior() const;

    // --- Media* notification ------------------------------------------------
    [[nodiscard]] vaml::Signal<void()>& media_opened() { return onMediaOpened_; }
    [[nodiscard]] vaml::Signal<void()>& media_ended() { return onMediaEnded_; }
    [[nodiscard]] vaml::Signal<void()>& media_failed() { return onMediaFailed_; }

    // --- S1591 / S5 — MediaElement class handlers (the WPF event-sink surface) --
    // WPF MediaElement.cs:877/891/901/911/921/931 — the internal `On*` handlers
    // the player backend raises; each `RaiseEvent(new RoutedEventArgs(<Event>, this))`
    // (or an `ExceptionRoutedEventArgs`/`MediaScriptCommandRoutedEventArgs`
    // payload). These are the faithful routed-event producers for the six
    // Media* routed identities; the media-decode mechanism itself is stripped
    // (the observable `RaiseEvent` contract is preserved). Public here so a host
    // media backend can drive them (the WPF `_helper` wiring).
    void OnMediaOpened();
    void OnMediaEnded();
    void OnMediaFailed(const std::string& errorMessage);
    void OnBufferingStarted();
    void OnBufferingEnded();
    void OnScriptCommand(const std::string& parameterType, const std::string& parameterValue);

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

    // --- S1591 / D7 (item C) — MediaElement.OnRender (WPF MediaElement.cs:726) -
    // `protected override void OnRender(DrawingContext drawingContext)`:
    //     if (_helper.Player == null) return;
    //     drawingContext.DrawVideo(_helper.Player, new Rect(new Point(), RenderSize));
    // The player is created lazily from the authored Source; a null player draws
    // nothing (the WPF null guard). The video frame raster is the injected render
    // backend (the MediaFoundation decode mechanism is stripped — the observable
    // contract DrawVideo is preserved).
    void OnRender(DrawingContext& drawingContext) override;

private:
    // The playback object this element renders (WPF `_helper.Player`). Created
    // lazily from the authored Source; null until then. Out-of-line dtor.
    [[nodiscard]] MediaPlayer* player();

    vaml::Signal<void()> onMediaOpened_;
    vaml::Signal<void()> onMediaEnded_;
    vaml::Signal<void()> onMediaFailed_;
    std::unique_ptr<MediaPlayer> player_;   // WPF _helper.Player (lazy, from Source)
};

} // namespace vaml
