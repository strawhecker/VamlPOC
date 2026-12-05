// S400_1 (dep:S400) — Icon at the presentation vertical-slice boundary
// (vaml::presentation). S1591 / D7: the type-switch render classifier
// (classify_merge_element / classify_element) is DELETED; the live render
// authority is UIElement::OnRender. An Icon has NO OnRender override, so it
// contributes NO DrawItem through the OnRender-driven seam — a real icon asset
// renders via its own OnRender (the S400_1/S409_1 atlas path) once that leaf
// lands; the fabricated "fallback glyph" classifier fill was phantom behavior
// and is deleted (NOT preserved). This asserts the faithful intermediate.
//
// Links vaml-presentation (PUBLIC-links vaml-vulkan -> vaml-core).

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include <vaml/core/Element.h>        // Icon (S400_1)
#include <vaml/core/UIElement.h>
#include <vaml/core/Geometry.h>       // Size, Rect
#include <vaml/presentation/VamlRenderer.h> // default_visual_of (the OnRender driver)

TEST_CASE("S1591/D7: Icon has no OnRender -> no draw through the OnRender seam")
{
    vaml::Icon ic;
    (void)ic.set_width(24.0);
    (void)ic.set_height(24.0);
    ic.Measure(vaml::Size{ 100.0f, 100.0f });
    ic.Arrange(vaml::Rect{ 3.0f, 5.0f, 24.0f, 24.0f });

    const vaml::vulkan::ui::ElementVisual ev = vaml::presentation::default_visual_of()(ic);
    // No OnRender override -> nothing recorded. The real icon quad is S409_1.
    SHOULD(ShouldlyIntegral(ev.kind == vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
}
