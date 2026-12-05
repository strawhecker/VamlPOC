// S401 (dep:S400) — Button at the presentation vertical-slice boundary.
// S1591 / D7: the type-switch render classifier is DELETED; the live render
// authority is UIElement::OnRender. A Button is TEMPLATE-DRIVEN with no OnRender
// override in WPF — it contributes NO DrawItem through the OnRender seam; its
// appearance (fill/states/IsEnabled fade) is owned by the template closure
// (S1533 / S1552_1). The fabricated classifier fill was phantom behavior and is
// deleted (NOT preserved).
//
// Links vaml-presentation (PUBLIC-links vaml-vulkan -> vaml-core).

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include <vaml/core/Element.h>            // Button (S401)
#include <vaml/core/UIElement.h>
#include <vaml/core/Geometry.h>           // Size, Rect
#include <vaml/presentation/VamlRenderer.h> // default_visual_of (the OnRender driver)

TEST_CASE("S1591/D7: Button is template-driven (no OnRender) -> no draw")
{
    vaml::Button b;
    b.Measure(vaml::Size{ 100.0f, 40.0f });
    b.Arrange(vaml::Rect{ 5.0f, 7.0f, 60.0f, 24.0f });

    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(b).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));

    // A disabled Button is likewise template-owned -> no OnRender draw.
    vaml::Button disabled;
    (void)disabled.set_is_enabled(false);
    disabled.Measure(vaml::Size{ 100.0f, 40.0f });
    disabled.Arrange(vaml::Rect{ 0.0f, 0.0f, 60.0f, 24.0f });
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(disabled).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
}
