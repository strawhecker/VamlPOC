#include "vaml/core/Element.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/Element.h"
#include "vaml/core/ControlTemplate.h"   // S364/S365 — the Button's default template + visual states
#include "vaml/core/ContentPresenter.h"  // S500 — the per-item ContentPresenter host
#include "vaml/core/DataTemplate.h"      // S500 — the authored per-item DataTemplate
#include "vaml/core/Scaffolding.h"       // S550 — derived-base + scaffolding types (item/header/presenter/panel)
#include "vaml/core/EventTriggerBehavior.h" // S502 — the interactivity EventTrigger (authorable element)
#include "vaml/core/InvokeCommandAction.h"  // S502 — the InvokeCommandAction (authorable element)
#include "vaml/core/BindingExpression.h" // S500 — per-item live binding intents
#include "vaml/core/Brush.h"             // S453 — SolidColorBrush (authored resource type)
#include "vaml/core/VectorDrawing.h"     // 11k-4 — the vector/drawing/geometry resource types
#include "vaml/core/Viewport3D.h"        // 11n-5 — the 3D scene root + camera family
#include "vaml/core/Geometry3D.h"        // 11n-5 — Geometry3D / MeshGeometry3D
#include "vaml/core/Model3D.h"           // 11n-5 — Model3D / GeometryModel3D / Model3DGroup
#include "vaml/core/Visual3D.h"          // 11n-5 — Visual3D / ModelVisual3D
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/FocusManager.h"      // S325/S402 — KeyCode (the TextBox edits on)
#include "vaml/core/Geometry.h"
#include "vaml/core/GridLength.h"
#include "vaml/core/LayoutSlot.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/ResourceDictionary.h" // 11j-2 — ResourceDictionaryHolder owns a ResourceDictionary
#include "vaml/core/RoutedEvent.h"       // S320/S321 — ClickEvent (the Button's routed event)
#include "vaml/core/Style.h"             // S453/S454 — Style (authored resource type)
#include "vaml/core/MediaPlayer.h"       // S1591 — the player OnRender hands to DrawVideo
#include "vaml/core/DrawingContext.h"    // S1591 — MediaElement::OnRender record surface
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
MediaElement::MediaElement() { ensure_mediaelement_properties_registered(); }

VAML_CORE_EXPORT
MediaElement::~MediaElement() = default;

VAML_CORE_EXPORT
MediaPlayer* MediaElement::player()
{
    // WPF `_helper.Player` is created when a Source is set (AVElementHelper). A
    // source-less element has no player -> nothing to draw (MediaElement.cs:729).
    if (source().empty())
    {
        return nullptr;
    }
    if (!player_)
    {
        player_ = std::make_unique<MediaPlayer>();
        player_->SetSource(source());
        // Wire the authored media DPs onto the freshly-created player (WPF
        // AVElementHelper applies Balance/ScrubbingEnabled to the MediaPlayer).
        player_->set_balance(balance());
        player_->set_scrubbing_enabled(scrubbing_enabled());
    }
    return player_.get();
}

VAML_CORE_EXPORT
void MediaElement::OnRender(DrawingContext& drawingContext)
{
    // WPF MediaElement.OnRender (MediaElement.cs:726):
    //     if (_helper.Player == null) return;
    //     drawingContext.DrawVideo(_helper.Player, new Rect(new Point(), RenderSize));
    MediaPlayer* p = player();
    if (p == nullptr)
    {
        return;
    }
    drawingContext.DrawVideo(p, ink_rect());
}

VAML_CORE_EXPORT
SetResult MediaElement::set_source(std::string v) { return Set(::vaml::ids::MediaElement::Source, Value::String(std::move(v))); }

VAML_CORE_EXPORT
std::string MediaElement::source() const { return Get(::vaml::ids::MediaElement::Source).get<std::string>(); }

VAML_CORE_EXPORT
SetResult MediaElement::set_volume(double v) { return Set(::vaml::ids::MediaElement::Volume, Value::Double(v)); }

VAML_CORE_EXPORT
double MediaElement::volume() const { return Get(::vaml::ids::MediaElement::Volume).get<double>(); }

VAML_CORE_EXPORT
SetResult MediaElement::set_is_muted(bool v) { return Set(::vaml::ids::MediaElement::IsMuted, Value::Int32(v ? 1 : 0)); }

VAML_CORE_EXPORT
bool MediaElement::is_muted() const { return Get(::vaml::ids::MediaElement::IsMuted).get<int>() != 0; }

VAML_CORE_EXPORT
SetResult MediaElement::set_balance(double v)
{
    SetResult r = Set(::vaml::ids::MediaElement::Balance, Value::Double(v));
    if (player_ && r == SetResult::APPLIED) { player_->set_balance(v); }
    return r;
}

VAML_CORE_EXPORT
double MediaElement::balance() const { return Get(::vaml::ids::MediaElement::Balance).get<double>(); }

VAML_CORE_EXPORT
SetResult MediaElement::set_scrubbing_enabled(bool v)
{
    SetResult r = Set(::vaml::ids::MediaElement::ScrubbingEnabled, Value::Int32(v ? 1 : 0));
    if (player_ && r == SetResult::APPLIED) { player_->set_scrubbing_enabled(v); }
    return r;
}

VAML_CORE_EXPORT
bool MediaElement::scrubbing_enabled() const { return Get(::vaml::ids::MediaElement::ScrubbingEnabled).get<int>() != 0; }

VAML_CORE_EXPORT
SetResult MediaElement::set_loaded_behavior(MediaState v)
{
    return Set(::vaml::ids::MediaElement::LoadedBehavior, Value::Int32(static_cast<int>(v)));
}

VAML_CORE_EXPORT
MediaState MediaElement::loaded_behavior() const
{
    return static_cast<MediaState>(Get(::vaml::ids::MediaElement::LoadedBehavior).get<int>());
}

VAML_CORE_EXPORT
SetResult MediaElement::set_unloaded_behavior(MediaState v)
{
    return Set(::vaml::ids::MediaElement::UnloadedBehavior, Value::Int32(static_cast<int>(v)));
}

VAML_CORE_EXPORT
MediaState MediaElement::unloaded_behavior() const
{
    return static_cast<MediaState>(Get(::vaml::ids::MediaElement::UnloadedBehavior).get<int>());
}

VAML_CORE_EXPORT
Size MediaElement::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 320.0f;
    const float h = available.height > 0.0f ? std::min(available.height, 180.0f) : 180.0f;
    return Size{ w, h };
}

// S1591 / S5 — the MediaElement class handlers (WPF MediaElement.cs:877/891/901/
// 911/921/931). Each raises the corresponding Media* routed event with `this` as
// the route source; `handled` is the live stop-flag the S321 engine honors.
VAML_CORE_EXPORT
void MediaElement::OnMediaOpened()
{
    RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(MediaOpenedEvent(), args);
}

VAML_CORE_EXPORT
void MediaElement::OnMediaEnded()
{
    RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(MediaEndedEvent(), args);
}

VAML_CORE_EXPORT
void MediaElement::OnMediaFailed(const std::string& errorMessage)
{
    // WPF OnMediaFailed (MediaElement.cs:877): RaiseEvent(new
    // ExceptionRoutedEventArgs(MediaFailedEvent, this, args.ErrorException)).
    ExceptionRoutedEventArgs args(errorMessage);
    args.source = this;
    args.originalSource = this;
    RaiseEvent(MediaFailedEvent(), args);
}

VAML_CORE_EXPORT
void MediaElement::OnBufferingStarted()
{
    RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(BufferingStartedEvent(), args);
}

VAML_CORE_EXPORT
void MediaElement::OnBufferingEnded()
{
    RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(BufferingEndedEvent(), args);
}

VAML_CORE_EXPORT
void MediaElement::OnScriptCommand(const std::string& parameterType, const std::string& parameterValue)
{
    // WPF OnScriptCommand (MediaElement.cs:931): RaiseEvent(new
    // MediaScriptCommandRoutedEventArgs(ScriptCommandEvent, this,
    // args.ParameterType, args.ParameterValue)).
    MediaScriptCommandRoutedEventArgs args(parameterType, parameterValue);
    args.source = this;
    args.originalSource = this;
    RaiseEvent(ScriptCommandEvent(), args);
}

} // namespace vaml
