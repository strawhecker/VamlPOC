// S1591 (rev 10, dep:S1590b) — GROUP COMPOSITING reference proof.
//
// WPF ground truth: `Visual.UpdateOpacity` (Visual.cs:1301) sets the alpha on the
// COMPOSITION NODE via `DUCE.CompositionNode.SetAlpha(handle, opacity, channel)`
// (Visual.cs:1315) — opacity is applied ONCE to the whole flattened visual
// sub-tree (a GROUP composite), NOT folded into each primitive. The live VAML
// encoder currently folds opacity PER PRIMITIVE (`item.a *= effectiveOpacity`);
// the two models agree when a group's primitives do not overlap and DIVERGE
// (the per-primitive product double-darkens the overlap) when they do. These
// tests are the missing gate-3 `group != per-primitive` proof, executed
// headlessly against the reference compositor (GroupComposite.h) on BOTH lanes.
//
//   (1) HEADLINE: two overlapping opaque rects under a 0.5 group differ between
//       the per-primitive product and the group composite (proves the divergence
//       is real AND that the reference implements the correct group result).
//   (2) The group applies alpha ONCE: the overlap pixel's alpha is 0.5, not the
//       compounded 0.75 the per-primitive product yields.
//   (3) DISJOINT primitives: group == per-primitive (the models coincide).
//   (4) Group alpha 1.0 == direct rasterize (the fast-path equivalence).
//   (5) Group alpha 0.0 contributes nothing.
//   (6) The group composite honors each item's clip.

#include <vaml/vulkan/ui/GroupComposite.h>
#include <vaml/vulkan/ui/UiScene.h>   // DrawItem, Color4, solid_rect
#include <vaml/vulkan/ui/UiSceneEncoder.h> // build_composition_tree (the real-tree bridge)
#include <vaml/core/UIElement.h>      // vaml::UIElement (the REAL core visual tree)
#include <vaml/core/Transform.h>      // vaml::TranslateTransform / Matrix2D (SetTransform)
#include <vaml/core/Brush.h>          // vaml::SolidColorBrush (VisualOpacityMask → SetAlphaMask)
#include <vaml/core/Effect.h>         // vaml::DropShadowEffect (VisualEffect → SetEffect)
#include <vaml/core/VectorDrawing.h>  // vaml::EllipseGeometry (the Clip GEOMETRY region, item 1.5)
#include <vaml/core/Color.h>          // vaml::Color

#include <memory>                     // std::make_shared (register-exposing bridge test)

#include "doctest/doctest.h"

using namespace vaml::vulkan::ui;

namespace {

bool near8(std::uint8_t a, int b, int tol = 2)
{
    return (a > b ? a - b : b - a) <= tol;
}

bool pixel_near(const Rgba8& p, int r, int g, int b, int a, int tol = 2)
{
    return near8(p.r, r, tol) && near8(p.g, g, tol) && near8(p.b, b, tol) && near8(p.a, a, tol);
}

bool pixel_eq(const Rgba8& p, const Rgba8& q, int tol = 1)
{
    return near8(p.r, q.r, tol) && near8(p.g, q.g, tol) && near8(p.b, q.b, tol) && near8(p.a, q.a, tol);
}

// Two opaque rectangles that OVERLAP in x in [3,5): red over [0,5), blue over [3,10).
std::vector<DrawItem> overlap_items()
{
    return {
        solid_rect(0.0f, 0.0f, 5.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }), // red
        solid_rect(3.0f, 0.0f, 7.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }), // blue
    };
}

} // namespace

TEST_CASE("S1591 group compositing: group != per-primitive on OVERLAPPING primitives")
{
    const std::vector<DrawItem> items = overlap_items();

    CompositeBuffer per(10, 10);
    composite_per_primitive(items, 0.5, per);

    CompositeBuffer grp(10, 10);
    composite_group(items, 0.5, grp);

    // (1) HEADLINE: the overlap pixel (x in [3,5)) DIFFERS between the models.
    const Rgba8 po = per.pixel(4, 5);
    const Rgba8 go = grp.pixel(4, 5);
    CHECK_FALSE(pixel_eq(po, go, 8));

    // The per-primitive product blends red THEN blue each at 0.5 against the
    // destination -> a reddish-blue mix (~85,0,170) at alpha ~0.75.
    CHECK(near8(po.a, 191, 3));      // compounded: 1 - (1-0.5)(1-0.5) = 0.75 -> 191
    CHECK(near8(po.r, 85, 3));       // 0.25/0.75 = 0.333 -> 85
    CHECK(near8(po.b, 170, 3));      // 0.50/0.75 = 0.667 -> 170

    // The group composite flattens first (blue fully covers red in the layer) then
    // applies 0.5 ONCE -> pure blue at alpha 0.5.
    CHECK(near8(go.a, 128, 3));      // 0.5 applied ONCE -> 128 (NOT 191)
    CHECK(near8(go.r, 0, 3));        // pure blue, no reddish bleed
    CHECK(near8(go.b, 255, 3));
}

TEST_CASE("S1591 group compositing: DISJOINT primitives — group == per-primitive")
{
    // Non-overlapping rects: each pixel is covered by exactly one primitive, so
    // the per-primitive product and the group composite MUST coincide.
    const std::vector<DrawItem> items = {
        solid_rect(0.0f, 0.0f, 4.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }),
        solid_rect(6.0f, 0.0f, 4.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }),
    };

    CompositeBuffer per(10, 10);
    composite_per_primitive(items, 0.5, per);
    CompositeBuffer grp(10, 10);
    composite_group(items, 0.5, grp);

    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            CHECK(pixel_eq(per.pixel(x, y), grp.pixel(x, y), 1));

    // And the covered pixels hold the plain 0.5 alpha (one fold).
    CHECK(near8(grp.pixel(1, 5).a, 128, 2));
    CHECK(near8(grp.pixel(8, 5).a, 128, 2));
}

TEST_CASE("S1591 group compositing: group alpha 1.0 == direct rasterize (fast path)")
{
    const std::vector<DrawItem> items = overlap_items();

    CompositeBuffer direct(10, 10);
    rasterize_items(items, direct);              // local alpha, no group alpha

    CompositeBuffer grp(10, 10);
    composite_group(items, 1.0, grp);            // group at 1.0 must be identical

    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            CHECK(pixel_eq(direct.pixel(x, y), grp.pixel(x, y), 1));

    // Overlap is opaque blue (blue over red at local alpha 1.0).
    const Rgba8 o = grp.pixel(4, 5);
    CHECK(pixel_near(o, 0, 0, 255, 255, 2));
}

TEST_CASE("S1591 group compositing: group alpha 0.0 contributes nothing")
{
    const std::vector<DrawItem> items = overlap_items();
    CompositeBuffer grp(10, 10);
    composite_group(items, 0.0, grp);
    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            CHECK(grp.pixel(x, y).a == 0);
}

TEST_CASE("S1591 group compositing: the composite honors each item's clip")
{
    // A red rect over the whole buffer, clipped to x in [0,5): the group composite
    // must fill only the clipped region (outside the clip stays transparent).
    DrawItem item = solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f });
    item.clipActive = true;
    item.clipX = 0.0f; item.clipY = 0.0f; item.clipW = 5.0f; item.clipH = 10.0f;

    CompositeBuffer grp(10, 10);
    composite_group({ item }, 0.5, grp);

    CHECK(grp.pixel(2, 5).a > 0);          // inside clip -> drawn
    CHECK(near8(grp.pixel(2, 5).a, 128, 2));
    CHECK(grp.pixel(7, 5).a == 0);         // outside clip -> transparent
}

// ---------------------------------------------------------------------------
// Composition-node TREE (the faithful WPF model; `composite_group` is its
// single-node leaf case). WPF ground truth: each Visual is a DUCE.CompositionNode
// with its own SetAlpha (Visual.cs UpdateOpacity), its own content attached
// (UpdateContent -> RenderContent), and child Visuals nested via InsertChildAt
// (UpdateChildren). A parent node's alpha therefore fades its ENTIRE flattened
// sub-tree — content AND descendants — applied once, recursively.
// ---------------------------------------------------------------------------

TEST_CASE("S1591 group compositing: single-node tree == composite_group (leaf case)")
{
    // A `CompositeNode` with no children is exactly the flat `composite_group` case.
    const std::vector<DrawItem> items = overlap_items();

    CompositeBuffer flat(10, 10);
    composite_group(items, 0.5, flat);

    CompositeNode node;
    node.alpha = 0.5;
    node.items = items;
    CompositeBuffer tree(10, 10);
    composite_tree(node, tree);

    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            CHECK(pixel_eq(flat.pixel(x, y), tree.pixel(x, y), 1));
}

TEST_CASE("S1591 group compositing: leaf at alpha 1.0 == direct rasterize (fast path)")
{
    const std::vector<DrawItem> items = overlap_items();

    CompositeBuffer direct(10, 10);
    rasterize_items(items, direct);

    CompositeNode node;      // alpha 1.0, no children -> no layer
    node.items = items;
    CompositeBuffer tree(10, 10);
    composite_tree(node, tree);

    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            CHECK(pixel_eq(direct.pixel(x, y), tree.pixel(x, y), 1));
}

TEST_CASE("S1591 group compositing: NESTED groups — the tree is NOT a flat group")
{
    // Faithful WPF node tree: a parent (opacity 0.5) whose own content is an opaque
    // RED rect, with a CHILD visual (opacity 0.5) whose content is an opaque BLUE
    // rect, both covering the whole buffer. WPF composites bottom-up: the child
    // (blue @0.5 over the parent's red) becomes a translucent purple inside the
    // parent's layer, THEN the parent's 0.5 fades the whole thing once.
    CompositeNode child;
    child.alpha = 0.5;
    child.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) }; // blue

    CompositeNode parent;
    parent.alpha = 0.5;
    parent.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }) }; // red
    parent.children = { child };

    CompositeBuffer nested(10, 10);
    composite_tree(parent, nested);

    // Expected (per-pixel math): child blue @0.5 over parent red -> premult
    // (0.5,0,0.5,1.0) in the parent layer; parent @0.5 -> premult (0.25,0,0.25,0.5)
    // -> straight (0.5,0,0.5) at alpha 0.5 => (128,0,128,128).
    const Rgba8 n = nested.pixel(5, 5);
    CHECK(pixel_near(n, 128, 0, 128, 128, 3));

    // A FLAT single group over the SAME two primitives (@0.5) is DIFFERENT: the
    // blue covers red inside the layer, then 0.5 fades -> pure blue (0,0,255,128).
    std::vector<DrawItem> both = parent.items;
    both.insert(both.end(), child.items.begin(), child.items.end());
    CompositeBuffer flatgrp(10, 10);
    composite_group(both, 0.5, flatgrp);
    const Rgba8 f = flatgrp.pixel(5, 5);
    CHECK(pixel_near(f, 0, 0, 255, 128, 3));

    // The node TREE is materially different from the flat group (the nesting of
    // per-visual alpha changes the result) — proving structure, not just totals.
    CHECK_FALSE(pixel_eq(n, f, 8));

    // And it is different from the naive per-primitive product (0.5*0.5 = 0.25
    // folded into each primitive and blended in list order) as well.
    CompositeBuffer per(10, 10);
    composite_per_primitive(both, 0.25, per);
    CHECK_FALSE(pixel_eq(n, per.pixel(5, 5), 8));
}

TEST_CASE("S1591 group compositing: tree z-order — content behind children")
{
    // The child node must paint ON TOP of the parent's own content (Visual.cs
    // class doc: content is always behind children). Parent opaque green, child
    // opaque blue covering the same area at alpha 1.0 -> the child (blue) wins.
    CompositeNode child;
    child.alpha = 1.0;
    child.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) }; // blue

    CompositeNode parent;
    parent.alpha = 1.0;
    parent.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 1.0f, 0.0f, 1.0f }) }; // green
    parent.children = { child };

    CompositeBuffer out(10, 10);
    composite_tree(parent, out);
    CHECK(pixel_near(out.pixel(5, 5), 0, 0, 255, 255, 2));  // blue on top
}

// ---------------------------------------------------------------------------
// The BRIDGE: build the composition-node TREE from the REAL core UIElement tree
// (build_composition_tree) and prove it is the faithful WPF per-node-alpha model —
// per-node LOCAL VisualOpacity (not the folded ancestor product), content-behind-
// children, hidden subtree pruned — and that the CURRENT LIVE flat encode
// (encode_visual_tree, per-primitive ancestor fold) DIVERGES from it on overlap.
// ---------------------------------------------------------------------------

namespace {

// Depth in the UIElement tree (root 0), read off the parent chain — used to give
// each level a distinct color in the visualOf seam below.
int tree_depth(const vaml::UIElement& e)
{
    int d = 0;
    for (const vaml::DependencyObject* p = e.parent(); p != nullptr; p = p->parent())
        ++d;
    return d;
}

} // namespace

TEST_CASE("S1591 build_composition_tree: REAL tree -> faithful per-node alpha (differs from live flat encode)")
{
    // REAL core tree: root(opacity 0.5) OWNS child(opacity 0.5). Each contributes an
    // OPAQUE full-buffer rect (they OVERLAP). WPF composites the node tree bottom-up:
    // child BLUE@0.5 over parent RED -> purple in the parent layer, then parent 0.5
    // fades it once => (128,0,128,128). The current LIVE flat encode folds the
    // ancestor product per-primitive (root 0.5, child 0.25) => a DIFFERENT result.
    vaml::UIElement root;
    (void)root.set_opacity(0.5);
    vaml::UIElement* child = root.create_child<vaml::UIElement>();
    (void)child->set_opacity(0.5);

    auto visualOf = [](const vaml::UIElement& e) -> ElementVisual {
        ElementVisual v;
        v.kind = MaterialKind::Solid;
        const bool isChild = (tree_depth(e) > 0);
        v.item = isChild
            ? solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f })  // blue
            : solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }); // red
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);

    // STRUCTURAL fidelity: per-node LOCAL alpha (0.5 AND 0.5), NOT folded (0.5/0.25).
    CHECK(tree.alpha == doctest::Approx(0.5));
    REQUIRE(tree.children.size() == 1u);
    CHECK(tree.children[0].alpha == doctest::Approx(0.5));
    REQUIRE(tree.items.size() == 1u);
    REQUIRE(tree.children[0].items.size() == 1u);

    CompositeBuffer faithful(10, 10);
    composite_tree(tree, faithful);
    CHECK(pixel_near(faithful.pixel(5, 5), 128, 0, 128, 128, 3));

    // The CURRENT LIVE encoder (flat, per-primitive ancestor fold) DIVERGES on overlap.
    std::vector<DrawItem> flat;
    encode_visual_tree(root, visualOf, flat);
    CompositeBuffer live(10, 10);
    composite_per_primitive(flat, 1.0, live); // the encoder already folded opacity in
    CHECK_FALSE(pixel_eq(faithful.pixel(5, 5), live.pixel(5, 5), 8));
}

TEST_CASE("S1591 build_composition_tree: recursion nests per-node alpha to arbitrary depth")
{
    // Three-level chain root(0.5)->mid(0.5)->leaf(0.5), all opaquely covering the
    // pixel. The builder must keep EVERY node at its OWN local 0.5 (structure, not
    // a folded product), and a nested tree over three layers is NOT the flat single
    // group of the same three primitives.
    vaml::UIElement root;
    (void)root.set_opacity(0.5);
    vaml::UIElement* mid = root.create_child<vaml::UIElement>();
    (void)mid->set_opacity(0.5);
    vaml::UIElement* leaf = mid->create_child<vaml::UIElement>();
    (void)leaf->set_opacity(0.5);

    auto visualOf = [](const vaml::UIElement& e) -> ElementVisual {
        ElementVisual v;
        v.kind = MaterialKind::Solid;
        const int d = tree_depth(e);
        const Color4 c = (d == 0) ? Color4{ 1.0f, 0.0f, 0.0f, 1.0f }   // red
                       : (d == 1) ? Color4{ 0.0f, 1.0f, 0.0f, 1.0f }   // green
                                  : Color4{ 0.0f, 0.0f, 1.0f, 1.0f };  // blue
        v.item = solid_rect(0.0f, 0.0f, 10.0f, 10.0f, c);
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);
    CHECK(tree.alpha == doctest::Approx(0.5));
    REQUIRE(tree.children.size() == 1u);
    CHECK(tree.children[0].alpha == doctest::Approx(0.5));
    REQUIRE(tree.children[0].children.size() == 1u);
    CHECK(tree.children[0].children[0].alpha == doctest::Approx(0.5)); // LEAF still local 0.5

    CompositeBuffer nested(10, 10);
    composite_tree(tree, nested);

    // Flat single group of all three primitives @0.5 is different (structure matters).
    std::vector<DrawItem> all = tree.items;
    all.insert(all.end(), tree.children[0].items.begin(), tree.children[0].items.end());
    all.insert(all.end(), tree.children[0].children[0].items.begin(),
               tree.children[0].children[0].items.end());
    CompositeBuffer flatgrp(10, 10);
    composite_group(all, 0.5, flatgrp);
    CHECK_FALSE(pixel_eq(nested.pixel(5, 5), flatgrp.pixel(5, 5), 8));
}

TEST_CASE("S1591 build_composition_tree: Hidden/Collapsed subtree is pruned (alpha 0, no content)")
{
    // A Collapsed root contributes nothing AND its subtree is invisible (WPF
    // ensureInvisible composes VisualOpacity=0 down, UIElement.cs:3023). The builder
    // must represent that as an alpha-0, content-less, child-less node.
    vaml::UIElement root;
    (void)root.set_visibility(vaml::Visibility::Collapsed);
    vaml::UIElement* child = root.create_child<vaml::UIElement>();
    (void)child->set_opacity(1.0);

    auto visualOf = [](const vaml::UIElement&) -> ElementVisual {
        ElementVisual v;
        v.kind = MaterialKind::Solid;
        v.item = solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 1.0f, 1.0f, 1.0f });
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);
    CHECK(tree.alpha == doctest::Approx(0.0));
    CHECK(tree.items.empty());
    CHECK(tree.children.empty());

    // And it contributes nothing to the composite.
    CompositeBuffer out(10, 10);
    composite_tree(tree, out);
    CHECK(out.pixel(5, 5).a == 0);
}

// ---------------------------------------------------------------------------
// Composition-node NODE PROPERTIES: SetTransform (Visual.cs:1396) + SetClip
// (Visual.cs:1520) applied to the WHOLE sub-tree. These are the DUCE.
// CompositionNode node properties WPF sets from the Visual register; they are
// NOT baked into each primitive (the per-leaf divergence: a leaf-baked transform
// never reaches descendants, so a transformed parent would not move its
// children). composite_tree composes SetTransform down and applies SetClip as a
// root-space scissor over the flattened sub-tree.
// ---------------------------------------------------------------------------

TEST_CASE("S1591 composition node: SetTransform moves the WHOLE sub-tree (children too)")
{
    // Parent (opacity 1) translates its sub-tree by +3x. Its OWN green rect is at
    // x∈[0,2); its CHILD's blue rect is at x∈[6,8). After the parent transform
    // BOTH must shift +3: green → x∈[3,5), blue → x∈[9,11).
    CompositeNode child;
    child.alpha = 1.0;
    child.items = { solid_rect(6.0f, 0.0f, 2.0f, 8.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) }; // blue

    CompositeNode parent;
    parent.alpha = 1.0;
    parent.transform = vaml::Matrix2D::translation(3.0f, 0.0f);
    parent.items = { solid_rect(0.0f, 0.0f, 2.0f, 8.0f, Color4{ 0.0f, 1.0f, 0.0f, 1.0f }) }; // green
    parent.children = { child };

    CompositeBuffer out(16, 8);
    composite_tree(parent, out);

    // Parent's own content moved: nothing at the ORIGINAL x∈[0,2), green at [3,5).
    CHECK(out.pixel(1, 4).a == 0);
    CHECK(pixel_near(out.pixel(4, 4), 0, 255, 0, 255, 2));   // green shifted
    // Gap between parent and child content.
    CHECK(out.pixel(7, 4).a == 0);
    // The CHILD moved too: nothing at its ORIGINAL x∈[6,8), blue at [9,11).
    CHECK(out.pixel(7, 4).a == 0);
    CHECK(pixel_near(out.pixel(10, 4), 0, 0, 255, 255, 2));  // child blue shifted by parent
}

TEST_CASE("S1591 composition node: SetClip clips the WHOLE sub-tree (children too)")
{
    // Parent clips its sub-tree to x∈[0,5). Its child draws a full-buffer blue
    // rect — the parent's clip must cull the child's content, not just the
    // parent's own (a node clip applies to the flattened sub-tree).
    CompositeNode child;
    child.alpha = 1.0;
    child.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) }; // blue full

    CompositeNode parent;
    parent.alpha = 1.0;
    parent.clipActive = true;
    parent.clipX = 0.0f; parent.clipY = 0.0f; parent.clipW = 5.0f; parent.clipH = 10.0f;
    parent.children = { child }; // no own content

    CompositeBuffer out(10, 10);
    composite_tree(parent, out);

    CHECK(pixel_near(out.pixel(2, 5), 0, 0, 255, 255, 2)); // inside clip -> child drawn
    CHECK(out.pixel(7, 5).a == 0);                          // outside clip -> child culled
}

TEST_CASE("S1591 composition node: transforms COMPOSE down multiple levels")
{
    // root T(+2) owns child T(+1) whose red rect is x∈[0,1). Composition maps it
    // to +3 (root 2 + child 1) — the SetTransform product down the tree.
    CompositeNode leaf;
    leaf.alpha = 1.0;
    leaf.transform = vaml::Matrix2D::translation(1.0f, 0.0f);
    leaf.items = { solid_rect(0.0f, 0.0f, 1.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }) }; // red

    CompositeNode root;
    root.alpha = 1.0;
    root.transform = vaml::Matrix2D::translation(2.0f, 0.0f);
    root.children = { leaf };

    CompositeBuffer out(10, 10);
    composite_tree(root, out);

    CHECK(out.pixel(2, 5).a == 0);                          // not at 0..2
    CHECK(pixel_near(out.pixel(3, 5), 255, 0, 0, 255, 2)); // at 2+1 = x∈[3,4)
    CHECK(out.pixel(4, 5).a == 0);
}

TEST_CASE("S1591 composition node: identity transform + no clip == plain rasterize (fast path)")
{
    // A node with the DEFAULT transform/clip must composite exactly like the
    // direct rasterizer — the added node properties are inert when unset.
    const std::vector<DrawItem> items = overlap_items();

    CompositeBuffer direct(10, 10);
    rasterize_items(items, direct);

    CompositeNode node;      // alpha 1.0, identity transform, no clip, no children
    node.items = items;
    CompositeBuffer tree(10, 10);
    composite_tree(node, tree);

    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            CHECK(pixel_eq(direct.pixel(x, y), tree.pixel(x, y), 1));
}

TEST_CASE("S1591 build_composition_tree: parent RenderTransform moves child nodes (SetTransform live)")
{
    // REAL core tree: root carries a TranslateTransform(+3,0) and owns a child
    // whose content is a blue rect at local x∈[0,2). build_composition_tree must
    // put the transform on the ROOT NODE (SetTransform), and composite_tree must
    // then move the CHILD's content to x∈[3,5) — proving the node transform
    // reaches descendants (leaf-baking never did).
    vaml::UIElement root;
    (void)root.set_render_transform(std::make_shared<vaml::TranslateTransform>(3.0f, 0.0f));
    (void)root.create_child<vaml::UIElement>();

    auto visualOf = [](const vaml::UIElement& e) -> ElementVisual {
        ElementVisual v;
        if (tree_depth(e) == 0)
            return v; // root contributes no content
        v.kind = MaterialKind::Solid;
        v.item = solid_rect(0.0f, 0.0f, 2.0f, 8.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }); // blue, local
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);
    // STRUCTURAL: the transform lives on the ROOT NODE, not baked into items.
    CHECK_FALSE(tree.transform.is_identity());
    REQUIRE(tree.children.size() == 1u);
    REQUIRE(tree.children[0].items.size() == 1u);
    CHECK(tree.children[0].items[0].model.is_identity()); // child item NOT pre-transformed

    CompositeBuffer out(10, 10);
    composite_tree(tree, out);
    CHECK(out.pixel(1, 4).a == 0);                          // original child x∈[0,2) empty now
    CHECK(pixel_near(out.pixel(4, 4), 0, 0, 255, 255, 2)); // moved to x∈[3,5)
}

// ---------------------------------------------------------------------------
// Composition-node NODE PROPERTIES: SetOffset (Visual.cs:1587) + SetScrollableAreaClip
// (Visual.cs:1555). SetOffset is a parent-space translation of the WHOLE sub-tree
// applied AFTER SetTransform (WPF TransformToOuterSpace); SetScrollableAreaClip is
// an outer/root-space hard scissor over the flattened sub-tree.
// ---------------------------------------------------------------------------

TEST_CASE("S1591 composition node: SetOffset translates the WHOLE sub-tree (children too)")
{
    // Parent (alpha 1) is translated by +3x via SetOffset. Its OWN green rect is at
    // x∈[0,2); its CHILD's blue rect at x∈[6,8). After the parent offset BOTH must
    // shift +3: green → x∈[3,5), blue → x∈[9,11).
    CompositeNode child;
    child.alpha = 1.0;
    child.items = { solid_rect(6.0f, 0.0f, 2.0f, 8.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) }; // blue

    CompositeNode parent;
    parent.alpha = 1.0;
    parent.offsetX = 3.0f;
    parent.offsetY = 0.0f;
    parent.items = { solid_rect(0.0f, 0.0f, 2.0f, 8.0f, Color4{ 0.0f, 1.0f, 0.0f, 1.0f }) }; // green
    parent.children = { child };

    CompositeBuffer out(16, 8);
    composite_tree(parent, out);

    CHECK(out.pixel(1, 4).a == 0);                          // parent original [0,2) empty
    CHECK(pixel_near(out.pixel(4, 4), 0, 255, 0, 255, 2));  // green shifted to [3,5)
    CHECK(out.pixel(7, 4).a == 0);                          // gap
    CHECK(pixel_near(out.pixel(10, 4), 0, 0, 255, 255, 2)); // child blue shifted to [9,11)
}

TEST_CASE("S1591 composition node: SetOffset composes down multiple levels")
{
    // root offset (+2) owns child offset (+1) whose red rect is x∈[0,1). The
    // compositions map it to +3 (root 2 + child 1) — the SetOffset chain.
    CompositeNode leaf;
    leaf.alpha = 1.0;
    leaf.offsetX = 1.0f;
    leaf.items = { solid_rect(0.0f, 0.0f, 1.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }) }; // red

    CompositeNode root;
    root.alpha = 1.0;
    root.offsetX = 2.0f;
    root.children = { leaf };

    CompositeBuffer out(10, 10);
    composite_tree(root, out);

    CHECK(out.pixel(2, 5).a == 0);                          // not at 0..2
    CHECK(pixel_near(out.pixel(3, 5), 255, 0, 0, 255, 2)); // at 2+1 = x∈[3,4)
    CHECK(out.pixel(4, 5).a == 0);
}

TEST_CASE("S1591 composition node: SetScrollableAreaClip clips the WHOLE sub-tree")
{
    // Parent's scroll clip to x∈[0,5); its child draws a full-buffer blue rect — the
    // scroll clip culls the child's content outside the region.
    CompositeNode child;
    child.alpha = 1.0;
    child.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) }; // blue

    CompositeNode parent;
    parent.alpha = 1.0;
    parent.scrollClipActive = true;
    parent.scX = 0.0f; parent.scY = 0.0f; parent.scW = 5.0f; parent.scH = 10.0f;
    parent.children = { child }; // no own content

    CompositeBuffer out(10, 10);
    composite_tree(parent, out);

    CHECK(pixel_near(out.pixel(2, 5), 0, 0, 255, 255, 2)); // inside scroll clip -> drawn
    CHECK(out.pixel(7, 5).a == 0);                          // outside scroll clip -> culled
}

TEST_CASE("S1591 composition node: identity offset + no scroll clip == plain rasterize (inert)")
{
    const std::vector<DrawItem> items = overlap_items();

    CompositeBuffer direct(10, 10);
    rasterize_items(items, direct);

    CompositeNode node;      // alpha 1, offset 0, no scroll clip, no children
    node.items = items;
    CompositeBuffer tree(10, 10);
    composite_tree(node, tree);

    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            CHECK(pixel_eq(direct.pixel(x, y), tree.pixel(x, y), 1));
}

TEST_CASE("S1591 build_composition_tree: SetOffset is parent-relative and reconstructs world position")
{
    // REAL arranged tree: root anchored at (2,0), child anchored at (5,0). The
    // child draws a blue rect at its WORLD ink box {5,0,3,6}. build_composition_tree
    // must (a) store the content LOCAL (anchored at 0) and (b) set node.offset to
    // the PARENT-RELATIVE anchor (child 3 = 5 − 2; root 2 = 2 − 0). composite_tree
    // must then reconstruct the WORLD position: blue at x∈[5,8).
    vaml::UIElement root;
    root.Arrange(vaml::Rect{ 2.0f, 0.0f, 6.0f, 6.0f }); // layout offset (2,0)
    vaml::UIElement* child = root.create_child<vaml::UIElement>();
    child->Arrange(vaml::Rect{ 5.0f, 0.0f, 3.0f, 6.0f }); // layout offset (5,0)

    auto visualOf = [](const vaml::UIElement& e) -> ElementVisual {
        ElementVisual v;
        if (tree_depth(e) == 0)
            return v; // root contributes no content
        v.kind = MaterialKind::Solid;
        // WORLD (arrange) space box = the child's ink.
        v.item = solid_rect(5.0f, 0.0f, 3.0f, 6.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }); // blue
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);
    // STRUCTURAL: parent-relative offsets; content LOCALIZED to the element origin.
    CHECK(tree.offsetX == doctest::Approx(2.0f));   // root: 2 − 0
    CHECK(tree.offsetY == doctest::Approx(0.0f));
    REQUIRE(tree.children.size() == 1u);
    CHECK(tree.children[0].offsetX == doctest::Approx(3.0f)); // child: 5 − 2
    REQUIRE(tree.children[0].items.size() == 1u);
    CHECK(tree.children[0].items[0].x == doctest::Approx(0.0f)); // localized (5 − 5)
    CHECK(tree.children[0].items[0].w == doctest::Approx(3.0f));

    CompositeBuffer out(10, 10);
    composite_tree(tree, out);
    CHECK(out.pixel(4, 3).a == 0);                          // before the anchor
    CHECK(pixel_near(out.pixel(6, 3), 0, 0, 255, 255, 2)); // world x∈[5,8)
    CHECK(out.pixel(9, 3).a == 0);                          // past the box
}

// ---------------------------------------------------------------------------
// Remaining DUCE.CompositionNode NODE PROPERTIES (Visual.cs): SetAlphaMask
// (:1353), SetCacheMode (:1477), SetRenderOptions (:1697 — EdgeMode aliasing),
// SetGuidelineCollection (:1622), SetEffect (:1438). Each applies to the WHOLE
// flattened sub-tree ONCE (or, for the raster hints, shapes the sub-tree raster).
// ---------------------------------------------------------------------------

namespace {
// A third-party UIElement subclass that exposes the protected Visual register
// setters — the faithful extensibility seam (the plan's "third-party UIElement
// subclass" test). Lets the bridge prove build_composition_tree CONSUMES the
// register (composition_values) for the remaining node properties.
struct RegisterElem : vaml::UIElement
{
    using vaml::Visual::SetVisualOpacityMask;
    using vaml::Visual::SetVisualXSnappingGuidelines;
    using vaml::Visual::SetVisualEdgeMode;
    using vaml::Visual::SetVisualEffect;
};
} // namespace

TEST_CASE("S1591 composition node: SetAlphaMask modulates the WHOLE flattened sub-tree")
{
    // A node whose content is an opaque red rect + a child opaque blue rect, with
    // a uniform 0.5 opacity mask: BOTH (content AND child) fade to alpha 0.5 — the
    // mask applies to the flattened sub-tree once (content first, then child).
    CompositeNode child;
    child.alpha = 1.0;
    child.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) }; // blue

    CompositeNode parent;
    parent.alpha = 1.0;
    parent.alphaMaskActive = true;
    parent.alphaMaskCoverage = 0.5f;
    parent.items = { solid_rect(0.0f, 0.0f, 5.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }) }; // red left
    parent.children = { child };

    CompositeBuffer out(10, 10);
    composite_tree(parent, out);
    // Child covers the right; both halves fade by the mask.
    CHECK(near8(out.pixel(2, 5).a, 128, 3));   // own content masked
    CHECK(near8(out.pixel(8, 5).a, 128, 3));   // child content masked too
    CHECK(pixel_near(out.pixel(8, 5), 0, 0, 255, 128, 3));
}

TEST_CASE("S1591 composition node: SetCacheMode is pixel-identical (raster-cache hint)")
{
    // CacheMode is a rasterization CACHE hint — it changes memory/bandwidth, never
    // the rendered pixels. With/without must be bit-identical (the faithful
    // behaviour of carrying the node property).
    const std::vector<DrawItem> items = overlap_items();

    CompositeNode plain;
    plain.alpha = 0.5;
    plain.items = items;
    CompositeBuffer a(10, 10);
    composite_tree(plain, a);

    CompositeNode cached = plain;
    cached.cacheModeActive = true;
    CompositeBuffer b(10, 10);
    composite_tree(cached, b);

    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            CHECK(pixel_eq(a.pixel(x, y), b.pixel(x, y), 0));
}

TEST_CASE("S1591 composition node: SetRenderOptions EdgeMode::Aliased disables anti-aliasing")
{
    // A rect whose left edge is at x=2.4: smooth coverage makes pixel 2 partial
    // (~0.6 alpha); EdgeMode::Aliased thresholds it to full (255). The node-level
    // render option shapes the raster of the sub-tree.
    DrawItem item = solid_rect(2.4f, 0.0f, 5.4f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f });

    CompositeNode smooth;
    smooth.alpha = 1.0;
    smooth.items = { item };
    CompositeBuffer s(10, 10);
    composite_tree(smooth, s);

    CompositeNode aliased = smooth;
    aliased.edgeModeAliased = true;
    CompositeBuffer al(10, 10);
    composite_tree(aliased, al);

    CHECK(near8(s.pixel(2, 5).a, 153, 6));   // ~0.6 coverage (anti-aliased edge)
    CHECK(near8(al.pixel(2, 5).a, 255, 2));  // Aliased -> full pixel
    CHECK_FALSE(pixel_eq(s.pixel(2, 5), al.pixel(2, 5), 10));
}

TEST_CASE("S1591 composition node: SetGuidelineCollection snaps content edges to guidelines")
{
    // A rect whose left edge is at x=4.7 with an X guideline at 5.0: the edge snaps
    // to 5.0 (within half a pixel) -> pixel 4 is no longer partially covered.
    DrawItem item = solid_rect(4.7f, 0.0f, 5.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f });

    CompositeNode unsnapped;
    unsnapped.alpha = 1.0;
    unsnapped.items = { item };
    CompositeBuffer u(10, 10);
    composite_tree(unsnapped, u);

    CompositeNode snapped = unsnapped;
    snapped.guidelinesX = { 5.0 };
    CompositeBuffer sn(10, 10);
    composite_tree(snapped, sn);

    CHECK(u.pixel(4, 5).a > 0);              // unsnapped: partial coverage in pixel 4
    CHECK(near8(u.pixel(4, 5).a, 77, 8));    // ~0.3 coverage (4.7 → 5.0)
    CHECK(sn.pixel(4, 5).a == 0);            // snapped to 5.0: pixel 4 empty
    CHECK(near8(sn.pixel(5, 5).a, 255, 2));  // crisp from x=5
}

TEST_CASE("S1591 composition node: SetEffect casts a shadow of the WHOLE sub-tree (children too)")
{
    // A node with NO own content, a DropShadow node effect, and a CHILD whose content
    // is a red rect at x∈[0,4). The node effect must shadow the FLATTENED sub-tree —
    // so the CHILD's rect casts a shadow (a per-element content shadow never could,
    // the parent has no content). The node effect reaches descendants.
    CompositeNode child;
    child.alpha = 1.0;
    child.items = { solid_rect(0.0f, 0.0f, 4.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }) }; // red [0,4)

    CompositeNode parent;
    parent.alpha = 1.0;
    parent.effectActive = true;
    parent.effectKind = 1;          // DropShadow
    parent.eDx = 3.0f; parent.eDy = 0.0f;
    parent.eR = 0.0f; parent.eG = 0.0f; parent.eB = 0.0f; parent.eA = 1.0f; // opaque black
    parent.children = { child };

    CompositeBuffer out(12, 10);
    composite_tree(parent, out);
    // Child content (red) at x∈[0,4).
    CHECK(pixel_near(out.pixel(1, 5), 255, 0, 0, 255, 2));
    // The CHILD's shadow (black), shifted +3: x∈[3,7) outside the child -> dark at x=5.
    CHECK(pixel_near(out.pixel(5, 5), 0, 0, 0, 255, 2));

    // Control: WITHOUT the effect the shadow region is empty (alpha 0).
    CompositeNode noFx;
    noFx.alpha = 1.0;
    noFx.children = { child };
    CompositeBuffer none(12, 10);
    composite_tree(noFx, none);
    CHECK(none.pixel(5, 5).a == 0);
}

TEST_CASE("S1591 build_composition_tree: register SetAlphaMask + SetEffect consumed (real tree)")
{
    // REAL tree: a root carrying a VisualOpacityMask (0.5) and a DropShadow effect,
    // owning a child whose content is an opaque red rect. build_composition_tree must
    // CONSUME composition_values(): node.alphaMaskActive/coverage + node.effect* —
    // proving the register is not write-only for these node properties.
    RegisterElem root;

    auto mask = std::make_shared<vaml::SolidColorBrush>();
    (void)mask->set_color(vaml::Color{ 0, 0, 0, 128 });
    root.SetVisualOpacityMask(mask);

    auto shadow = std::make_shared<vaml::DropShadowEffect>();
    (void)shadow->set_direction(0.0);
    (void)shadow->set_shadow_depth(4.0);
    root.SetVisualEffect(shadow);

    (void)root.create_child<vaml::UIElement>();

    auto visualOf = [](const vaml::UIElement& e) -> ElementVisual {
        ElementVisual v;
        if (tree_depth(e) == 0)
            return v; // root contributes no content
        v.kind = MaterialKind::Solid;
        v.item = solid_rect(0.0f, 0.0f, 4.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }); // red
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);
    // The register flows into the node properties (composition_values consumed).
    CHECK(tree.alphaMaskActive);
    CHECK(tree.alphaMaskCoverage == doctest::Approx(128.0f / 255.0f).epsilon(0.01));
    CHECK(tree.effectActive);
    CHECK(tree.effectKind == 1);            // DropShadow
    CHECK(tree.eA == doctest::Approx(1.0f)); // opaque black tint (default color/opacity)

    // And it composites without crashing, with the mask fading the child content.
    CompositeBuffer out(12, 10);
    composite_tree(tree, out);
    CHECK(out.pixel(1, 5).a > 0);
    CHECK(out.pixel(1, 5).a < 200); // mask dims even the opaque child content
}

// ---------------------------------------------------------------------------
// S1591 (item D) — REAL ELLIPSE rasterization. An `ellipse_item` fills a TRUE
// ellipse inscribed in its AABB, NOT the bounding box. The reference compositor
// (blend_item / blend_item_ex) rasterizes the analytic ellipse; the LIVE GPU quad
// path renders the AABB (S482 fallback). This proves the reference fits the authored
// ellipse geometry (an Ellipse control must NOT render as a filled rectangle).
// ---------------------------------------------------------------------------
TEST_CASE("S1591 item D: an ellipse_item rasters a TRUE ellipse, not its bounding box")
{
    // A 10x10 ellipse centred at (5,5). Its AABB is the whole 10x10 buffer.
    const DrawItem ell = ellipse_item(5.0f, 5.0f, 5.0f, 5.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f });
    CompositeBuffer eb(10, 10);
    rasterize_items({ ell }, eb);

    // The centre is covered; a CORNER (outside the inscribed ellipse) is empty.
    CHECK(near8(eb.pixel(5, 5).a, 255, 3));
    CHECK(eb.pixel(0, 0).a == 0);
    CHECK(eb.pixel(9, 0).a == 0);
    CHECK(eb.pixel(0, 9).a == 0);
    // A point on the major axis interior (near the horizontal extreme) is covered.
    CHECK(eb.pixel(8, 5).a > 0);

    // A solid_rect over the SAME AABB DOES fill the corner — the ellipse is genuinely
    // different (the gross "ellipse renders as a box" divergence is NOT reproduced).
    CompositeBuffer rb(10, 10);
    rasterize_items({ solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }) }, rb);
    CHECK(near8(rb.pixel(0, 0).a, 255, 2));
    CHECK_FALSE(pixel_eq(eb.pixel(0, 0), rb.pixel(0, 0), 8));
}

TEST_CASE("S1591 item D: an ellipse_item composites faithfully through a group (tree path)")
{
    // The ellipse item rasterizes the SAME shape through composite_tree (blend_item_ex)
    // as through the flat rasterizer: corners empty, centre covered, group alpha once.
    CompositeNode node;
    node.alpha = 0.5;
    node.items = { ellipse_item(5.0f, 5.0f, 5.0f, 5.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) };

    CompositeBuffer out(10, 10);
    composite_tree(node, out);
    CHECK(near8(out.pixel(5, 5).a, 128, 3));   // centre, group alpha applied once
    CHECK(out.pixel(0, 0).a == 0);             // corner outside the ellipse -> empty
}

// ---------------------------------------------------------------------------
// S1591 (item D) — TRUE line (shape==2) + triangle (shape==3) rasterization.
// A stroked LineGeometry/PathGeometry is a capsule (not its bounding box) and a
// filled path lowers to TRUE triangles (not the AABB). The reference compositor
// rasters both exactly; the LIVE GPU quad path draws the AABB (S482 fallback).
// ---------------------------------------------------------------------------
TEST_CASE("S1591 item D: a line_item rasters a TRUE capsule, not its bounding box")
{
    // A diagonal segment (1,1)->(9,9), half-thickness 1. The AABB is the whole
    // 10x10 buffer, but the capsule covers only pixels near the diagonal.
    const DrawItem ln = line_item(1.0f, 1.0f, 9.0f, 9.0f, 1.0f,
                                  Color4{ 1.0f, 0.0f, 0.0f, 1.0f });
    CompositeBuffer b(10, 10);
    rasterize_items({ ln }, b);

    CHECK(near8(b.pixel(5, 5).a, 255, 3));     // on the diagonal -> covered
    CHECK(b.pixel(0, 9).a == 0);               // far off-diagonal corner -> empty
    CHECK(b.pixel(9, 0).a == 0);

    // A solid_rect over the SAME AABB fills the off-diagonal corner -> the capsule
    // is genuinely different (the "line renders as a box" divergence is gone).
    CompositeBuffer rb(10, 10);
    rasterize_items({ solid_rect(0.0f, 0.0f, 10.0f, 10.0f,
                                 Color4{ 1.0f, 0.0f, 0.0f, 1.0f }) }, rb);
    CHECK(near8(rb.pixel(0, 9).a, 255, 2));
}

TEST_CASE("S1591 item D: a triangle_item rasters a TRUE triangle, not its AABB")
{
    // Right triangle (1,1),(9,1),(1,9): the AABB is ~{1,1,9,9}, but the far corner
    // (8,8) is OUTSIDE the hypotenuse (x+y>10) and must be empty.
    const DrawItem tri = triangle_item(1.0f, 1.0f, 9.0f, 1.0f, 1.0f, 9.0f,
                                       Color4{ 0.0f, 0.0f, 1.0f, 1.0f });
    CompositeBuffer b(10, 10);
    rasterize_items({ tri }, b);

    CHECK(near8(b.pixel(2, 2).a, 255, 3));     // inside the triangle (x+y < 10)
    CHECK(b.pixel(8, 8).a == 0);               // outside the hypotenuse -> empty

    // Same AABB filled as a box DOES cover (8,8) -> the triangle is genuinely different.
    CompositeBuffer rb(10, 10);
    rasterize_items({ solid_rect(1.0f, 1.0f, 8.0f, 8.0f,
                                 Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) }, rb);
    CHECK(near8(rb.pixel(8, 8).a, 255, 2));
}

TEST_CASE("S1591 item D: triangle + line rasters faithfully through the group tree")
{
    CompositeNode node;
    node.alpha = 0.5;
    node.items = {
        triangle_item(1.0f, 1.0f, 9.0f, 1.0f, 1.0f, 9.0f, Color4{ 0.0f, 1.0f, 0.0f, 1.0f }),
        line_item(0.0f, 9.0f, 9.0f, 9.0f, 1.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }),
    };
    CompositeBuffer out(10, 10);
    composite_tree(node, out);

    // Triangle interior covered at half alpha once; a point outside the
    // hypotenuse AND away from the bottom capsule line stays empty.
    CHECK(near8(out.pixel(2, 2).a, 128, 4));
    CHECK(out.pixel(8, 3).a == 0);
    // The bottom capsule line is covered near y=9.
    CHECK(out.pixel(4, 9).a > 0);
}

// ---------------------------------------------------------------------------
// S1591 (item D) — BORDER RING rasterization. A Border / Rectangle /
// RoundedRectangle STROKE is a RING (the thickness band between the outer and
// inset rounded boxes), NOT a filled rectangle. WPF inks only the stated band,
// leaving the element's fill visible in the interior; the reference compositor
// previously filled the whole box (hiding the fill / inverting the border). These
// prove the ring honours thickness01 + radius01.
// ---------------------------------------------------------------------------
TEST_CASE("S1591 item D: a border_rect rasters a true RING, not a filled box")
{
    // A 10x10 border, thickness = 2px (thickness01 = 2/10 = 0.2), square corners
    // (radius01 = 0). Only the 2px outer band inks; the interior stays empty.
    const DrawItem bd = border_rect(0.0f, 0.0f, 10.0f, 10.0f,
                                    Color4{ 0.0f, 0.0f, 0.0f, 1.0f }, 0.2f, 0.0f, 0.0f);
    CompositeBuffer b(10, 10);
    rasterize_items({ bd }, b);

    CHECK(near8(b.pixel(0, 5).a, 255, 3));   // left band -> inked
    CHECK(near8(b.pixel(5, 0).a, 255, 3));   // top band -> inked
    CHECK(near8(b.pixel(9, 5).a, 255, 3));   // right band -> inked
    CHECK(near8(b.pixel(5, 9).a, 255, 3));   // bottom band -> inked
    CHECK(b.pixel(5, 5).a == 0);             // interior hole -> empty (NOT a box)

    // A solid_rect over the SAME box fills the centre -> the ring is genuinely
    // different (the "border renders as a filled box" divergence is gone).
    CompositeBuffer rb(10, 10);
    rasterize_items({ solid_rect(0.0f, 0.0f, 10.0f, 10.0f,
                                 Color4{ 0.0f, 0.0f, 0.0f, 1.0f }) }, rb);
    CHECK(near8(rb.pixel(5, 5).a, 255, 2));
}

TEST_CASE("S1591 item D: a rounded border_rect cuts its corners (radius01)")
{
    // Same 10x10 border/thickness, but corner radius = 2.5px (radius01 = 0.5). The
    // extreme corner pixel is now (mostly) OUTSIDE the rounding arc, so it inks far
    // less than a square-corner ring at the same spot; the edge mid stays inked.
    const DrawItem square = border_rect(0.0f, 0.0f, 10.0f, 10.0f,
                                        Color4{ 0.0f, 0.0f, 0.0f, 1.0f }, 0.2f, 0.0f, 0.0f);
    const DrawItem round  = border_rect(0.0f, 0.0f, 10.0f, 10.0f,
                                        Color4{ 0.0f, 0.0f, 0.0f, 1.0f }, 0.2f, 0.5f, 0.0f);
    CompositeBuffer sb(10, 10);
    rasterize_items({ square }, sb);
    CompositeBuffer ro(10, 10);
    rasterize_items({ round }, ro);

    CHECK(near8(sb.pixel(0, 0).a, 255, 3));   // square ring -> corner fully inked
    CHECK(ro.pixel(0, 0).a < 100);            // rounded -> corner cut
    CHECK(ro.pixel(0, 5).a > 200);            // edge mid still inked
    CHECK(ro.pixel(5, 5).a == 0);             // interior still empty
}

TEST_CASE("S1591 item D: a border_rect rasters its ring through the group tree")
{
    // The tree path (blend_item_ex) rasters the same ring: a solid fill UNDER a
    // border stroke shows the fill in the interior, the border band on the edge.
    CompositeNode node;
    node.alpha = 1.0;
    node.items = {
        solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 1.0f, 0.0f, 1.0f }), // green fill
        border_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f },
                    0.2f, 0.0f, 0.0f),                                          // red border
    };
    CompositeBuffer out(10, 10);
    composite_tree(node, out);

    CHECK(pixel_near(out.pixel(5, 5), 0, 255, 0, 255, 3)); // interior shows the green fill
    CHECK(pixel_near(out.pixel(0, 5), 255, 0, 0, 255, 3)); // edge shows the red border band
}

TEST_CASE("S1591 item D: a rounded_rect FILL rasters a rounded region, not its AABB")
{
    // WPF DrawRoundedRectangle(brush,...) FILLS a rounded region (a Border /
    // Rectangle background with CornerRadius>0). radius01 = 1.0 -> full round
    // (radius = 0.5*min edge): the extreme corner is OUTSIDE the rounding and
    // stays empty, while the centre fills — unlike a plain solid_rect of the SAME
    // box, whose corner inks fully.
    const DrawItem rounded = rounded_rect_item(0.0f, 0.0f, 10.0f, 10.0f, 1.0f,
                                               Color4{ 0.0f, 0.0f, 0.0f, 1.0f });
    CompositeBuffer rr(10, 10);
    rasterize_items({ rounded }, rr);
    CHECK(rr.pixel(0, 0).a == 0);             // rounded corner -> empty
    CHECK(near8(rr.pixel(5, 5).a, 255, 2));   // centre -> filled

    // The SAME box as a square solid_rect inks the corner -- the fill is genuinely
    // rounded (the "DrawRoundedRectangle fills a square" divergence is gone).
    CompositeBuffer sq(10, 10);
    rasterize_items({ solid_rect(0.0f, 0.0f, 10.0f, 10.0f,
                                 Color4{ 0.0f, 0.0f, 0.0f, 1.0f }) }, sq);
    CHECK(near8(sq.pixel(0, 0).a, 255, 2));

    // A rounded FILL through the composition-node tree obeys the same rule.
    CompositeNode node;
    node.alpha = 1.0;
    node.items = { rounded_rect_item(0.0f, 0.0f, 10.0f, 10.0f, 1.0f,
                                     Color4{ 0.0f, 0.0f, 0.0f, 1.0f }) };
    CompositeBuffer tree(10, 10);
    composite_tree(node, tree);
    CHECK(tree.pixel(0, 0).a == 0);
    CHECK(near8(tree.pixel(5, 5).a, 255, 2));
}

// ---------------------------------------------------------------------------
// S1591 (item 1.5) — CLIP-REGION RASTER. WPF `Clip` is a Geometry, not merely
// its bounding rectangle. An EllipseGeometry Clip must mask content to the true
// ellipse (corners of the AABB cut), not fill the AABB. This closes the third
// live extent's render-path + reference-authority half (the device stencil mask
// is the S482/S483 raster; the reference is the semantic it must reproduce).
// ---------------------------------------------------------------------------

TEST_CASE("S1591 item 1.5: an ELLIPSE clip masks a filled rect to the ellipse, not its AABB")
{
    // A red rect fills the whole buffer, but Clip is an ellipse inscribed in
    // [0,10)x[0,10) (center (5,5), radii (5,5)). The AABB corners lie OUTSIDE the
    // ellipse but INSIDE the bounding rect — they must be cut (true region clip).
    DrawItem item = solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f });
    item.clipActive = true;
    item.clipX = 0.0f; item.clipY = 0.0f; item.clipW = 10.0f; item.clipH = 10.0f;
    item.clipShape = 1;
    item.clipG0 = 5.0f; item.clipG1 = 5.0f; item.clipG2 = 5.0f; item.clipG3 = 5.0f;

    CompositeBuffer out(10, 10);
    rasterize_items({ item }, out);

    CHECK(near8(out.pixel(5, 5).a, 255, 2));  // ellipse center -> filled
    CHECK(out.pixel(0, 0).a == 0);            // AABB corner outside ellipse -> cut
    CHECK(out.pixel(9, 9).a == 0);            // opposite corner -> cut
    CHECK(out.pixel(5, 1).a > 0);             // top mid inside ellipse -> filled
}

TEST_CASE("S1591 item 1.5: composition node ellipse SetClip masks the sub-tree to the region")
{
    // A node whose SetClip is an ELLIPSE region: its full-buffer content must be
    // masked to the ellipse (corners cut), the faithful `CompositionNode.SetClip`
    // GEOMETRY region — not its AABB scissor.
    CompositeNode node;
    node.alpha = 1.0;
    node.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) };
    node.clipActive = true;
    node.clipX = 0.0f; node.clipY = 0.0f; node.clipW = 10.0f; node.clipH = 10.0f;
    node.clipShape = 1;
    node.clipGx = 5.0f; node.clipGy = 5.0f; node.clipGrx = 5.0f; node.clipGry = 5.0f;

    CompositeBuffer out(10, 10);
    composite_tree(node, out);

    CHECK(near8(out.pixel(5, 5).a, 255, 2)); // center filled
    CHECK(out.pixel(0, 0).a == 0);           // corner cut by the ellipse region
    CHECK(out.pixel(5, 1).a > 0);            // top mid inside ellipse
}

TEST_CASE("S1591 item 1.5: build_composition_tree carries an EllipseGeometry Clip as a REGION")
{
    // The encoder resolves an EllipseGeometry Clip into the node's TRUE region
    // (center + radii), not just its bounds — gate-4-clean geometry_kind dispatch.
    vaml::UIElement root;
    auto eg = std::make_shared<vaml::EllipseGeometry>();
    (void)eg->set_center(vaml::Point{ 5.0f, 5.0f });
    (void)eg->set_radius_x(5.0);
    (void)eg->set_radius_y(5.0);
    (void)root.set_clip(eg);

    auto visualOf = [](const vaml::UIElement&) -> ElementVisual {
        ElementVisual v;
        v.kind = MaterialKind::Solid;
        v.item = solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f });
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);
    CHECK(tree.clipActive);
    CHECK(tree.clipShape == 1);
    CHECK(tree.clipGx == doctest::Approx(5.0f));
    CHECK(tree.clipGy == doctest::Approx(5.0f));
    CHECK(tree.clipGrx == doctest::Approx(5.0f));
    CHECK(tree.clipGry == doctest::Approx(5.0f));
}

// ---------------------------------------------------------------------------
// S1591 (Stage 3.7) — PER-PUSH GROUP CONTENT through the real composition tree.
// An element whose `ElementVisual.content` carries a PushOpacity group (the
// DrawingContextVk faithful content model) must be composited as ordered child
// runs — the group alpha applied ONCE (no per-primitive double-darkening). This
// proves the gather wiring (gather_local_items consuming ElementVisual.content)
// used by the window/offscreen composite authority.
// ---------------------------------------------------------------------------
TEST_CASE("S1591 build_composition_tree: ElementVisual per-push group content -> child runs (group once)")
{
    vaml::UIElement root;   // single element contributing the group content

    auto visualOf = [](const vaml::UIElement&) -> ElementVisual {
        ElementVisual v;
        v.kind = MaterialKind::Solid;
        v.item = solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }); // flat (unused)
        // Faithful content: a 0.5 PushOpacity group holding two OVERLAPPING rects.
        CompositeNode leaf;
        leaf.alpha = 1.0;
        leaf.items = {
            solid_rect(0.0f, 0.0f, 5.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }), // red
            solid_rect(3.0f, 0.0f, 7.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }), // blue
        };
        CompositeNode group;
        group.alpha = 0.5;
        group.children = { leaf };
        CompositeNode contentRoot;
        contentRoot.alpha = 1.0;
        contentRoot.children = { group };
        v.content = std::make_shared<const CompositeNode>(std::move(contentRoot));
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);
    // The element node has NO flat items; its content runs are child nodes.
    CHECK(tree.items.empty());
    REQUIRE(!tree.children.empty());

    CompositeBuffer out(10, 10);
    composite_tree(tree, out);
    // Overlap pixel (x in [3,5)): group flattens (blue over red) THEN 0.5 ONCE
    // -> pure blue at alpha 0.5, NOT the double-darkened per-primitive blend.
    const Rgba8 o = out.pixel(4, 5);
    CHECK(near8(o.b, 255));
    CHECK(near8(o.r, 0));
    CHECK(near8(o.a, 128));
}

// ---------------------------------------------------------------------------
// S1591 (S482b) — ARBITRARY PATH CLIP. WPF `Clip` is ANY Geometry; a triangular
// (or arbitrary path) Clip must clip content to its TRUE region, NOT its AABB.
// This closes the last open vector-raster sub-gap on the reference/composite
// authority (the live GPU stencil is the S482/S483 raster the reference specifies).
// ---------------------------------------------------------------------------

TEST_CASE("S1591 S482b: a TRIANGULAR path clip masks a filled rect to the triangle, not its AABB")
{
    // A red rect fills the whole buffer, but Clip is a right triangle (0,0)-(10,0)
    // -(0,10). The AABB is the whole buffer, but the far half (x+y>10) is OUTSIDE
    // the triangle and must be cut — a true region clip, not the bounding box.
    CompositeNode node;
    node.alpha = 1.0;
    node.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f }) };
    node.clipActive = true;
    node.clipX = 0.0f; node.clipY = 0.0f; node.clipW = 10.0f; node.clipH = 10.0f;
    node.clipShape = 2;
    node.clipPathActive = true;
    node.clipPathNonzero = false;  // EvenOdd
    node.clipPathContours = { { { 0.0f, 0.0f }, { 10.0f, 0.0f }, { 0.0f, 10.0f } } };

    CompositeBuffer out(10, 10);
    composite_tree(node, out);

    CHECK(near8(out.pixel(1, 1).a, 255, 2));  // inside the triangle (x+y<10) -> filled
    CHECK(near8(out.pixel(2, 3).a, 255, 2));  // inside (5<10)
    CHECK(out.pixel(8, 8).a == 0);            // outside the hypotenuse (16>10) -> cut
    CHECK(out.pixel(7, 6).a == 0);            // outside (13>10) -> cut

    // A plain rectangular clip over the SAME AABB would fill (8,8) — proving the
    // path region is genuinely honored (not the AABB scissor).
    CompositeNode rect = node;
    rect.clipShape = 0;
    rect.clipPathActive = false;
    rect.clipPathContours.clear();
    CompositeBuffer rout(10, 10);
    composite_tree(rect, rout);
    CHECK(near8(rout.pixel(8, 8).a, 255, 2));
}

TEST_CASE("S1591 S482b: a Nonzero path clip punches a hole (inner contour) while the ring fills")
{
    // Outer square (0,0)-(10,10) + inner square (3,3)-(7,7). Nonzero with the inner
    // contour wound OPPOSITE the outer leaves a hole in the middle; a point in the
    // ring fills, the centre is cut. (EvenOdd would also punch it; Nonzero verifies
    // the winding path.)
    CompositeNode node;
    node.alpha = 1.0;
    node.items = { solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 0.0f, 0.0f, 1.0f, 1.0f }) };
    node.clipActive = true;
    node.clipX = 0.0f; node.clipY = 0.0f; node.clipW = 10.0f; node.clipH = 10.0f;
    node.clipShape = 2;
    node.clipPathActive = true;
    node.clipPathNonzero = true;
    // Outer CCW, inner CW (opposite winding) -> inner punches a hole under Nonzero.
    node.clipPathContours = {
        { { 0.0f, 0.0f }, { 10.0f, 0.0f }, { 10.0f, 10.0f }, { 0.0f, 10.0f } },  // outer CCW
        { { 3.0f, 3.0f }, { 3.0f, 7.0f }, { 7.0f, 7.0f }, { 7.0f, 3.0f } },      // inner CW
    };

    CompositeBuffer out(10, 10);
    composite_tree(node, out);

    CHECK(near8(out.pixel(1, 5).a, 255, 2));  // ring -> filled
    CHECK(out.pixel(5, 5).a == 0);            // hole -> cut
}

TEST_CASE("S1591 S482b: build_composition_tree carries a PathGeometry Clip as contour REGION")
{
    // REAL element whose Clip is a PathGeometry triangle; the encoder flattens it
    // into node.clipPathContours + fill rule (RTTI-free geometry_kind dispatch).
    vaml::UIElement root;
    auto pg = std::make_shared<vaml::PathGeometry>();
    (void)pg->set_figures("M0,0 L10,0 L0,10 Z");
    (void)pg->set_fill_rule(0);   // EvenOdd
    (void)root.set_clip(pg);

    auto visualOf = [](const vaml::UIElement&) -> ElementVisual {
        ElementVisual v;
        v.kind = MaterialKind::Solid;
        v.item = solid_rect(0.0f, 0.0f, 10.0f, 10.0f, Color4{ 1.0f, 0.0f, 0.0f, 1.0f });
        return v;
    };

    const CompositeNode tree = build_composition_tree(root, visualOf);
    CHECK(tree.clipActive);
    CHECK(tree.clipShape == 2);
    CHECK(tree.clipPathActive);
    REQUIRE(!tree.clipPathContours.empty());

    CompositeBuffer out(10, 10);
    composite_tree(tree, out);
    CHECK(near8(out.pixel(1, 1).a, 255, 2));  // inside triangle
    CHECK(out.pixel(8, 8).a == 0);            // outside hypotenuse -> cut
}


 
