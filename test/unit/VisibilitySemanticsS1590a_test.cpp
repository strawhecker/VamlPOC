// S1590a (dep:S1589) — the WPF VISIBILITY-SEMANTICS oracle for the Scene→draw
// encoder (vaml::vulkan::ui). Headless; no Vulkan runtime needed.
//
// This proves the byte-for-byte CORRECT (but deliberately-slow-at-this-step)
// behavior that S1590b must reproduce faster and identically. The WPF ground
// truth:
//
//   * `pushOpacity()` pushes `base.VisualOpacity = Opacity` ONLY when
//     `Visibility == Visible` (UIElement.cs:2687-2689).
//   * `ensureInvisible()` sets `base.VisualOpacity = 0` for BOTH Hidden AND
//     Collapsed (UIElement.cs:3023), and VisualOpacity COMPOSES down the whole
//     subtree — so a non-Visible element renders NOTHING and neither does any
//     descendant (the parent factor is 0, so every descendant's product is 0).
//
// The OLD VAML encoder diverged on two counts (both now closed):
//   (1) it skipped ONLY Collapsed — a Hidden element drew at FULL opacity, and
//   (2) it still walked + emitted the CHILDREN of a Collapsed/Hidden parent.
//
// These tests pin the WPF-faithful behavior:
//   * a Hidden element emits nothing;
//   * a Hidden subtree (children of a Hidden parent) emits nothing;
//   * a Collapsed subtree emits nothing;
//   * Visible opacity composition (0.5 × 0.8 = 0.4) is UNCHANGED;
//   * a detached root (no visibility ancestor) draws at its own opacity.

#include <vaml/vulkan/ui/UiScene.h>          // DrawItem, Color4, solid_rect
#include <vaml/vulkan/ui/UiSceneEncoder.h>   // encode_visual_tree
#include <vaml/vulkan/ui/GroupComposite.h>   // S1591 Stage 3.4 — composite authority (fold demolished)

#include <vaml/core/Element.h>   // StackPanel (the real panel)
#include <vaml/core/UIElement.h> // UIElement, Visibility
#include <vaml/core/Geometry.h>  // Size, Rect

#include <algorithm>
#include <unordered_map>
#include <vector>

#include "doctest/doctest.h"

using namespace vaml::vulkan::ui;
using namespace vaml::vulkan;

namespace {

// A real solid leaf: a UIElement with a content extent (Measure/Arrange give it
// a real final_rect to emit from).
struct SolidLeaf : vaml::FrameworkElement
{
    explicit SolidLeaf(float w, float h) : extent{ w, h } {}

    vaml::Size extent;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override
    {
        (void)available;
        return extent;
    }
};

// The material-authority seam backing this test: maps each element pointer to
// the ElementVisual the encoder should emit for it (mirrors how real control
// materials replace the seam in place).
std::unordered_map<const vaml::UIElement*, ElementVisual> g_visuals;

ElementVisual visual_of(const vaml::UIElement& e)
{
    auto it = g_visuals.find(&e);
    if (it != g_visuals.end())
        return it->second;
    return { MaterialKind::None, DrawItem{} };  // unlisted -> default (None)
}

void assign_solid(vaml::UIElement& e, const Color4& color)
{
    const vaml::Rect r = e.final_rect();
    ElementVisual v;
    v.kind = MaterialKind::Solid;
    v.item = solid_rect(r.x, r.y, r.width, r.height, color);
    g_visuals[&e] = v;
}

void clear_visuals() { g_visuals.clear(); }

// S1591 (Stage 3.4) — the SOLE opacity authority: composite the faithful
// composition-node tree (build_composition_tree over the real tree) and return the
// maximum pixel alpha. The flat encode carries BASE alpha only (fold DEMOLISHED).
float composite_max_alpha(const vaml::UIElement& root)
{
    const CompositeNode tree = build_composition_tree(root, visual_of);
    CompositeBuffer buf(128, 256);
    composite_tree(tree, buf);
    int mx = 0;
    for (int y = 0; y < buf.height(); ++y)
        for (int x = 0; x < buf.width(); ++x)
            mx = std::max(mx, static_cast<int>(buf.pixel(x, y).a));
    return static_cast<float>(mx) / 255.0f;
}

} // namespace

TEST_CASE("S1590a: a Hidden element emits nothing (WPF VisualOpacity=0, UIElement.cs:3023)")
{
    clear_visuals();
    vaml::StackPanel root;
    SolidLeaf* hidden = root.create_child<SolidLeaf>(10.0f, 10.0f);
    SolidLeaf* shown  = root.create_child<SolidLeaf>(10.0f, 10.0f);

    root.Measure(vaml::Size{ 100.0f, vaml::Size::Infinite().height });
    root.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 200.0f });

    assign_solid(*hidden, { 1, 0, 0, 1 });
    assign_solid(*shown,  { 0, 1, 0, 1 });
    // Hidden (NOT Collapsed) — the pre-S1590a bug drew this at full opacity.
    (void)hidden->set_visibility(vaml::Visibility::Hidden);

    std::vector<DrawItem> out;
    encode_visual_tree(root, visual_of, out);
    // Only the Visible leaf emits; the Hidden leaf contributes nothing.
    REQUIRE(out.size() == 1u);
    CHECK(out[0].x == doctest::Approx(shown->final_rect().x));
    CHECK(out[0].g == doctest::Approx(1.0f));
}

TEST_CASE("S1590a: a Hidden SUBTREE emits nothing (ancestor VisualOpacity 0 composes down)")
{
    clear_visuals();
    vaml::StackPanel root;
    vaml::StackPanel* mid = root.create_child<vaml::StackPanel>();
    SolidLeaf* leaf = mid->create_child<SolidLeaf>(10.0f, 10.0f);

    root.Measure(vaml::Size{ 100.0f, vaml::Size::Infinite().height });
    root.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 200.0f });

    assign_solid(*leaf, { 0, 0, 1, 1 });
    // The PARENT is Hidden; its (Visible) child must still emit NOTHING.
    (void)mid->set_visibility(vaml::Visibility::Hidden);

    std::vector<DrawItem> out;
    encode_visual_tree(root, visual_of, out);
    CHECK(out.empty());
}

TEST_CASE("S1590a: a Collapsed SUBTREE emits nothing (children of a Collapsed parent pruned)")
{
    clear_visuals();
    vaml::StackPanel root;
    vaml::StackPanel* mid = root.create_child<vaml::StackPanel>();
    SolidLeaf* leaf = mid->create_child<SolidLeaf>(10.0f, 10.0f);

    root.Measure(vaml::Size{ 100.0f, vaml::Size::Infinite().height });
    root.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 200.0f });

    assign_solid(*leaf, { 0, 1, 1, 1 });
    // WPF ensureInvisible(collapsed:true) -> VisualOpacity 0 -> whole subtree 0.
    (void)mid->set_visibility(vaml::Visibility::Collapsed);

    std::vector<DrawItem> out;
    encode_visual_tree(root, visual_of, out);
    CHECK(out.empty());
}

TEST_CASE("S1590a: Visible opacity composition UNCHANGED (0.5 x 0.8 = 0.4)")
{
    clear_visuals();
    vaml::StackPanel root;
    SolidLeaf* leaf = root.create_child<SolidLeaf>(10.0f, 10.0f);

    root.Measure(vaml::Size{ 100.0f, vaml::Size::Infinite().height });
    root.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 200.0f });

    assign_solid(*leaf, { 1, 1, 1, 1 });  // base alpha 1.0
    (void)root.set_opacity(0.5);
    (void)leaf->set_opacity(0.8);

    std::vector<DrawItem> out;
    encode_visual_tree(root, visual_of, out);
    REQUIRE(out.size() == 1u);
    // S1591 (Stage 3.4): the flat item carries BASE alpha; the WPF-observable
    // subtree alpha product 1.0 * 0.5 * 0.8 = 0.4 is the per-visual composite's.
    CHECK(out[0].a == doctest::Approx(1.0).epsilon(1e-6));
    CHECK(composite_max_alpha(root) == doctest::Approx(0.4).epsilon(0.02));
}

TEST_CASE("S1590a: a DETACHED root draws at its own opacity (no visibility ancestor)")
{
    clear_visuals();
    SolidLeaf leaf(20.0f, 10.0f);
    leaf.Measure(vaml::Size{ 100.0f, vaml::Size::Infinite().height });
    leaf.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 200.0f });

    assign_solid(leaf, { 1, 1, 1, 1 });
    (void)leaf.set_opacity(0.6);

    std::vector<DrawItem> out;
    encode_visual_tree(leaf, visual_of, out);
    REQUIRE(out.size() == 1u);
    // S1591 (Stage 3.4): base alpha in the flat stream; the 0.6 Opacity is the
    // per-visual composite's.
    CHECK(out[0].a == doctest::Approx(1.0).epsilon(1e-6));
    CHECK(composite_max_alpha(leaf) == doctest::Approx(0.6).epsilon(0.02));
}
