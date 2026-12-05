// S409_1 (dep:S408) — VIEWER-GROWTH: the S10 control set at the presentation
// vertical-slice boundary. S1591 / D7: the type-switch render classifier is
// DELETED; the live render authority is UIElement::OnRender. The S10 controls
// (Text/Icon/Button/TextBox/Slider/CheckBox/ScrollViewer) are template-driven
// with NO OnRender override in WPF — they contribute NO DrawItem through the
// OnRender seam; their appearance is owned by the template closure (S1533 /
// S1552_1). The fabricated classifier materials were phantom behavior and are
// deleted (NOT preserved). This asserts the WPF-faithful intermediate.
//
// Links vaml-presentation (PUBLIC-links vaml-vulkan -> vaml-core).

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include <vaml/core/Element.h>                // the S10 controls
#include <vaml/core/UIElement.h>
#include <vaml/core/Geometry.h>
#include <vaml/presentation/VamlRenderer.h>   // default_visual_of (the OnRender driver)

TEST_CASE("S1591/D7: the S10 controls (template-driven) render NOTHING through OnRender")
{
    vaml::TextBlock text;
    vaml::Button   button;
    vaml::TextBox  textbox;
    vaml::Slider   slider;
    vaml::CheckBox checkbox;
    vaml::ScrollViewer scroll;
    vaml::Icon     icon;

    const vaml::Size slot{ 100.0f, 30.0f };
    text.Measure(slot);    text.Arrange(vaml::Rect{ 0, 0, 80, 20 });
    button.Measure(slot);  button.Arrange(vaml::Rect{ 0, 0, 80, 24 });
    textbox.Measure(slot); textbox.Arrange(vaml::Rect{ 0, 0, 80, 22 });
    slider.Measure(slot);  slider.Arrange(vaml::Rect{ 0, 0, 80, 8 });
    checkbox.Measure(slot); checkbox.Arrange(vaml::Rect{ 0, 0, 16, 16 });
    scroll.Measure(slot);  scroll.Arrange(vaml::Rect{ 0, 0, 80, 60 });
    icon.Measure(slot);    icon.Arrange(vaml::Rect{ 0, 0, 20, 20 });

    // No OnRender override on any of these -> the OnRender seam yields nothing.
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(text).kind == vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(button).kind == vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(textbox).kind == vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(slider).kind == vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(checkbox).kind == vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(scroll).kind == vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(icon).kind == vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
}
