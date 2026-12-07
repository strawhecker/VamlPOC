// S320 + S321 — RoutedEvent identity/strategy registry + the boiling routed-
// event engine. See RoutedEvent.h for the contract. This TU owns the S320
// `registered()` registry + the S321 UIElement routed-handler surface +
// `RaiseEvent` (bubbling/tunneling/handled over the real parent chain).

#include "vaml/core/RoutedEvent.h"

#include "vaml/core/UIElement.h"
#include "vaml/core/Intern.h"

#include <deque>
#include <utility>

namespace vaml {

// ---------------------------------------------------------------------------
// S320 — the RoutedEvent registry (content-keyed by the interned name)
// ---------------------------------------------------------------------------
namespace {

// The S320 registry: interned name -> stored RoutedEvent. Content-keyed, so a
// caller's name compares BY CONTENT (never pointer-identity — the S140/S143
// discipline). ADR-018: single-threaded (routed events are registered on the
// UI/affinity thread during startup/load), ZERO new locks.
struct RoutedEventRegistry
{
    const RoutedEvent& get(std::string_view name, RouteEventDirection dir)
    {
        const std::string_view key = vaml::intern(name);
        const auto it = byName_.find(key);
        if (it != byName_.end())
        {
            if (it->second.first != dir)
            {
                throw std::logic_error(
                    "RoutedEvent '" + std::string(name) +
                    "' is already registered with a different routing strategy");
            }
            return *it->second.second;
        }

        // Register a fresh event. The stored RoutedEvent lives in a STABLE,
        // process-lifetime pool (a Meyers-static deque — INSERTION NEVER
        // INVALIDATES references, unlike a vector's reallocation) so the
        // returned const reference + the map's stored pointers are never
        // invalidated by a later registration. We store (direction, ptr).
        static std::deque<RoutedEvent> events;
        events.emplace_back(key.data(), dir);
        RoutedEvent* ev = &events.back();
        byName_.emplace(key, std::make_pair(dir, ev));
        return *ev;
    }

    // S1583 — PURE, NON-MINTING lookup. Content-keyed (string_view hash/equality
    // compares BY CONTENT) so a caller's name resolves without interning or
    // registering anything; nullptr on a miss. Never allocates a new event.
    const RoutedEvent* find(std::string_view name) const noexcept
    {
        const auto it = byName_.find(name);
        return it == byName_.end() ? nullptr : it->second.second;
    }

private:
    std::unordered_map<std::string_view, std::pair<RouteEventDirection, RoutedEvent*>> byName_;
};

// A single Meyers-static registry instance (no static-init-order hazard — the
// intern pool + this registry are both function-local).
RoutedEventRegistry& routed_event_registry()
{
    static RoutedEventRegistry reg;
    return reg;
}

} // namespace

VAML_CORE_EXPORT
const RoutedEvent& RoutedEvent::registered(std::string_view name, RouteEventDirection dir)
{
    return routed_event_registry().get(name, dir);
}

VAML_CORE_EXPORT
const RoutedEvent* RoutedEvent::find(std::string_view name) noexcept
{
    return routed_event_registry().find(name);
}

// The registered BUBBLING `Click` event (S320). S324 raises it on a click;
// S322 wires markup `Click="..."` to it.
VAML_CORE_EXPORT
const RoutedEvent& ClickEvent() noexcept
{
    return RoutedEvent::registered("Click", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& KeyDownEvent() noexcept
{
    return RoutedEvent::registered("KeyDown", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& KeyUpEvent() noexcept
{
    return RoutedEvent::registered("KeyUp", RouteEventDirection::Bubble);
}

// S463 — the authored-set events (Window Loaded/Closing + TextBox TextChanged).
VAML_CORE_EXPORT
const RoutedEvent& LoadedEvent() noexcept
{
    return RoutedEvent::registered("Loaded", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& ClosingEvent() noexcept
{
    return RoutedEvent::registered("Closing", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& TextChangedEvent() noexcept
{
    return RoutedEvent::registered("TextChanged", RouteEventDirection::Bubble);
}

// S1505 — TextBoxBase.SelectionChanged (WPF TextBoxBase.cs:930). Bubble.
VAML_CORE_EXPORT
const RoutedEvent& SelectionChangedEvent() noexcept
{
    return RoutedEvent::registered("SelectionChanged", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& DpiChangedEvent() noexcept
{
    return RoutedEvent::registered("DpiChanged", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& ImageFailedEvent() noexcept
{
    return RoutedEvent::registered("ImageFailed", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& ExpandedEvent() noexcept
{
    return RoutedEvent::registered("Expanded", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& CollapsedEvent() noexcept
{
    return RoutedEvent::registered("Collapsed", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& SelectedEvent() noexcept
{
    return RoutedEvent::registered("Selected", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& UnselectedEvent() noexcept
{
    return RoutedEvent::registered("Unselected", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& SelectedItemChangedEvent() noexcept
{
    return RoutedEvent::registered("SelectedItemChanged", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& SelectedDatesChangedEvent() noexcept
{
    return RoutedEvent::registered("SelectedDatesChanged", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& SelectedDateChangedEvent() noexcept
{
    return RoutedEvent::registered("SelectedDateChanged", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& MediaOpenedEvent() noexcept
{
    return RoutedEvent::registered("MediaOpened", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& MediaEndedEvent() noexcept
{
    return RoutedEvent::registered("MediaEnded", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& MediaFailedEvent() noexcept
{
    return RoutedEvent::registered("MediaFailed", RouteEventDirection::Bubble);
}

// S1591 / S5 — the remaining MediaElement routed identities (MediaElement.cs:593/612/631).
VAML_CORE_EXPORT
const RoutedEvent& BufferingStartedEvent() noexcept
{
    return RoutedEvent::registered("BufferingStarted", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& BufferingEndedEvent() noexcept
{
    return RoutedEvent::registered("BufferingEnded", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
const RoutedEvent& ScriptCommandEvent() noexcept
{
    return RoutedEvent::registered("ScriptCommand", RouteEventDirection::Bubble);
}

// S1583 — register the fixed, known built-in routed-event catalog once
// (idempotent — `registered` dedupes). The named accessors above are otherwise
// lazy; a cold `find`-based classifier (S322 BindEvents) ensures the catalog so
// an authored built-in event key resolves without the resolver minting.
void ensure_known_routed_events() noexcept
{
    (void)ClickEvent();
    (void)KeyDownEvent();
    (void)KeyUpEvent();
    (void)LoadedEvent();
    (void)ClosingEvent();
    (void)TextChangedEvent();
    (void)SelectionChangedEvent();
    (void)DpiChangedEvent();
    (void)ImageFailedEvent();
    (void)ExpandedEvent();
    (void)CollapsedEvent();
    (void)SelectedEvent();
    (void)UnselectedEvent();
    (void)SelectedItemChangedEvent();
    (void)SelectedDatesChangedEvent();
    (void)SelectedDateChangedEvent();
    (void)MediaOpenedEvent();
    (void)MediaEndedEvent();
    (void)MediaFailedEvent();
    (void)BufferingStartedEvent();
    (void)BufferingEndedEvent();
    (void)ScriptCommandEvent();
}

} // namespace vaml
