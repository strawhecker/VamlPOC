// S470/S471/S472/S473 (Sprint 11c) — the DockPanel + selection controls at the
// presentation vertical-slice boundary. S1591 / D7: the type-switch render
// classifier is DELETED; the live render authority is UIElement::OnRender.
// DockPanel / RadioButton / ComboBox / ListBox / ListView are container /
// template-driven controls with NO OnRender override in WPF — they contribute
// NO DrawItem through the OnRender seam; their appearance is the template
// closure's (S1533 / S1552_1) or their CHILDREN's. The fabricated classifier
// fills were phantom behavior and are deleted (NOT preserved).
//
// Links vaml-presentation (PUBLIC-links vaml-vulkan -> vaml-core).

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include <vaml/core/Element.h>            // DockPanel, RadioButton, ComboBox, ListBox, ListView
#include <vaml/core/UIElement.h>
#include <vaml/core/Geometry.h>
#include <vaml/presentation/VamlRenderer.h> // default_visual_of (the OnRender driver)

TEST_CASE("S1591/D7: DockPanel + selection controls are template/container-driven -> no OnRender draw")
{
    const vaml::Size slot{ 100.0f, 40.0f };
    vaml::DockPanel dock; vaml::RadioButton radio; vaml::ComboBox cb;
    vaml::ListBox lb; vaml::ListView listview;
    dock.Measure(slot);  dock.Arrange(vaml::Rect{ 0,0,100,60 });
    radio.Measure(slot); radio.Arrange(vaml::Rect{ 0,0,16,16 });
    cb.Measure(slot);    cb.Arrange(vaml::Rect{ 0,0,100,22 });
    lb.Measure(slot);    lb.Arrange(vaml::Rect{ 0,0,100,80 });
    listview.Measure(slot); listview.Arrange(vaml::Rect{ 0,0,100,80 });

    // None of these overrides OnRender; the OnRender seam yields no draw.
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(dock).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(radio).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(cb).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(lb).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(listview).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
}
