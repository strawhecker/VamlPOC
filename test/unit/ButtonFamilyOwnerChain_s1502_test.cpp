// S1502 — HONEST OWNER-CHAIN DP IDENTITY for the button family (Rule 4 / Rule 3).
//
// The doctrine (the honest translation): a DP that WPF DECLARES on a base type
// is registered ONCE under the TRUE base owner STRING and the concrete controls
// resolve it through the owner-chain — never a lazy concrete-owner duplicate,
// never a wrong-typed phantom guard. This suite pins that contract for the S1502
// surface:
//
//   Button / RepeatButton : Command / CommandParameter / CommandTarget / ClickMode
//                           are DECLARED ON ButtonBase   (ButtonBase.cs)
//   CheckBox / RadioButton : IsChecked / IsThreeState
//                           are DECLARED ON ToggleButton (ToggleButton.cs)
//   *                      : Content / HasContent / ContentTemplate / ...
//                           are DECLARED ON ContentControl (ContentControl.cs)
//
// Asserted:
//   (A) the shared DPs are registered under the TRUE base owners with CORRECT
//       value types (Command/CommandTarget = UntypedPtr, CommandParameter = String,
//       IsChecked/IsThreeState = Int32, Content = UntypedPtr);
//   (B) the pre-Rule-4 concrete-owner DUPLICATES are DEMOLISHED (no
//       ("Command","Button"), ("IsChecked","CheckBox"), ("IsChecked","RadioButton"),
//       ("Command","RepeatButton") pair survives);
//   (C) resolver-for-element (BARE) hits the base pair for every concrete control;
//   (D) resolver-for-element (DOTTED) resolves `RadioButton.IsChecked` via the
//       owner-type base walk (WPF FromName(name, ownerType)) to the ToggleButton
//       pair — the honest single authority;
//   (E) accessor round-trips go THROUGH the base pair (isolated + authored Load);
//   (F) authored `<CheckBox IsChecked=../>` + `<RadioButton RadioButton.IsChecked=../>`
//       + `<RepeatButton Command=../>` load and read back through the base DP.
//
// Headless (Rail 1). Uses doctest directly (no Shouldly needed).

#include "doctest/doctest.h"

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/Element.h"          // Button / RepeatButton / CheckBox / RadioButton + register_builtin_elements
#include "vaml/core/PropertyId.h"
#include "vaml/core/RelayCommand.h"
#include "vaml/core/Value.h"
#include "vaml/core/VamlReader.h"

#include <memory>
#include <string>

using namespace vaml;

TEST_CASE("S1502: shared button-family DPs live under their TRUE base owners (correct types)")
{
    vaml::register_builtin_elements();

    // (A) ButtonBase-owned ICommandSource surface — CORRECT value types.
    const DependencyProperty* command = DependencyProperty::TryGet("Command", "ButtonBase");
    REQUIRE(command != nullptr);
    CHECK(command->metadata().boundType() == ValueType::UntypedPtr);

    const DependencyProperty* cmdParam = DependencyProperty::TryGet("CommandParameter", "ButtonBase");
    REQUIRE(cmdParam != nullptr);
    CHECK(cmdParam->metadata().boundType() == ValueType::String);

    const DependencyProperty* cmdTarget = DependencyProperty::TryGet("CommandTarget", "ButtonBase");
    REQUIRE(cmdTarget != nullptr);
    CHECK(cmdTarget->metadata().boundType() == ValueType::UntypedPtr);

    CHECK(DependencyProperty::TryGet("ClickMode", "ButtonBase") != nullptr);
    const DependencyProperty* isPressed = DependencyProperty::TryGet("IsPressed", "ButtonBase");
    REQUIRE(isPressed != nullptr);
    CHECK(isPressed->metadata().boundType() == ValueType::Int32);

    // ToggleButton-owned tri-state surface.
    const DependencyProperty* isChecked = DependencyProperty::TryGet("IsChecked", "ToggleButton");
    REQUIRE(isChecked != nullptr);
    CHECK(isChecked->metadata().boundType() == ValueType::Int32);
    CHECK(DependencyProperty::TryGet("IsThreeState", "ToggleButton") != nullptr);

    // ContentControl-owned content surface (honest object type).
    const DependencyProperty* content = DependencyProperty::TryGet("Content", "ContentControl");
    REQUIRE(content != nullptr);
    CHECK(content->metadata().boundType() == ValueType::UntypedPtr);
    CHECK(DependencyProperty::TryGet("HasContent", "ContentControl") != nullptr);
    CHECK(DependencyProperty::TryGet("ContentTemplate", "ContentControl") != nullptr);
}

TEST_CASE("S1502: the pre-Rule-4 concrete-owner DUPLICATES are demolished")
{
    vaml::register_builtin_elements();

    // (B) No concrete-owner duplicate survives for a shared base-declared DP.
    CHECK(DependencyProperty::TryGet("Command", "Button") == nullptr);
    CHECK(DependencyProperty::TryGet("CommandParameter", "Button") == nullptr);
    CHECK(DependencyProperty::TryGet("CommandTarget", "Button") == nullptr);
    CHECK(DependencyProperty::TryGet("Command", "RepeatButton") == nullptr);
    CHECK(DependencyProperty::TryGet("CommandParameter", "RepeatButton") == nullptr);
    CHECK(DependencyProperty::TryGet("CommandTarget", "RepeatButton") == nullptr);
    CHECK(DependencyProperty::TryGet("IsPressed", "RepeatButton") == nullptr);
    CHECK(DependencyProperty::TryGet("IsChecked", "CheckBox") == nullptr);
    CHECK(DependencyProperty::TryGet("IsThreeState", "CheckBox") == nullptr);
    CHECK(DependencyProperty::TryGet("IsChecked", "RadioButton") == nullptr);
}

TEST_CASE("S1502: bare element resolution hits the base-owner pair for every concrete control")
{
    vaml::register_builtin_elements();

    // (C) ResolveForElement (BARE) walks the owner-chain to the shared base pair.
    const DependencyProperty* buttonCmd =
        DependencyProperty::ResolveForElement("Command", "Button");
    REQUIRE(buttonCmd != nullptr);
    CHECK(buttonCmd == DependencyProperty::TryGet("Command", "ButtonBase"));

    const DependencyProperty* repeatCmd =
        DependencyProperty::ResolveForElement("Command", "RepeatButton");
    REQUIRE(repeatCmd != nullptr);
    CHECK(repeatCmd == DependencyProperty::TryGet("Command", "ButtonBase"));

    const DependencyProperty* checkChecked =
        DependencyProperty::ResolveForElement("IsChecked", "CheckBox");
    REQUIRE(checkChecked != nullptr);
    CHECK(checkChecked == DependencyProperty::TryGet("IsChecked", "ToggleButton"));

    const DependencyProperty* radioChecked =
        DependencyProperty::ResolveForElement("IsChecked", "RadioButton");
    REQUIRE(radioChecked != nullptr);
    CHECK(radioChecked == DependencyProperty::TryGet("IsChecked", "ToggleButton"));

    // Content on a Button resolves the ContentControl pair (bare).
    const DependencyProperty* buttonContent =
        DependencyProperty::ResolveForElement("Content", "Button");
    REQUIRE(buttonContent != nullptr);
    CHECK(buttonContent == DependencyProperty::TryGet("Content", "ContentControl"));
}

TEST_CASE("S1502: dotted owner resolution walks the owner-type base chain (WPF FromName)")
{
    vaml::register_builtin_elements();

    // (D) `RadioButton.IsChecked` (dotted) resolves the ToggleButton-declared DP
    // via the owner type's base walk — NOT a concrete ("IsChecked","RadioButton")
    // duplicate (which is demolished above).
    const DependencyProperty* dotted =
        DependencyProperty::ResolveForElement("RadioButton.IsChecked", "RadioButton");
    REQUIRE(dotted != nullptr);
    CHECK(dotted == DependencyProperty::TryGet("IsChecked", "ToggleButton"));

    // An exact (name, owner) pair still wins over the base walk (attached-style).
    // MenuItem registers its OWN Command pair on construction (a MenuItem-owned
    // String command, distinct from ButtonBase's object Command); construct one
    // so the exact pair exists, then assert it is preferred over the base walk.
    vaml::MenuItem mi;
    const DependencyProperty* exact =
        DependencyProperty::ResolveForElement("MenuItem.Command", "MenuItem");
    REQUIRE(exact != nullptr);
    CHECK(exact == DependencyProperty::TryGet("Command", "MenuItem"));

    // A genuinely unknown dotted property still resolves to NOTHING (never a
    // silent base-walk hit).
    CHECK(DependencyProperty::ResolveForElement("Button.NoSuchThingAtAll", "Button") == nullptr);
}

TEST_CASE("S1502: accessors round-trip THROUGH the base-owner pair")
{
    vaml::register_builtin_elements();

    // (E) Button's command accessor stores/reads the ButtonBase pair.
    int execCount = 0;
    Value lastParam = Value::Null();
    RelayCommand cmd([&](const Value& p) { ++execCount; lastParam = p; });

    Button b;
    CHECK(b.set_command(&cmd) == SetResult::APPLIED);
    CHECK(b.source_command() == static_cast<ICommand*>(&cmd));
    // The stored (Command, ButtonBase) pair holds the pointer.
    CHECK(b.Get(PropertyId::of("Command", "ButtonBase")).get<void*>() ==
          static_cast<void*>(&cmd));

    CHECK(b.set_command_parameter(Value::String("P")) == SetResult::APPLIED);
    CHECK(b.Get(PropertyId::of("CommandParameter", "ButtonBase")).get<std::string>() ==
          std::string("P"));

    (void)b.raise_click();
    CHECK(execCount == 1);
    CHECK(lastParam.get<std::string>() == std::string("P"));

    // RepeatButton shares the SAME ButtonBase pair.
    RepeatButton rb;
    CHECK(rb.set_command(&cmd) == SetResult::APPLIED);
    CHECK(rb.Get(PropertyId::of("Command", "ButtonBase")).get<void*>() ==
          static_cast<void*>(&cmd));
    CHECK(rb.set_is_pressed(true) == SetResult::APPLIED);
    CHECK(rb.is_pressed());
    CHECK(rb.Get(PropertyId::of("IsPressed", "ButtonBase")).get<int>() == 1);

    // CheckBox / RadioButton store through the ToggleButton pair.
    CheckBox cb;
    CHECK(cb.set_checked(2) == SetResult::APPLIED); // indeterminate
    CHECK(cb.checked() == 2);
    CHECK(cb.Get(PropertyId::of("IsChecked", "ToggleButton")).get<int>() == 2);
    CHECK(cb.set_is_three_state(true) == SetResult::APPLIED);
    CHECK(cb.Get(PropertyId::of("IsThreeState", "ToggleButton")).get<int>() == 1);

    RadioButton radio;
    CHECK(radio.set_checked(true) == SetResult::APPLIED);
    CHECK(radio.is_checked());
    CHECK(radio.Get(PropertyId::of("IsChecked", "ToggleButton")).get<int>() == 1);
}

TEST_CASE("S1502: authored base-owner DPs load + read back through the base pair")
{
    vaml::register_builtin_elements();

    // (F) Bare `IsChecked=` on a CheckBox resolves via the owner-chain to the
    // ToggleButton pair; dotted `RadioButton.IsChecked=` resolves via the owner
    // base walk to the same pair.
    VamlReader reader;
    auto root = reader.Load(
        "<StackPanel xmlns:x=\"http://schemas.microsoft.com/winfx/2006/xaml\">"
        "  <CheckBox x:Name=\"cb\" IsChecked=\"2\"/>"
        "  <RadioButton x:Name=\"rb\" RadioButton.IsChecked=\"1\"/>"
        "  <RepeatButton x:Name=\"rp\" CommandParameter=\"doc1\"/>"
        "</StackPanel>");
    REQUIRE(root != nullptr);
    (void)reader.finalize_visual_tree();

    auto* cb = dynamic_cast<CheckBox*>(reader.named("cb"));
    REQUIRE(cb != nullptr);
    CHECK(cb->checked() == 2);
    CHECK(cb->Get(PropertyId::of("IsChecked", "ToggleButton")).get<int>() == 2);

    auto* rb = dynamic_cast<RadioButton*>(reader.named("rb"));
    REQUIRE(rb != nullptr);
    CHECK(rb->is_checked());
    CHECK(rb->Get(PropertyId::of("IsChecked", "ToggleButton")).get<int>() == 1);

    auto* rp = dynamic_cast<RepeatButton*>(reader.named("rp"));
    REQUIRE(rp != nullptr);
    CHECK(rp->Get(PropertyId::of("CommandParameter", "ButtonBase")).get<std::string>() ==
          std::string("doc1"));
}
