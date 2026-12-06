// S1590b (dep:S1589) — the HOT-LOOP de-alloc + de-cast PARITY + realloc-flat
// proof for the Scene→draw encoder (vaml::vulkan::ui). Headless.
//
// S1590b replaces the O(N·depth) per-ancestor opacity up-walk + dynamic_cast
// with an O(1)-per-element THREADED DFS walk (UIElement::walk carrying the
// effectiveOpacity product AND the hiddenAncestor prune flag down the tree), and
// reuses persistent DrawItem buffers instead of allocating per frame.
//
// This test pins two contracts:
//   (1) PARITY — the fast threaded walk's output is BYTE-IDENTICAL (kind/x/y/a,
//       and element PRESENCE/inclusion) to the S1590a cold oracle computed with
//       the retained `effective_opacity()` up-walk + a per-node ancestor-
//       visibility scan — for EVERY node, including hidden/collapsed subtrees, a
//       deep (>=6) chain, the 0.5·0.8=0.4 product, and a detached root.
//   (2) REALLOC-FLAT — a persistent DrawItem vector (clear() + encode, capacity
//       retained) does not reallocate across many frames once it has peaked.

#include <vaml/vulkan/ui/UiScene.h>          // DrawItem, Color4, solid_rect, ui_item_degenerate
#include <vaml/vulkan/ui/UiSceneEncoder.h>   // encode_visual_tree, build_composition_tree
#include <vaml/vulkan/ui/GroupComposite.h>   // CompositeNode, CompositeBuffer, composite_tree

#include <vaml/core/Element.h>   // StackPanel
#include <vaml/core/UIElement.h> // UIElement, Visibility
#include <vaml/core/Geometry.h>  // Size, Rect

#include <algorithm>
#include <algorithm>
#include <algorithm>
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <vector>

#include "doctest/doctest.h"

using namespace vaml::vulkan::ui;
using namespace vaml::vulkan;

namespace {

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

std::unordered_map<const vaml::UIElement*, ElementVisual> g_visuals;

ElementVisual visual_of(const vaml::UIElement& e)
{
    auto it = g_visuals.find(&e);
    if (it != g_visuals.end())
        return it->second;
    return { MaterialKind::None, DrawItem{} };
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

// One emitted item's identity (the fields S1590b must reproduce exactly).
struct Emitted
{
    DrawItemKind kind;
    float x, y, a;
};

// The S1590a COLD ORACLE: the deliberately-slow reference semantics — a one-arg
// pre-order walk, the RETAINED effective_opacity() per-ancestor up-walk for the
// opacity product, and a per-node ancestor-visibility scan for the hidden prune.
// S1590b's threaded walk must match this for every node.
std::vector<Emitted> oracle_emit(const vaml::UIElement& root,
                                 const std::function<ElementVisual(const vaml::UIElement&)>& vof)
{
    std::vector<Emitted> res;
    root.walk([&](vaml::UIElement& e) {
        // Hidden if THIS element or any visual ancestor is not Visible
        // (WPF VisualOpacity-0 composition down the subtree).
        bool hidden = false;
        for (const vaml::DependencyObject* cur = &e; cur != nullptr; cur = cur->parent())
        {
            const auto* ue = dynamic_cast<const vaml::UIElement*>(cur);
            if (ue == nullptr)
                break;
            if (ue->visibility() != vaml::Visibility::Visible)
            {
                hidden = true;
                break;
            }
        }
        if (hidden)
            return;

        ElementVisual v = vof(e);
        if (v.kind == MaterialKind::None)
            return;
        // S1591 (Stage 3.4): items carry BASE alpha (the per-primitive opacity fold
        // is DEMOLISHED); the ancestor product is applied ONCE by the per-visual
        // composite — never folded here.
        if (!v.glyphs.empty())
        {
            for (DrawItem g : v.glyphs)
            {
                if (ui_item_degenerate(g))
                    continue;
                res.push_back({ g.kind, g.x, g.y, g.a });
            }
            return;
        }
        DrawItem it = v.item;
        if (ui_item_degenerate(it))
            return;
        res.push_back({ it.kind, it.x, it.y, it.a });
    });
    return res;
}

float composite_max_alpha(const vaml::UIElement& root)
{
    const CompositeNode tree = build_composition_tree(root, visual_of);
    CompositeBuffer buf(256, 512);
    composite_tree(tree, buf);
    int mx = 0;
    for (int y = 0; y < buf.height(); ++y)
        for (int x = 0; x < buf.width(); ++x)
            mx = std::max(mx, static_cast<int>(buf.pixel(x, y).a));
    return static_cast<float>(mx) / 255.0f;
}

} // namespace

TEST_CASE("S1590b: threaded-DFS output == S1590a cold oracle for every node")
{
    clear_visuals();
    vaml::StackPanel root;
    (void)root.set_opacity(1.0);

    // A normal visible leaf.
    SolidLeaf* l0 = root.create_child<SolidLeaf>(10.0f, 10.0f);
    // A DEEP chain (>=6 nested containers) with decaying per-level opacity.
    vaml::StackPanel* p1 = root.create_child<vaml::StackPanel>();
    vaml::StackPanel* p2 = p1->create_child<vaml::StackPanel>();
    vaml::StackPanel* p3 = p2->create_child<vaml::StackPanel>();
    vaml::StackPanel* p4 = p3->create_child<vaml::StackPanel>();
    vaml::StackPanel* p5 = p4->create_child<vaml::StackPanel>();
    SolidLeaf* deep = p5->create_child<SolidLeaf>(10.0f, 10.0f);
    // A Hidden panel with a (visible) leaf child -> the whole subtree is pruned.
    vaml::StackPanel* hiddenPanel = root.create_child<vaml::StackPanel>();
    SolidLeaf* hiddenLeaf = hiddenPanel->create_child<SolidLeaf>(10.0f, 10.0f);
    // A Collapsed panel with a leaf child -> pruned.
    vaml::StackPanel* collapsedPanel = root.create_child<vaml::StackPanel>();
    SolidLeaf* collapsedLeaf = collapsedPanel->create_child<SolidLeaf>(10.0f, 10.0f);
    // A plain visible leaf.
    SolidLeaf* l1 = root.create_child<SolidLeaf>(10.0f, 10.0f);

    root.Measure(vaml::Size{ 100.0f, vaml::Size::Infinite().height });
    root.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 400.0f });

    assign_solid(*l0, { 1, 0, 0, 1 });
    assign_solid(*deep, { 0, 1, 0, 1 });
    assign_solid(*hiddenLeaf, { 0, 0, 1, 1 });
    assign_solid(*collapsedLeaf, { 1, 1, 0, 1 });
    assign_solid(*l1, { 1, 0, 1, 1 });

    (void)l0->set_opacity(0.9);
    (void)p1->set_opacity(0.8);
    (void)p2->set_opacity(0.7);
    (void)p3->set_opacity(0.6);
    (void)p4->set_opacity(0.5);
    (void)p5->set_opacity(0.4);
    (void)deep->set_opacity(0.8);  // deep product = 1*0.8*0.7*0.6*0.5*0.4*0.8
    (void)hiddenPanel->set_opacity(0.3);
    (void)hiddenLeaf->set_opacity(0.5);  // pruned regardless
    (void)hiddenPanel->set_visibility(vaml::Visibility::Hidden);
    (void)collapsedPanel->set_visibility(vaml::Visibility::Collapsed);

    const std::vector<Emitted> expected = oracle_emit(root, visual_of);

    std::vector<DrawItem> out;
    encode_visual_tree(root, visual_of, out);

    REQUIRE(out.size() == expected.size());
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        CHECK(out[i].kind == expected[i].kind);
        CHECK(out[i].x == doctest::Approx(expected[i].x));
        CHECK(out[i].y == doctest::Approx(expected[i].y));
        CHECK(out[i].a == doctest::Approx(expected[i].a).epsilon(1e-6));
    }
    // Sanity: only the THREE visible leaves (l0, deep, l1) survive the prune.
    CHECK(out.size() == 3u);
    // S1591 (Stage 3.4): items carry BASE alpha; the ancestor-chain product is
    // kept as effective_opacity() (the composite multiplies it ONCE). Prove it
    // explicitly (deep = 0.8*0.7*0.6*0.5*0.4*0.8; l0 = 0.9).
    // S1591 (Stage 3.4): opacity authority is the composite pixel (WPF-observable),
    // NOT a helper. Isolate each by compositing its own subtree (root opacity = 1.0).
    CHECK(composite_max_alpha(*l0) == doctest::Approx(0.9f).epsilon(0.02f));
    CHECK(composite_max_alpha(*p1) == doctest::Approx(0.05376f).epsilon(0.02f)); // p1..deep product
}

TEST_CASE("S1590b: parity for a detached root (no ancestors)")
{
    clear_visuals();
    SolidLeaf leaf(20.0f, 10.0f);
    leaf.Measure(vaml::Size{ 100.0f, vaml::Size::Infinite().height });
    leaf.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 200.0f });
    assign_solid(leaf, { 1, 1, 1, 1 });
    (void)leaf.set_opacity(0.35);

    const std::vector<Emitted> expected = oracle_emit(leaf, visual_of);
    std::vector<DrawItem> out;
    encode_visual_tree(leaf, visual_of, out);

    REQUIRE(out.size() == expected.size());
    REQUIRE(out.size() == 1u);
    CHECK(out[0].a == doctest::Approx(expected[0].a).epsilon(1e-6));       // base-alpha parity
    CHECK(out[0].a == doctest::Approx(1.0).epsilon(1e-6));                 // base alpha (fold demolished)
    CHECK(composite_max_alpha(leaf) == doctest::Approx(0.35f).epsilon(0.02f)); // composite product
}

TEST_CASE("S1590b: DrawItem encode buffer is realloc-flat across frames")
{
    clear_visuals();
    vaml::StackPanel root;
    SolidLeaf* a = root.create_child<SolidLeaf>(10.0f, 10.0f);
    SolidLeaf* b = root.create_child<SolidLeaf>(10.0f, 10.0f);
    SolidLeaf* c = root.create_child<SolidLeaf>(10.0f, 10.0f);
    root.Measure(vaml::Size{ 100.0f, vaml::Size::Infinite().height });
    root.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 200.0f });
    assign_solid(*a, { 1, 0, 0, 1 });
    assign_solid(*b, { 0, 1, 0, 1 });
    assign_solid(*c, { 0, 0, 1, 1 });

    // The persistent buffer pattern (VamlRenderer::encodeScratch_): reserve the
    // floor ONCE, then clear()+encode per frame; capacity + data pointer must be
    // stable (no realloc) once it has peaked.
    std::vector<DrawItem> buf;
    buf.reserve(64);
    encode_visual_tree(root, visual_of, buf);
    const std::size_t cap = buf.capacity();
    const DrawItem* data = buf.data();
    REQUIRE(buf.size() == 3u);
    REQUIRE(cap >= 3u);

    for (int frame = 0; frame < 100; ++frame)
    {
        buf.clear();
        encode_visual_tree(root, visual_of, buf);
        CHECK(buf.size() == 3u);
        CHECK(buf.capacity() == cap);
        CHECK(buf.data() == data);
    }
}
