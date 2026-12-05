// S593 (dep:S592) — ELEMENT ALPHA COMPOSITION (headless Rail 1).
//
// S1591 / D7: the render authority is now UIElement::OnRender (the type-switch
// classifier is DELETED). Alpha composition is proven on REAL OnRender output:
// a Panel with a Background draws a rect through Panel::OnRender; the S208
// encoder folds the element's effective_opacity into the item alpha EXACTLY
// ONCE. A Panel with NO Background draws nothing (Panel.cs:60-68), and a
// template-driven control (Label/Text) draws nothing until its OnRender/template
// lands — the old "classifier base-fill / neutral Label backdrop" phantom
// behavior is deleted (NOT preserved).
//
// The alpha values below are read from the ENCODED DrawItems (post single-fold),
// the honest render output the S206 scene consumes.

#include <vaml/presentation/VamlRenderer.h>

#include <vaml/core/Element.h>   // StackPanel, Label, TextBlock
#include <vaml/core/UIElement.h> // UIElement, Opacity/Background DPs
#include <vaml/core/Color.h>     // vaml::Color, parse_color
#include <vaml/core/ResourceDictionary.h> // register_element_brush
#include "vaml_test_brush.h"              // brush_value / make_brush (Brush-object paint)
#include <vaml/vulkan/ui/UiScene.h> // DrawItem, DrawItemKind, MaterialKind

#include "doctest/doctest.h"

#include <vector>

using namespace vaml::presentation;
using vaml::vulkan::ui::DrawItem;
using vaml::vulkan::ui::DrawItemKind;

namespace {

// Encodes a single real element through the S212 merge encoder (the S208 encoder
// walk + the single-fold opacity site), returning the FIRST emitted DrawItem.
DrawItem encode_first(const vaml::UIElement& root)
{
    std::vector<DrawItem> out;
    encode_visual_slice(root, default_visual_of(), out);
    REQUIRE(out.size() >= 1u);
    return out[0];
}

// Encodes and returns the item count (for the faithful "draws nothing" cases).
std::size_t encode_count(const vaml::UIElement& root)
{
    std::vector<DrawItem> out;
    encode_visual_slice(root, default_visual_of(), out);
    return out.size();
}

// Sets a Panel Background as a real Brush object on the Panel-owned DP (the
// WPF Panel.Background that Panel::OnRender reads).
void set_panel_background(vaml::StackPanel& p, const char* hex)
{
    (void)p.Set(::vaml::ids::Panel::Background,
                vaml::test::brush_value(vaml::parse_color(hex)));
}

} // namespace

TEST_CASE("S593 base panel: opaque Background + Opacity=0.5 -> item.a == 0.5 (SINGLE fold)")
{
    // A real StackPanel with an opaque Panel.Background + Opacity=0.5. The
    // Panel::OnRender rect alpha = bg.a (1.0); the ENCODER folds
    // effective_opacity ONCE -> 1.0 * 0.5 = 0.5 (a double-count would be 0.25).
    vaml::StackPanel p;
    set_panel_background(p, "#FF102030");
    (void)p.set_opacity(0.5);
    p.Measure(vaml::Size{ 100.0f, 100.0f });
    p.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    const DrawItem item = encode_first(p);
    CHECK(item.kind == DrawItemKind::SolidRect);
    CHECK(item.a == doctest::Approx(0.5f));  // bg.a (1.0) × Opacity (0.5) — folded ONCE
}

TEST_CASE("S593 panel Background=Transparent (alpha 0) -> item.a == 0")
{
    vaml::StackPanel p;
    set_panel_background(p, "#00000000");  // transparent
    p.Measure(vaml::Size{ 100.0f, 100.0f });
    p.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    const DrawItem item = encode_first(p);
    CHECK(item.a == doctest::Approx(0.0f));  // straight-alpha bg through, × Opacity 1
}

TEST_CASE("S593 panel semi-alpha Background + Opacity=1.0 -> item.a == bg.a")
{
    vaml::StackPanel p;
    set_panel_background(p, "#80FF0000");  // half-alpha red
    p.Measure(vaml::Size{ 100.0f, 100.0f });
    p.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    const DrawItem item = encode_first(p);
    CHECK(item.a == doctest::Approx(0x80 / 255.0f));  // ~0.502 — bg.a × Opacity 1.0
}

TEST_CASE("S593 cross-product: semi-alpha Background × Opacity=0.5 -> item.a == bg.a × 0.5")
{
    vaml::StackPanel p;
    set_panel_background(p, "#80FF0000");
    (void)p.set_opacity(0.5);
    p.Measure(vaml::Size{ 100.0f, 100.0f });
    p.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    const DrawItem item = encode_first(p);
    CHECK(item.a == doctest::Approx((0x80 / 255.0f) * 0.5f));  // bg.a × opacity — SINGLE fold
}

TEST_CASE("S1591/D7 panel default (no Background) -> Panel::OnRender draws nothing")
{
    // WPF Panel.cs:60-68: a null Background paints nothing. (The old classifier
    // base-fill that painted a neutral box regardless is DELETED — a divergence.)
    vaml::StackPanel p;
    p.Measure(vaml::Size{ 100.0f, 100.0f });
    p.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    CHECK(encode_count(p) == 0u);
}

TEST_CASE("S1591/D7 Label is template-driven (no OnRender) -> draws nothing")
{
    // A Label has no OnRender override; the old "neutral 0.85f/1.0 backdrop box"
    // was phantom behavior and is DELETED. Its appearance is the template's.
    vaml::Label label;
    (void)label.set_foreground(/*brushId=*/0);
    (void)label.set_opacity(0.4);
    label.Measure(vaml::Size{ 100.0f, 30.0f });
    label.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 30.0f });

    CHECK(encode_count(label) == 0u);
}

TEST_CASE("S1591/D7 TextBlock draws nothing until TextBlock::OnRender lands")
{
    // TextBlock::OnRender (the S409_1 multi-glyph DrawText path) is forward-bound;
    // until then a TextBlock contributes nothing through the OnRender seam.
    vaml::TextBlock t;
    (void)t.set_text("x");
    t.Measure(vaml::Size{ 100.0f, 30.0f });
    t.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 30.0f });

    CHECK(encode_count(t) == 0u);
}
