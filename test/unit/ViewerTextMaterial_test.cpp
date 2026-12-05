// S400 (dep:S368) — TextBlock at the presentation vertical-slice boundary.
// S1591 / D7: the type-switch render classifier is DELETED; the live render
// authority is UIElement::OnRender. TextBlock::OnRender (the S409_1 multi-glyph
// DrawText path) is forward-bound; until it lands a TextBlock contributes NO
// DrawItem through the OnRender seam. (A live viewer that wants real SDF glyphs
// installs a text seam via set_visual_of — see vaml_viewer/app.cpp.) The
// fabricated classifier TextGlyph was phantom behavior and is deleted.
//
// This target links vaml-presentation (which PUBLIC-links vaml-vulkan, which
// PUBLIC-links vaml-core), so the core TextBlock + TextLayout + the vulkan
// DrawItem types are all reachable.

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include <vaml/core/Element.h>        // TextBlock (S400, 11k-1)
#include <vaml/core/UIElement.h>
#include <vaml/core/Geometry.h>       // Size, Rect
#include <vaml/presentation/VamlRenderer.h> // default_visual_of (the OnRender driver)

TEST_CASE("S1591/D7: TextBlock draws nothing until TextBlock::OnRender lands")
{
    vaml::TextBlock t;
    (void)t.set_text("Hi");
    (void)t.set_font_size(16.0);
    t.Measure(vaml::Size{ 200.0f, 100.0f });
    t.Arrange(vaml::Rect{ 7.0f, 9.0f, 100.0f, 20.0f });

    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(t).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
}
