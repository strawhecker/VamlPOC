// S1583 (dep:S1578_7, Sprint 11dh) — THE EVENT-AXIS LOAD-STRICTNESS PIN (core
// half).
//
// The vbaml-at-rest premise (char-array names, resolve at load) is already the
// wire model; this step closes the EVENT seam the same way the property/attribute
// seam already behaves (fail-closed at load, WPF-faithful):
//
//   1. `RoutedEvent::find(name)` is a PURE, NON-MINTING registry lookup — nullptr
//      on a miss, and it NEVER registers (unlike `registered`, which mints).
//   2. `ensure_known_routed_events()` registers the fixed built-in catalog so a
//      cold `find`-based classifier resolves a Loaded/Click/TextChanged key.
//   3. `VamlReader::BindEvents` resolves EVERY registered routed event via
//      `find` (not the old six-name hardcode) — an event beyond the old six
//      (Expanded) now ATTACHES instead of being silently skipped.
//   4. A DECLARED event key (via register_event) with NO registered RoutedEvent
//      FAILS CLOSED — VamlReaderException(UnknownEvent), replacing the old
//      silent skip + diagnostic.
//   5. CLASSIFIER PRECEDENCE is DIRECTIVE -> PROPERTY -> EVENT: a key that is a
//      real DP wins over a declared event name (property-first).
//
// Ground truth: WPF resolves an attribute to a MEMBER of the target type; a real
// property wins, and an event key resolves against the type's declared routed
// events (RoutedEvent.cs / RoutedEvent.h — the S320 primitive). ADR-018 zero
// locks. Uses the Shouldly vocabulary.

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/Element.h"        // StackPanel / Button + register_builtin_elements
#include "vaml/core/RoutedEvent.h"    // RoutedEvent::find / ensure_known_routed_events
#include "vaml/core/UIElement.h"      // add_routed_handler / RaiseEvent
#include "vaml/core/VamlReader.h"

#include <memory>
#include <string>

using vaml::DependencyObject;
using vaml::RoutedEvent;
using vaml::RoutedEventArgs;
using vaml::StackPanel;
using vaml::UIElement;
using vaml::VamlReader;
using vaml::VamlReaderError;
using vaml::VamlReaderException;
using vaml::test::ShouldThrow;

// 1. RoutedEvent::find is pure and non-minting.
TEST_CASE("S1583: RoutedEvent::find is pure + non-minting (miss -> nullptr)")
{
    // A never-registered name is a clean miss and stays a miss (find never mints).
    SHOULD(ShouldlyIntegral(RoutedEvent::find("S1583NeverRegistered") == nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(RoutedEvent::find("S1583NeverRegistered") == nullptr).ShouldBe(1));

    // A registered built-in is found (identity: the same registry object).
    (void)vaml::ensure_known_routed_events();
    const RoutedEvent* click = RoutedEvent::find("Click");
    SHOULD(ShouldlyIntegral(click != nullptr).ShouldBe(1));
    SHOULD(ShouldlyString(std::string(click->name())).ShouldBe(std::string("Click")));

    // find never turns an unknown into a registered event.
    SHOULD(ShouldlyIntegral(RoutedEvent::find("S1583NeverRegistered") == nullptr).ShouldBe(1));
}

// 2. A registered routed event BEYOND the old six-name hardcode now attaches.
TEST_CASE("S1583: BindEvents attaches a registered event beyond the old six (Expanded)")
{
    vaml::register_builtin_elements();
    VamlReader reader;
    // "Expanded" is a real registered routed event (ExpandedEvent -> registered),
    // but it was NOT in BindEvents' old six-name hardcode (Click/KeyDown/KeyUp/
    // Loaded/Closing/TextChanged) — so it used to be silently skipped.
    reader.register_event("Expanded");
    int fired = 0;
    reader.bind_class_handler("OnExpanded", [&](RoutedEventArgs&) { ++fired; });

    // StackPanel has no "Expanded" DP, so property-first leaves it an EVENT.
    std::unique_ptr<DependencyObject> root =
        reader.Load("<StackPanel Expanded=\"OnExpanded\"/>");
    SHOULD(ShouldlyIntegral(reader.deferred_event_handlers().size()).ShouldBe(1u));
    SHOULD(ShouldlyIntegral(reader.BindEvents()).ShouldBe(1u));

    auto* panel = dynamic_cast<StackPanel*>(root.get());
    SHOULD(ShouldlyIntegral(panel != nullptr).ShouldBe(1));
    RoutedEventArgs args;
    args.source = panel;
    panel->RaiseEvent(*RoutedEvent::find("Expanded"), args);
    SHOULD(ShouldlyIntegral(fired).ShouldBe(1));
}

// 3. A DECLARED event key with no registered RoutedEvent FAILS CLOSED.
TEST_CASE("S1583: a declared-but-unregistered event throws UnknownEvent (not a silent skip)")
{
    vaml::register_builtin_elements();
    VamlReader reader;
    // Declared as an event (so build() routes it to a deferred handler) but there
    // is NO RoutedEvent registered under this name.
    reader.register_event("S1583BogusEvent");
    reader.bind_class_handler("OnBogus", [&](RoutedEventArgs&) {});
    (void)reader.Load("<StackPanel S1583BogusEvent=\"OnBogus\"/>");
    SHOULD(ShouldlyIntegral(reader.deferred_event_handlers().size()).ShouldBe(1u));

    bool threw = false;
    try
    {
        (void)reader.BindEvents();
    }
    catch (const VamlReaderException& e)
    {
        threw = true;
        SHOULD(ShouldlyIntegral(static_cast<int>(e.kind()))
                   .ShouldBe(static_cast<int>(VamlReaderError::UnknownEvent)));
    }
    SHOULD(ShouldlyIntegral(threw).ShouldBe(1));
}

// 4. CLASSIFIER PRECEDENCE: a real DP wins over a declared event name.
TEST_CASE("S1583: property-first precedence — a DP key is a property, never an event")
{
    vaml::register_builtin_elements();
    VamlReader reader;
    // Declare "Width" (a real FrameworkElement DP) as an event name; property-
    // first means it STILL resolves as the Width DP, so build() must NOT emit a
    // deferred event handler for it.
    reader.register_event("Width");
    std::unique_ptr<DependencyObject> root = reader.Load("<StackPanel Width=\"42\"/>");
    SHOULD(ShouldlyIntegral(root != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(reader.deferred_event_handlers().size()).ShouldBe(0u));
}
