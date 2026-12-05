// S402 (dep:S401) — TextBox at the presentation vertical-slice boundary.
// S1591 / D7: the type-switch render classifier is DELETED; the live render
// authority is UIElement::OnRender. A TextBox is TEMPLATE-DRIVEN with no OnRender
// override in WPF — it contributes NO DrawItem through the OnRender seam; its
// edit-field chrome is owned by the template closure (S1533 / S1552_1). The
// fabricated classifier fill was phantom behavior and is deleted (NOT preserved).
//
// Links vaml-presentation (PUBLIC-links vaml-vulkan -> vaml-core).

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include <vaml/core/Element.h>            // TextBox (S402)
#include <vaml/core/UIElement.h>
#include <vaml/core/Geometry.h>           // Size, Rect
#include <vaml/presentation/VamlRenderer.h> // default_visual_of (the OnRender driver)

TEST_CASE("S1591/D7: TextBox is template-driven (no OnRender) -> no draw")
{
    vaml::TextBox tb;
    (void)tb.set_text("edit");
    tb.Measure(vaml::Size{ 120.0f, 30.0f });
    tb.Arrange(vaml::Rect{ 2.0f, 4.0f, 80.0f, 22.0f });

    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(tb).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
}
