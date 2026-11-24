// S1502 — the honest owner-chain hierarchy test (Rule 4 / Rule 3).
//
// Proves the button family now derives the REAL WPF base chain
//   Button/RepeatButton : ButtonBase : ContentControl : Control : FrameworkElement
//   CheckBox/RadioButton : ToggleButton : ButtonBase : ContentControl : Control : FrameworkElement
// so `dynamic_cast` walks it 1:1 with the WPF source and the `"ButtonBase"` /
// `"ToggleButton"` / `"Control"` / `"ContentControl"` DP owner-strings name REAL
// classes (no phantoms). Also proves the shared command DP resolves on the real
// base owner and the inherited ICommandSource works via ButtonBase.
#include "doctest/doctest.h"

#include "vaml/core/Button.h"
#include "vaml/core/RepeatButton.h"
#include "vaml/core/CheckBox.h"
#include "vaml/core/RadioButton.h"
#include "vaml/core/ButtonBase.h"
#include "vaml/core/ToggleButton.h"
#include "vaml/core/ContentControl.h"
#include "vaml/core/Control.h"
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/DependencyProperty.h"

#include <typeinfo>

using namespace vaml;

TEST_CASE("S1502: Button derives the real ButtonBase : ContentControl : Control : FrameworkElement chain")
{
    Button b;
    CHECK(dynamic_cast<ButtonBase*>(&b) != nullptr);
    CHECK(dynamic_cast<ContentControl*>(&b) != nullptr);
    CHECK(dynamic_cast<Control*>(&b) != nullptr);
    CHECK(dynamic_cast<FrameworkElement*>(&b) != nullptr);
}

TEST_CASE("S1502: RepeatButton derives ButtonBase")
{
    RepeatButton r;
    CHECK(dynamic_cast<ButtonBase*>(&r) != nullptr);
    CHECK(dynamic_cast<ContentControl*>(&r) != nullptr);
    CHECK(dynamic_cast<Control*>(&r) != nullptr);
}

TEST_CASE("S1502: CheckBox and RadioButton derive the real ToggleButton : ButtonBase : ContentControl : Control chain")
{
    CheckBox cb;
    CHECK(dynamic_cast<ToggleButton*>(&cb) != nullptr);
    CHECK(dynamic_cast<ButtonBase*>(&cb) != nullptr);
    CHECK(dynamic_cast<ContentControl*>(&cb) != nullptr);
    CHECK(dynamic_cast<Control*>(&cb) != nullptr);

    RadioButton rb;
    CHECK(dynamic_cast<ToggleButton*>(&rb) != nullptr);
    CHECK(dynamic_cast<ButtonBase*>(&rb) != nullptr);
    CHECK(dynamic_cast<ContentControl*>(&rb) != nullptr);
    CHECK(dynamic_cast<Control*>(&rb) != nullptr);
}

TEST_CASE("S1502: the owner-strings name REAL classes — the ButtonBase/ToggleButton/Control/ContentControl classes exist")
{
    // A dynamic_cast to each real base type must succeed on a live object; this
    // is only possible because the classes are REAL (not phantom owner-strings).
    Button b;
    CHECK(typeid(*static_cast<ButtonBase*>(&b)) == typeid(Button));
    // The shared "ButtonBase"-owner Command DP is armed (registered) by construction.
    CHECK(DependencyProperty::TryGet("Command", "ButtonBase") != nullptr);
    CHECK(DependencyProperty::TryGet("CommandParameter", "ButtonBase") != nullptr);
    CHECK(DependencyProperty::TryGet("CommandTarget", "ButtonBase") != nullptr);
}

TEST_CASE("S1502: ToggleButton constructs and arms the shared ToggleButton-owner DPs (concrete base)")
{
    ToggleButton tb;
    CHECK(dynamic_cast<ButtonBase*>(&tb) != nullptr);
    CHECK(DependencyProperty::TryGet("IsChecked", "ToggleButton") != nullptr);
    CHECK(DependencyProperty::TryGet("IsThreeState", "ToggleButton") != nullptr);
}

TEST_CASE("S1502: ICommandSource is inherited via ButtonBase (CheckBox is-a ICommandSource, neutral null command)")
{
    CheckBox cb;
    ICommandSource* src = dynamic_cast<ICommandSource*>(&cb);
    CHECK(src != nullptr);
    // CheckBox does not set a command; the inherited ButtonBase query reads the
    // (unset) "ButtonBase"-owner Command DP and returns null.
    CHECK(src->source_command() == nullptr);
}
