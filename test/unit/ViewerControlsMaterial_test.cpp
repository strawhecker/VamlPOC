// S403/S404/S405 — Slider / CheckBox / ScrollViewer at the presentation
// vertical-slice boundary (vaml::presentation). S1591 / D7: the type-switch
// render classifier (classify_merge_element / classify_element) is DELETED; the
// live render authority is UIElement::OnRender. Slider / CheckBox / ScrollViewer
// are TEMPLATE-DRIVEN controls with NO OnRender override in WPF (Control.cs) —
// they draw NOTHING through OnRender; their appearance is owned entirely by the
// template closure (S1533 S11db ControlTemplate rewrite + S1552_1 / S11am
// VisualStateManager). This test asserts the WPF-faithful intermediate: each of
// these controls contributes NO DrawItem via the OnRender-driven seam. The old
// "classifier fabricates a Solid fill" assertions were phantom behavior and are
// deleted (a real divergence from WPF; they are NOT preserved).
//
// Links vaml-presentation (PUBLIC-links vaml-vulkan -> vaml-core).

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include <vaml/core/Element.h>            // Slider, CheckBox, ScrollViewer
#include <vaml/core/UIElement.h>
#include <vaml/core/Geometry.h>
#include <vaml/presentation/VamlRenderer.h> // default_visual_of (the OnRender driver)

TEST_CASE("S1591/D7: Slider/CheckBox/ScrollViewer are template-driven -> no OnRender draw")
{
    vaml::Slider s;
    vaml::CheckBox cb;
    vaml::ScrollViewer sv;
    s.Measure(vaml::Size{ 120.0f, 10.0f });
    s.Arrange(vaml::Rect{ 0.0f, 0.0f, 120.0f, 8.0f });
    cb.Measure(vaml::Size{ 20.0f, 20.0f });
    cb.Arrange(vaml::Rect{ 0.0f, 0.0f, 20.0f, 20.0f });
    sv.Measure(vaml::Size{ 120.0f, 80.0f });
    sv.Arrange(vaml::Rect{ 0.0f, 0.0f, 120.0f, 80.0f });

    // None of these controls overrides OnRender (WPF: Control is template-driven),
    // so the OnRender-driven seam yields NO visual. Their appearance is the
    // template closure's (S1533 / S1552_1), NOT a classifier fill.
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(s).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(cb).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
    SHOULD(ShouldlyIntegral(vaml::presentation::default_visual_of()(sv).kind ==
                            vaml::vulkan::ui::MaterialKind::None).ShouldBe(true));
}
