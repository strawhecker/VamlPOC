#pragma once
// VAML RoutedEvent — the routed-event identity + strategy (S320, dep:S292),
// plus the ROUTED-EVENT ENGINE (S321, dep:S320): bubbling + tunneling +
// `handled` over the REAL parent chain.
//
// ============================================================================
// S320 — the ROUTED-EVENT PRIMITIVE (this header)
// ============================================================================
// `vaml::RoutedEvent` is the ADR-005 "XAML-faithful routed events
// (bubble/tunnel/handled)" identity object: a NAME + a ROUTE STRATEGY. It is
// the WPF `RegisterRoutedEvent` analogue — a real, permanent registry (the
// S320 title: "RoutedEvent primitive: Signal<T> + token + route-policy hook;
// reentrancy-safe add/remove"). The ADR-005 Signal<T> primitive (Signal.h,
// S320) is the handler-list mechanism; the strategy (Bubble vs Tunnel) is the
// route-policy hook this header declares (S321 realizes it over the parent
// chain).
//
// `RoutedEvent::registered(name, direction)` looks up (or registers) the
// event type carrying that name + strategy — the identity is content-keyed by
// the interned name (S140 discipline), and a repeated registration of the SAME
// name + strategy is idempotent (returns the existing); a repeated registration
// with a CONFLICTING strategy throws (a name may not be both Bubbling and
// Tunneling — that would be ambiguous).
//
// `RoutedEventArgs` is the LIVE args object a raise flows through: it carries
// `source` (the element that raised / is being routed around) + the living
// `handled` flag the route honors. S321 consumes it (a handler setting
// `handled = true` stops the route).
//
// READ-ONLY EVENT IDENTITY SURFACE — the events the markup author writes
// (S322) resolve through the registry: `vaml::ClickEvent` (Bubbling) and
// `vaml::KeyDownEvent`/`vaml::KeyUpEvent` (Bubbling, S325) are registered
// statics. See RoutedEvent.cpp.

// ============================================================================
// S321 — the ROUTED-EVENT ENGINE (bubbling + tunneling + handled)
// ============================================================================
// THIS step (S321) realizes the S320 route-policy hook over the REAL parent
// chain (`DependencyObject::parent()` — the S039/S041 parent link, and the
// S121 visual tree). `UIElement` gains the per-event routed-handler surface
// (`add_routed_handler` / `remove_routed_handler`, backed by the Signal<T>
// primitive per event) + `UIElement::RaiseEvent` — the breathing engine:
//
//   BUBBLING:   the route walks from `source` UP the parent() chain to the
//               root; each element's handlers for that event fire in
//               registration order; a handler setting `args.handled = true`
//               STOPS the bubble (later ancestors AND later handlers of the
//               same element do not fire — WPF-faithful).
//   TUNNELING:  the route walks from the ROOT DOWN to `source` (the preview
//               pass); `handled` set during the tunnel STOPS the tunnel (the
//               source / bubble never sees it).
//
// `args.source` = the element the route is currently visiting (the element
// whose handlers are firing); `args.originalSource` = the element the raise
// started from (never changes). Registration order per element is preserved
// (Signal<T> ordering).
//
// LIFETIME + DESTRUCTION: a routed handler holds a raw `UIElement*` (or a
// std::function capturing whatever the caller wires). The UIElement that OWNS
// the handlers is the one being routed; its `destroyed_` notification (S245)
// is NOT auto-unsubscribed here — the caller (S322 markup wiring, S329_1)
// manages handler lifetime, which matches the app's element lifetime
// (the markup-wired handlers are per-Load reader-owned; the reader outlives
// the tree). This is the honest scope for a routed engine where the tree is
// owned by the reader/panel that routes.

#include "vaml/core/Signal.h"

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace vaml {

// The route a routed event travels. Bubbling = source UP to the root (the
// `Click`/`KeyDown` default); Tunneling = the PREVIEW pass, ROOT DOWN to the
// source. S321 honors this per event.
enum class RouteEventDirection : std::uint8_t
{
    Bubble  = 0, // source -> ancestors -> root
    Tunnel  = 1, // root -> ... -> source (the preview pass)
};

// The LIVE args a raise flows through. `source` is the element currently being
// routed around (its handlers fire); `originalSource` NEVER changes + is the
// element the raise started from. `handled` is the living WPF-faithful flag:
// when a handler sets it true, the route stops (S321). Set by the raiser /
// dispatcher; a handler MUTATES `handled` to stop the climb.
struct RoutedEventArgs
{
    // Polymorphic (virtual dtor) so a ROUTED-handler can dynamic_cast back to a
    // derived args (e.g. KeyRoutedEventArgs, S325) to read event-specific
    // fields while the S321 engine passes it as RoutedEventArgs&.
    virtual ~RoutedEventArgs() = default;

    // The element the route is currently visiting (its handlers are firing).
    void* source = nullptr;
    // The element the raise started from — never changes.
    void* originalSource = nullptr;
    // The living stop-flag. A handler sets this true to stop the route (S321).
    bool handled = false;
};

// The routed-event handled callback (S321). A handler receives the LIVE args
// and MAY set `args.handled = true` to stop the route (WPF-faithful). This is
// the S322 markup `Click="OnClick"` handler type. `UIElement::RoutedHandler` is
// this same type (the UIElement surface name); the S322 reader reference uses
// this alias.
using RoutedEventHandler = std::function<void(RoutedEventArgs&)>;

// The ROUTED-EVENT IDENTITY + STRATEGY (S320). WPF `RegisterRoutedEvent`
// analogue via a real content-keyed registry (see the header comment).
class VAML_CORE_EXPORT RoutedEvent
{
public:
    RoutedEvent() = default;

    // The S320 registry entry point — the WPF RegisterRoutedEvent analogue.
    // Returns the (single) RoutedEvent registered under `name` with `dir`:
    //   - a fresh name: registers + returns a new event,
    //   - an existing name + the SAME direction: idempotent, returns it,
    //   - an existing name + a CONFLICTING direction: throws (ambiguous).
    [[nodiscard]] static const RoutedEvent& registered(std::string_view name,
                                                       RouteEventDirection dir);

    // S1583 (dep:S1578_7) — PURE, NON-MINTING registry lookup. Returns the
    // RoutedEvent already registered under `name`, or nullptr when no such
    // event exists. It NEVER registers a fresh event (unlike `registered`,
    // which mints on miss). This is the cold event-identity resolver the vaml
    // readers use to classify an authored event-attribute key against the REAL
    // routed-event registry exactly as WPF resolves an attribute to a declared
    // event — a miss is "not an event here", NOT a silent phantom mint.
    [[nodiscard]] static const RoutedEvent* find(std::string_view name) noexcept;

    // The event's identity name (interned; content-equal view).
    [[nodiscard]] std::string_view name() const noexcept
    {
        return name_ != nullptr ? std::string_view(name_) : std::string_view();
    }

    // The event's route strategy.
    [[nodiscard]] RouteEventDirection direction() const noexcept { return dir_; }

    // A bare identity constructor (name + strategy). Consumers SHOULD use the
    // `registered()` registry / statics (`ClickEvent`, `KeyDownEvent`,
    // `KeyUpEvent`) so the identity is shared; a directly-constructed event is
    // only usable for its own raise (name/direction), never for registry
    // identity. Declared public so the internal registry can construct the
    // stored instances.
    constexpr RoutedEvent(const char* name, RouteEventDirection dir)
        : name_(name), dir_(dir)
    {
    }

private:
    const char*          name_ = nullptr;
    RouteEventDirection  dir_  = RouteEventDirection::Bubble;
};

// The registered BUBBLING `Click` routed event (S320; S322 wires markup
// `Click="..."` to handlers on this event; S324 raises it on a click).
[[nodiscard]] const RoutedEvent& ClickEvent() noexcept;

// The registered BUBBLING keyboard routed events (S325). `KeyDown`/`KeyUp` are
// raised on the focused element and bubble (a handled key stops the climb).
[[nodiscard]] const RoutedEvent& KeyDownEvent() noexcept;
[[nodiscard]] const RoutedEvent& KeyUpEvent() noexcept;

// S463 (dep:S462) — the AUTHORED-SET event identities, wired via markup
// event attributes (S322 BindEvents table). All Bubbling:
//   Loaded / Closing   — Window lifecycle events (raised by the Window control,
//                         wired in the authored set).
//   TextChanged        — raised by a TextBox on a real edit (the S402 commit).
[[nodiscard]] const RoutedEvent& LoadedEvent() noexcept;
[[nodiscard]] const RoutedEvent& ClosingEvent() noexcept;
[[nodiscard]] const RoutedEvent& TextChangedEvent() noexcept;
// S1505 — TextBoxBase.SelectionChanged (WPF TextBoxBase.cs:930:
// RegisterRoutedEvent("SelectionChanged", RoutingStrategy.Bubble,
// typeof(RoutedEventHandler), typeof(TextBoxBase))). Raised by the text range
// on a real selection change; Bubbling, generic RoutedEventHandler.
[[nodiscard]] const RoutedEvent& SelectionChangedEvent() noexcept;
// S551 — Image surface: the bubble routed identity for DpiChanged/ImageFailed
// (the WPF Image.DpiChanged/ImageFailed events).
[[nodiscard]] const RoutedEvent& DpiChangedEvent() noexcept;
[[nodiscard]] const RoutedEvent& ImageFailedEvent() noexcept;
// S552 — TreeView/TreeViewItem routed identities: Expanded/Collapsed/Selected/
// Unselected + the tree's SelectedItemChanged.
[[nodiscard]] const RoutedEvent& ExpandedEvent() noexcept;
[[nodiscard]] const RoutedEvent& CollapsedEvent() noexcept;
[[nodiscard]] const RoutedEvent& SelectedEvent() noexcept;
[[nodiscard]] const RoutedEvent& UnselectedEvent() noexcept;
[[nodiscard]] const RoutedEvent& SelectedItemChangedEvent() noexcept;
// S553 — Date & Calendar routed identities: SelectedDatesChanged (Calendar
// range) + SelectedDateChanged (DatePicker).
[[nodiscard]] const RoutedEvent& SelectedDatesChangedEvent() noexcept;
[[nodiscard]] const RoutedEvent& SelectedDateChangedEvent() noexcept;
// S554 — MediaElement routed identities: MediaOpened/MediaEnded/MediaFailed.
[[nodiscard]] const RoutedEvent& MediaOpenedEvent() noexcept;
[[nodiscard]] const RoutedEvent& MediaEndedEvent() noexcept;
[[nodiscard]] const RoutedEvent& MediaFailedEvent() noexcept;
// S1591 / S5 — the REMAINING three MediaElement routed identities (WPF
// MediaElement.cs: BufferingStarted (:593), BufferingEnded (:612),
// ScriptCommand (:631)). All Bubbling, owner MediaElement:
//   RegisterRoutedEvent("BufferingStarted", RoutingStrategy.Bubble,
//       typeof(RoutedEventHandler), typeof(MediaElement))     (MediaElement.cs:568-572)
//   RegisterRoutedEvent("BufferingEnded", RoutingStrategy.Bubble,
//       typeof(RoutedEventHandler), typeof(MediaElement))     (MediaElement.cs:587-591)
//   RegisterRoutedEvent("ScriptCommand", RoutingStrategy.Bubble,
//       typeof(EventHandler<MediaScriptCommandRoutedEventArgs>), typeof(MediaElement))
//                                                             (MediaElement.cs:606-610)
[[nodiscard]] const RoutedEvent& BufferingStartedEvent() noexcept;
[[nodiscard]] const RoutedEvent& BufferingEndedEvent() noexcept;
[[nodiscard]] const RoutedEvent& ScriptCommandEvent() noexcept;

// S1591 / S5 — the MediaElement routed-args payloads (WPF
// Controls\ExceptionRoutedEventArgs.cs + Controls\MediaScriptCommandRoutedEventArgs.cs).
// `ExceptionRoutedEventArgs` (WPF `sealed : RoutedEventArgs`) carries the media
// failure exception (`ErrorException`, ExceptionRoutedEventArgs.cs:31-37).
// `MediaScriptCommandRoutedEventArgs` (WPF `sealed : RoutedEventArgs`) carries the
// embedded script command's `ParameterType` + `ParameterValue`
// (MediaScriptCommandRoutedEventArgs.cs:35-60). The exception is carried by
// message so the C++ tree has no exception-object plumbing dependency.
struct VAML_CORE_EXPORT ExceptionRoutedEventArgs : public RoutedEventArgs
{
    explicit ExceptionRoutedEventArgs(std::string errorException)
        : errorException_(std::move(errorException))
    {
    }
    // WPF `Exception ErrorException` (ExceptionRoutedEventArgs.cs:31).
    [[nodiscard]] const std::string& ErrorException() const noexcept { return errorException_; }

private:
    std::string errorException_;
};

struct VAML_CORE_EXPORT MediaScriptCommandRoutedEventArgs : public RoutedEventArgs
{
    MediaScriptCommandRoutedEventArgs(std::string parameterType, std::string parameterValue)
        : parameterType_(std::move(parameterType)),
          parameterValue_(std::move(parameterValue))
    {
    }
    // WPF `string ParameterType` / `string ParameterValue`
    // (MediaScriptCommandRoutedEventArgs.cs:35 / :49).
    [[nodiscard]] const std::string& ParameterType() const noexcept { return parameterType_; }
    [[nodiscard]] const std::string& ParameterValue() const noexcept { return parameterValue_; }

private:
    std::string parameterType_;
    std::string parameterValue_;
};

// S1583 (dep:S1578_7) — register the FIXED, known built-in routed-event set
// (every accessor above) into the registry ONCE (idempotent). The named events
// are otherwise registered lazily on their first accessor call; a cold CONSUMER
// that resolves an authored event key through `RoutedEvent::find` (the S322
// BindEvents classifier) must first ensure the canonical catalog exists so a
// `Loaded`/`Click`/`TextChanged` authored key resolves WITHOUT the resolver
// itself minting. This registers the DECLARED product catalog only — never an
// arbitrary authored name (an unknown authored event stays a `find` miss).
void ensure_known_routed_events() noexcept;

} // namespace vaml
