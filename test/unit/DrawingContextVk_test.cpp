// DrawingContextVk_test.cpp — S1591 / D7: the concrete DrawingContext sink +
// the render-cycle driver seam.
//
// Proves, headlessly (both CI lanes):
//   * the abstract `vaml::DrawingContext` surface is satisfied by a concrete
//     sink that records the WPF-faithful Draw*/Push*/Pop calls into one
//     `DrawItem` stream (0 DIVERGED: fill -> SolidRect, stroke -> BorderRect);
//   * the Push*/Pop composition state folds into each recorded item — group
//     opacity into alpha, PushTransform into the item Model, PushClip into the
//     item scissor (the §3b/§5 group-composition contract);
//   * a THIRD-PARTY `UIElement` subclass overriding the protected `OnRender`
//     draws through the DrawingContext with NO type id, NO classifier, NO
//     dynamic_cast/typeid on the draw path (the §8 extensibility proof — the
//     SINGLE render authority: DrawingContext + UIElement::OnRender);
//   * the base `UIElement::OnRender` body `{ }` records nothing.

#include <vaml/vulkan/ui/DrawingContextVk.h>
#include <vaml/vulkan/ui/UiScene.h>
#include <vaml/vulkan/ui/GroupComposite.h>   // S1591 Stage 3.7 — CompositeNode / composite_tree proof

#include <vaml/core/UIElement.h>
#include <vaml/core/Brush.h>
#include <vaml/core/VectorDrawing.h>   // RectangleGeometry (PushClip rect), EllipseGeometry
#include <vaml/core/Transform.h>       // TranslateTransform (PushTransform)
#include <vaml/core/Geometry.h>        // Size, Rect (Measure/Arrange + ink box)
#include <vaml/core/Rectangle.h>       // S1591 — Rectangle::OnRender (DrawRectangle)
#include <vaml/core/Ellipse.h>         // S1591 — Ellipse::OnRender (DrawGeometry)
#include <vaml/core/StackPanel.h>      // S1591 — Panel::OnRender (Background fill)
#include <vaml/core/Path.h>            // S1591 — Path::OnRender via Shape (DefiningGeometry)
#include <vaml/core/Polygon.h>         // S1591 — Polygon::OnRender via Shape
#include <vaml/core/Polyline.h>        // S1591 — Polyline::OnRender via Shape
#include <vaml/core/Line.h>            // S1591 D7 - Line::OnRender (X1/Y1/X2/Y2 endpoint stroke)\n
#include <vaml/core/Border.h>          // S1591 - Border::OnRender (border stroke + Background)
#include <vaml/core/Thickness.h>       // S1591 - BorderThickness / CornerRadius values
#include <vaml/core/ToolBarTray.h>     // S1591 - ToolBarTray::OnRender (Background fill)
#include <vaml/core/TickBar.h>         // S1591 - TickBar::OnRender (tick population)
#include <vaml/core/TextBlock.h>       // S1591 C - TextBlock::OnRender (DrawText)
#include <vaml/core/Image.h>           // S1591 C - Image::OnRender (DrawImage)
#include <vaml/core/MediaElement.h>    // S1591 C - MediaElement::OnRender (DrawVideo)
#include <vaml/core/IconImageSource.h> // S1591 - the ImageSource carrier DrawImage consumes
#include <vaml/core/MediaPlayer.h>     // S1591 - MediaPlayer handed to DrawVideo
#include <vaml/core/TextLayout.h>      // S1591 - default_text_metric (headless layout basis)
#include <vaml/vulkan/ui/TextGlyphPlan.h>  // S1591 D - TextGlyphRender (real backend datum)
#include <vaml/vulkan/quad/TextureAtlas.h> // S1591 E - atlas_layout (S202 grid)

#include <doctest/doctest.h>

#include <memory>
#include <vector>

using namespace vaml;
using namespace vaml::vulkan::ui;

namespace {

std::shared_ptr<SolidColorBrush> solid(std::uint8_t r, std::uint8_t g, std::uint8_t b,
                                       std::uint8_t a = 255)
{
    auto brush = std::make_shared<SolidColorBrush>();
    (void)brush->set_color(vaml::Color{ r, g, b, a });
    return brush;
}

// S1591 (Stage 3.7) — 8-bit channel proximity for the composite-model proofs.
bool near8(std::uint8_t v, int target, int tol = 3)
{
    return (v > target ? v - target : target - v) <= tol;
}

// A THIRD-PARTY element subclass (not a built-in, carries no OwnerIDS type id)
// whose OnRender records a single filled rectangle — the extensibility proof.
class RectProbe : public vaml::UIElement
{
public:
    std::shared_ptr<SolidColorBrush> fill = solid(10, 20, 30, 255);
    vaml::Rect box{ 0.0f, 0.0f, 10.0f, 10.0f };

protected:
    void OnRender(vaml::DrawingContext& drawingContext) override
    {
        vaml::Pen noPen;
        drawingContext.DrawRectangle(fill.get(), noPen, box);
    }
};

} // namespace

TEST_CASE("DrawingContextVk: DrawRectangle records one SolidRect fill")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    dc.DrawRectangle(solid(255, 0, 0, 255).get(), noPen, vaml::Rect{ 2.0f, 3.0f, 40.0f, 50.0f });

    REQUIRE(out.size() == 1);
    CHECK(out[0].kind == DrawItemKind::SolidRect);
    CHECK(out[0].x == doctest::Approx(2.0f));
    CHECK(out[0].y == doctest::Approx(3.0f));
    CHECK(out[0].w == doctest::Approx(40.0f));
    CHECK(out[0].h == doctest::Approx(50.0f));
    CHECK(out[0].r == doctest::Approx(1.0f));
    CHECK(out[0].g == doctest::Approx(0.0f));
    CHECK(out[0].a == doctest::Approx(1.0f));
}

TEST_CASE("DrawingContextVk: fill + stroke record SolidRect then BorderRect")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    auto fillBrush = solid(0, 128, 255, 255);
    auto strokeBrush = solid(0, 0, 0, 255);
    vaml::Pen pen(strokeBrush, 2.0);

    dc.DrawRectangle(fillBrush.get(), pen, vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    REQUIRE(out.size() == 2);
    CHECK(out[0].kind == DrawItemKind::SolidRect);
    CHECK(out[1].kind == DrawItemKind::BorderRect);
    // thickness 2 / min-dim 100 == 0.02 normalized.
    CHECK(out[1].thickness01 == doctest::Approx(0.02f));
}

TEST_CASE("DrawingContextVk: PushOpacity opens a real GROUP — alpha applied ONCE (composite model)")
{
    // S1591 (Stage 3.7): PushOpacity is a WPF composition GROUP (Visual.cs
    // UpdateOpacity -> CompositionNode.SetAlpha) — the alpha is applied ONCE to the
    // whole flattened pushed sub-tree, NOT folded per primitive. The faithful group
    // composite (content_root -> composite_tree) yields alpha 0.5 inside the push
    // and 1.0 after the pop. The flat item stream (retained per-primitive model)
    // still carries the fold (out[0].a == 0.5) — both are verified.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto brush = solid(255, 255, 255, 255);

    dc.PushOpacity(0.5);
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 5.0f, 10.0f });  // inside push
    dc.Pop();
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 5.0f, 0.0f, 5.0f, 10.0f });  // after pop

    CompositeNode root = dc.content_root();
    REQUIRE(dc.used_opacity_group());
    CompositeBuffer buf(10, 10);
    composite_tree(root, buf);
    CHECK(near8(buf.pixel(2, 5).a, 128));   // inside push -> 0.5 applied ONCE
    CHECK(near8(buf.pixel(7, 5).a, 255));   // after pop  -> opaque

    // S1591 (Stage 3.4): the flat stream now carries BASE alpha (white = 1.0) —
    // the per-primitive PushOpacity fold is DEMOLISHED; opacity is the group's.
    REQUIRE(out.size() == 2);
    CHECK(out[0].a == doctest::Approx(1.0f));   // inside the push (base alpha)
    CHECK(out[1].a == doctest::Approx(1.0f));   // after the pop (base alpha)
}

TEST_CASE("DrawingContextVk: nested PushOpacity multiplies through the group tree")
{
    // Nested pushes multiply by NESTING (0.5 over 0.5 -> 0.25), each alpha applied
    // ONCE per group node — the faithful composite-tree result.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto brush = solid(255, 255, 255, 255);

    dc.PushOpacity(0.5);
    dc.PushOpacity(0.5);
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });
    dc.Pop();
    dc.Pop();

    CompositeNode root = dc.content_root();
    CompositeBuffer buf(10, 10);
    composite_tree(root, buf);
    CHECK(near8(buf.pixel(5, 5).a, 64, 4));   // 0.5 * 0.5 = 0.25 -> 64

    REQUIRE(out.size() == 1);
    CHECK(out[0].a == doctest::Approx(1.0f));  // base alpha (per-primitive fold demolished)
}

TEST_CASE("DrawingContextVk: PushOpacity group != per-primitive on OVERLAP (faithful)")
{
    // Two OVERLAPPING opaque rects inside a 0.5 push. The faithful group composite
    // flattens first (blue covers red) then applies 0.5 ONCE -> pure blue @0.5. The
    // flat per-primitive stream (each item pre-folded to 0.5 then blended, via
    // composite_per_primitive) double-darkens the overlap. This is the sink-level
    // proof of the group model (gate-3 for PushOpacity): group != per-primitive.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto red  = solid(255, 0, 0, 255);
    auto blue = solid(0, 0, 255, 255);

    dc.PushOpacity(0.5);
    dc.DrawRectangle(red.get(),  noPen, vaml::Rect{ 0.0f, 0.0f, 5.0f, 10.0f });
    dc.DrawRectangle(blue.get(), noPen, vaml::Rect{ 3.0f, 0.0f, 7.0f, 10.0f });
    dc.Pop();

    CompositeNode root = dc.content_root();
    CompositeBuffer grp(10, 10);
    composite_tree(root, grp);

    // The per-primitive REFERENCE model (the OLD live fold — kept only here as
    // the comparison): each item's alpha folded by the 0.5 group, then composited
    // per primitive (double-darkens the overlap). `out` now carries BASE alpha.
    std::vector<DrawItem> perItems = out;
    for (DrawItem& it : perItems)
        it.a *= 0.5f;
    CompositeBuffer per(10, 10);
    composite_per_primitive(perItems, 1.0, per);

    const Rgba8 go = grp.pixel(4, 5);
    const Rgba8 po = per.pixel(4, 5);

    // Group: pure blue at alpha 0.5 (no reddish bleed, not double-darkened).
    CHECK(near8(go.b, 255));
    CHECK(near8(go.r, 0));
    CHECK(near8(go.a, 128));
    // The two models materially differ on the overlap (per-primitive is darker).
    const bool same = near8(go.r, static_cast<int>(po.r)) &&
                      near8(go.g, static_cast<int>(po.g)) &&
                      near8(go.b, static_cast<int>(po.b)) &&
                      near8(go.a, static_cast<int>(po.a));
    CHECK_FALSE(same);
}

TEST_CASE("DrawingContextVk: a non-opacity Pop does NOT close an open opacity group (push pairing)")
{
    // S1591 (Stage 2) — regression: WPF opens a composition group ONLY for
    // PushOpacity / PushOpacityMask. A PushTransform/PushClip nested INSIDE a
    // translucent group must NOT seal that group on its Pop(); content drawn
    // after the inner Pop() is STILL inside the group (still alpha 0.5). Before
    // the fix, the inner Pop() prematurely closed the group, so the third rect
    // escaped to alpha 1.0.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto white = solid(255, 255, 255, 255);
    TranslateTransform tt(0.0f, 0.0f);   // a real (identity) push/pop pair

    dc.PushOpacity(0.5);
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 5.0f, 10.0f });   // A
    dc.PushTransform(tt);
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 10.0f, 0.0f, 5.0f, 10.0f });  // B
    dc.Pop();   // transform pop — must NOT close the 0.5 group
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 20.0f, 0.0f, 5.0f, 10.0f });  // C
    dc.Pop();   // opacity pop — closes the group

    CompositeNode root = dc.content_root();
    CompositeBuffer buf(30, 10);
    composite_tree(root, buf);
    CHECK(near8(buf.pixel(2, 5).a, 128));    // A inside the group
    CHECK(near8(buf.pixel(12, 5).a, 128));   // B inside the group
    CHECK(near8(buf.pixel(22, 5).a, 128));   // C still inside the group (the fix)
}

TEST_CASE("DrawingContextVk: PushOpacityMask opens a masked group (uniform coverage)")
{
    // S1591 (Stage 2.3) — PushOpacityMask opens a composition group whose
    // flattened content is modulated by the brush coverage (CompositionNode.
    // SetAlphaMask). A SolidColorBrush(alpha 128) -> ~0.5 coverage applied ONCE;
    // content after the Pop() is outside the mask and stays opaque. The flat item
    // stream carries BASE alpha (the mask is a group property, not a per-item fold).
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto white = solid(255, 255, 255, 255);
    auto mask  = solid(0, 0, 0, 128);   // 50% coverage

    dc.PushOpacityMask(mask.get());
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });
    dc.Pop();
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 10.0f, 0.0f, 10.0f, 10.0f });   // outside mask

    CompositeNode root = dc.content_root();
    CompositeBuffer buf(20, 10);
    composite_tree(root, buf);
    CHECK(near8(buf.pixel(5, 5).a, 128));    // masked 50%
    CHECK(near8(buf.pixel(15, 5).a, 255));   // unmasked, opaque
    REQUIRE(out.size() == 2);
    CHECK(out[0].a == doctest::Approx(1.0f));   // base alpha (mask is the group's)
}

TEST_CASE("DrawingContextVk: a null PushOpacityMask opens no group (identity, balanced)")
{
    // A null mask is the identity group: the balanced Push/Pop pair is preserved
    // but no content group is opened, so a null mask inside a translucent group
    // never becomes a second (identity) group nor seals the enclosing one.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto white = solid(255, 255, 255, 255);

    dc.PushOpacityMask(nullptr);
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });
    dc.Pop();

    CompositeNode root = dc.content_root();
    CompositeBuffer buf(10, 10);
    composite_tree(root, buf);
    CHECK(near8(buf.pixel(5, 5).a, 255));   // opaque (no mask)
    CHECK_FALSE(dc.used_opacity_group());
}

TEST_CASE("DrawingContextVk: PushGuidelineY1 snaps a rect edge to a whole pixel")
{
    // S1591 (Stage 2.1) — WPF device-pixel guideline snapping
    // (CSnappingFrame::SnapCoordinate, guidelinecollection.cpp): a guideline at
    // 10.3 has snapping offset round(10.3)-10.3 = -0.3, so an edge at 10.3 lands
    // on 10.0 and the primitive shifts with it. Applies only within the push.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto white = solid(255, 255, 255, 255);

    dc.PushGuidelineY1(10.3);
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 0.0f, 10.3f, 10.0f, 10.0f });
    dc.Pop();
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 0.0f, 10.3f, 10.0f, 10.0f });  // outside

    REQUIRE(out.size() == 2);
    CHECK(out[0].y == doctest::Approx(10.0f));   // snapped to the whole pixel
    CHECK(out[0].h == doctest::Approx(10.0f));   // box preserved (both edges shifted)
    CHECK(out[1].y == doctest::Approx(10.3f));   // after Pop: unsnapped
}

TEST_CASE("DrawingContextVk: PushGuidelineSet snaps X edges to its guidelines")
{
    // S1591 (Stage 2.1) — PushGuidelineSet applies X + Y guidelines
    // (DrawingContext.cs:379). An X guideline at 20.3 snaps the rect's left/right
    // edges to whole pixels.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto white = solid(255, 255, 255, 255);

    vaml::GuidelineSet gs;
    gs.set_guidelines_x({ 20.3 });
    dc.PushGuidelineSet(gs);
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 20.3f, 0.0f, 10.0f, 10.0f });
    dc.Pop();

    REQUIRE(out.size() == 1);
    CHECK(out[0].x == doctest::Approx(20.0f));   // snapped to nearest whole pixel
    CHECK(out[0].w == doctest::Approx(10.0f));
}

TEST_CASE("DrawingContextVk: PushGuidelineY2 snaps a leading + driven guideline pair")
{
    // S1591 (Stage 2.1) — PushGuidelineY2 (Generated/DrawingContext.cs:404) pushes
    // a LEADING guideline at `leading` and a DRIVEN one at `leading+offset`. Both
    // snap their neighbouring geometry to whole pixels.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto white = solid(255, 255, 255, 255);

    dc.PushGuidelineY2(10.3, 3.0);   // guidelines at 10.3 and 13.3
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 0.0f, 10.3f, 10.0f, 1.0f });   // leading
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 0.0f, 13.3f, 10.0f, 1.0f });   // driven
    dc.Pop();

    REQUIRE(out.size() == 2);
    CHECK(out[0].y == doctest::Approx(10.0f));   // leading -> 10.0
    CHECK(out[1].y == doctest::Approx(13.0f));   // driven  -> 13.0
}

TEST_CASE("DrawingContextVk: a guideline Pop does NOT close an open opacity group")
{
    // S1591 (Stage 2) — the push/pop pairing invariant holds for guidelines too:
    // a PushGuidelineY1 nested inside PushOpacity never seals the opacity group
    // on its Pop(), so content after the guideline Pop stays inside the group.
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto white = solid(255, 255, 255, 255);

    dc.PushOpacity(0.5);
    dc.PushGuidelineY1(3.0);
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 5.0f, 10.0f });   // A
    dc.Pop();   // guideline pop — must NOT close the group
    dc.DrawRectangle(white.get(), noPen, vaml::Rect{ 20.0f, 0.0f, 5.0f, 10.0f });  // B
    dc.Pop();   // opacity pop

    CompositeNode root = dc.content_root();
    CompositeBuffer buf(30, 10);
    composite_tree(root, buf);
    CHECK(near8(buf.pixel(2, 5).a, 128));    // A inside the group
    CHECK(near8(buf.pixel(22, 5).a, 128));   // B still inside the group
}

TEST_CASE("DrawingContextVk: PushTransform folds into the item Model")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto brush = solid(255, 255, 255, 255);
    TranslateTransform tt(15.0f, 25.0f);

    dc.PushTransform(tt);
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });
    dc.Pop();
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });

    REQUIRE(out.size() == 2);
    CHECK(out[0].model.dx == doctest::Approx(15.0f));
    CHECK(out[0].model.dy == doctest::Approx(25.0f));
    // The post-pop item is identity again (no fold).
    CHECK(out[1].model.is_identity());
}

TEST_CASE("DrawingContextVk: PushClip folds the clip rect into the item")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto brush = solid(255, 255, 255, 255);
    RectangleGeometry clip;
    (void)clip.set_rect("5,6,30,40");

    dc.PushClip(clip);
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });
    dc.Pop();
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    REQUIRE(out.size() == 2);
    CHECK(out[0].clipActive);
    CHECK(out[0].clipX == doctest::Approx(5.0f));
    CHECK(out[0].clipY == doctest::Approx(6.0f));
    CHECK(out[0].clipW == doctest::Approx(30.0f));
    CHECK(out[0].clipH == doctest::Approx(40.0f));
    CHECK_FALSE(out[1].clipActive);
}

// S1591 (item 1.5): WPF `Clip` is a Geometry, not its bounding rect. A PushClip
// of an EllipseGeometry must carry the TRUE region (shape==1 + centre/radii), not
// just the AABB, so the reference compositor masks to the ellipse. RTTI-free.
TEST_CASE("DrawingContextVk: PushClip folds an EllipseGeometry clip REGION into the item")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto brush = solid(255, 255, 255, 255);
    vaml::EllipseGeometry clip;
    (void)clip.set_center(vaml::Point{ 50.0f, 40.0f });
    (void)clip.set_radius_x(30.0);
    (void)clip.set_radius_y(20.0);

    dc.PushClip(clip);
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });
    dc.Pop();

    REQUIRE(out.size() == 1);
    CHECK(out[0].clipActive);
    // The AABB is still carried (bounds of the ellipse).
    CHECK(out[0].clipX == doctest::Approx(20.0f));
    CHECK(out[0].clipY == doctest::Approx(20.0f));
    CHECK(out[0].clipW == doctest::Approx(60.0f));
    CHECK(out[0].clipH == doctest::Approx(40.0f));
    // The TRUE region is carried (item 1.5): ellipse in root/logical space.
    CHECK(out[0].clipShape == 1);
    CHECK(out[0].clipG0 == doctest::Approx(50.0f));   // centre x
    CHECK(out[0].clipG1 == doctest::Approx(40.0f));   // centre y
    CHECK(out[0].clipG2 == doctest::Approx(30.0f));   // radius x
    CHECK(out[0].clipG3 == doctest::Approx(20.0f));   // radius y
}

TEST_CASE("DrawingContextVk: DrawEllipse records the bounding box")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    dc.DrawEllipse(solid(0, 255, 0, 255).get(), noPen, vaml::Point{ 50.0f, 50.0f },
                   20.0, 10.0);

    REQUIRE(out.size() == 1);
    CHECK(out[0].kind == DrawItemKind::SolidRect);
    CHECK(out[0].x == doctest::Approx(30.0f));
    CHECK(out[0].y == doctest::Approx(40.0f));
    CHECK(out[0].w == doctest::Approx(40.0f));
    CHECK(out[0].h == doctest::Approx(20.0f));
    // S1591 (item D): the fill is a TRUE ellipse carried in the shape payload.
    CHECK(out[0].shape == 1);
    CHECK(out[0].g0 == doctest::Approx(50.0f));   // centre x
    CHECK(out[0].g1 == doctest::Approx(50.0f));   // centre y
    CHECK(out[0].g2 == doctest::Approx(20.0f));   // radius x
    CHECK(out[0].g3 == doctest::Approx(10.0f));   // radius y
}

TEST_CASE("DrawingContextVk: Close marks the content committed")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    CHECK_FALSE(dc.closed());
    dc.Close();
    CHECK(dc.closed());
}

TEST_CASE("render_element_to_items: a third-party OnRender override draws (no type id)")
{
    RectProbe probe;
    probe.box = vaml::Rect{ 4.0f, 5.0f, 12.0f, 12.0f };
    // A renderable element must be laid out (WPF IsRenderable gate: not
    // NeverMeasured/NeverArranged, valid measure/arrange). Measure + Arrange,
    // then drive the render cycle.
    probe.Measure(vaml::Size{ 12.0f, 12.0f });
    probe.Arrange(vaml::Rect{ 4.0f, 5.0f, 12.0f, 12.0f });

    std::vector<DrawItem> items;
    render_element_to_items(probe, items);

    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].x == doctest::Approx(4.0f));
    CHECK(items[0].y == doctest::Approx(5.0f));
    CHECK(items[0].w == doctest::Approx(12.0f));
    CHECK(items[0].h == doctest::Approx(12.0f));
}

TEST_CASE("render_element_to_items: the base UIElement OnRender body records nothing")
{
    vaml::UIElement base;
    base.Measure(vaml::Size{ 10.0f, 10.0f });
    base.Arrange(vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });
    std::vector<DrawItem> items;
    render_element_to_items(base, items);
    CHECK(items.empty());
}

TEST_CASE("render gate: an unlaid-out element is NOT renderable and records nothing")
{
    // WPF IsRenderable: NeverMeasured/NeverArranged => not renderable.
    RectProbe probe;
    probe.box = vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f };
    CHECK_FALSE(probe.is_renderable());

    std::vector<DrawItem> items;
    render_element_to_items(probe, items);
    CHECK(items.empty()); // pruned by the IsRenderable gate
}

TEST_CASE("render gate: a Collapsed element is pruned even though laid out")
{
    // WPF IsRenderable guard 2 (CoreFlags.IsCollapsed): a Collapsed element is
    // not renderable. Arrange early-returns on Collapsed so NeverArranged stays
    // set; either way the gate prunes it.
    RectProbe probe;
    probe.box = vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f };
    (void)probe.set_visibility(vaml::Visibility::Collapsed);
    probe.Measure(vaml::Size{ 10.0f, 10.0f });
    probe.Arrange(vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });

    CHECK(probe.is_collapsed());
    CHECK_FALSE(probe.is_renderable());

    std::vector<DrawItem> items;
    render_element_to_items(probe, items);
    CHECK(items.empty());
}

TEST_CASE("render gate: a Hidden element IS renderable and renders its content")
{
    // WPF: Hidden is NOT Collapsed, so IsRenderable is true and OnRender runs
    // (the element draws; the visibility opacity suppression is a composition
    // concern, not a skipped call). This is the key Collapsed-vs-Hidden prune
    // distinction the plan §2 requires.
    RectProbe probe;
    probe.box = vaml::Rect{ 2.0f, 2.0f, 8.0f, 8.0f };
    (void)probe.set_visibility(vaml::Visibility::Hidden);
    probe.Measure(vaml::Size{ 8.0f, 8.0f });
    probe.Arrange(vaml::Rect{ 2.0f, 2.0f, 8.0f, 8.0f });

    CHECK_FALSE(probe.is_collapsed());
    CHECK(probe.is_renderable());

    std::vector<DrawItem> items;
    render_element_to_items(probe, items);
    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::SolidRect);
}

TEST_CASE("render gate: driving the cycle clears RenderingInvalidated")
{
    // WPF: the render-cycle finally block sets RenderingInvalidated = false.
    RectProbe probe;
    probe.box = vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f };
    probe.Measure(vaml::Size{ 10.0f, 10.0f });
    probe.Arrange(vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });

    probe.invalidate_render();
    CHECK(probe.rendering_invalidated());

    std::vector<DrawItem> items;
    render_element_to_items(probe, items);

    CHECK_FALSE(probe.rendering_invalidated());
    CHECK(items.size() == 1);
}

TEST_CASE("Rectangle::OnRender records a SolidRect fill at the arranged ink box")
{
    vaml::Rectangle rect;
    (void)rect.set_fill(solid(10, 20, 30, 255));
    // Default StrokeThickness == 0 -> GetPen()'s outline draws nothing.

    rect.Measure(vaml::Size{ 40.0f, 30.0f });
    rect.Arrange(vaml::Rect{ 5.0f, 6.0f, 40.0f, 30.0f });

    std::vector<DrawItem> items;
    render_element_to_items(rect, items);

    REQUIRE(items.size() == 1); // fill only (zero-width stroke)
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].x == doctest::Approx(5.0f));
    CHECK(items[0].y == doctest::Approx(6.0f));
    CHECK(items[0].w == doctest::Approx(40.0f));
    CHECK(items[0].h == doctest::Approx(30.0f));
    CHECK(items[0].r == doctest::Approx(10.0f / 255.0f));
}

TEST_CASE("Rectangle::RadiusX / RadiusY round-trip (Rectangle.cs:44-78)")
{
    vaml::Rectangle rect;
    // WPF defaults: RadiusX == RadiusY == 0d.
    CHECK(rect.radius_x() == doctest::Approx(0.0));
    CHECK(rect.radius_y() == doctest::Approx(0.0));

    (void)rect.set_radius_x(6.0);
    (void)rect.set_radius_y(4.0);
    CHECK(rect.radius_x() == doctest::Approx(6.0));
    CHECK(rect.radius_y() == doctest::Approx(4.0));
}

TEST_CASE("Rectangle::OnRender rounds the corners via DrawRoundedRectangle (Rectangle.cs:230)")
{
    // Drop-in for DrawRectangle: an identical sharp-corner fill, PLUS a rounded
    // (non-zero radius01) BorderRect when a stroke + radius are present.
    vaml::Rectangle rect;
    (void)rect.set_fill(solid(10, 20, 30, 255));
    (void)rect.set_stroke(solid(0, 0, 0, 255));
    (void)rect.set_stroke_thickness(2.0);
    (void)rect.set_radius_x(5.0);
    (void)rect.set_radius_y(5.0);

    rect.Measure(vaml::Size{ 40.0f, 30.0f });
    rect.Arrange(vaml::Rect{ 5.0f, 6.0f, 40.0f, 30.0f });

    std::vector<DrawItem> items;
    render_element_to_items(rect, items);

    REQUIRE(items.size() == 2);
    CHECK(items[0].kind == DrawItemKind::SolidRect);            // the fill
    CHECK(items[1].kind == DrawItemKind::BorderRect);          // the rounded stroke
    // WPF Rectangle.ArrangeOverride (Rectangle.cs:157-203) puts `_rect` at
    // (margin, margin) with extent (final - penThickness): pen 2 -> margin 1, so
    // the local rect is {1,1,38,28} and the layout offset (5,6) makes it
    // {6,7,38,28} in root space. The fill and the stroke share that _rect.
    CHECK(items[0].x == doctest::Approx(6.0f));
    CHECK(items[0].y == doctest::Approx(7.0f));
    CHECK(items[0].w == doctest::Approx(38.0f));
    CHECK(items[0].h == doctest::Approx(28.0f));
    CHECK(items[1].x == doctest::Approx(6.0f));
    CHECK(items[1].y == doctest::Approx(7.0f));
    CHECK(items[1].w == doctest::Approx(38.0f));
    CHECK(items[1].h == doctest::Approx(28.0f));
    // thickness 2 / minDim 28; radius max(5,5) / (minDim*0.5 = 14).
    CHECK(items[1].thickness01 == doctest::Approx(2.0f / 28.0f));
    CHECK(items[1].radius01 == doctest::Approx(5.0f / 14.0f));
}

TEST_CASE("Rectangle::OnRender with default radius 0 stroked sharp-cornered (radius01 == 0)")
{
    vaml::Rectangle rect;
    (void)rect.set_fill(solid(10, 20, 30, 255));
    (void)rect.set_stroke(solid(0, 0, 0, 255));
    (void)rect.set_stroke_thickness(2.0);
    // RadiusX / RadiusY default 0d -> a sharp-cornered rounded-rect (radius01 0).

    rect.Measure(vaml::Size{ 40.0f, 30.0f });
    rect.Arrange(vaml::Rect{ 0.0f, 0.0f, 40.0f, 30.0f });

    std::vector<DrawItem> items;
    render_element_to_items(rect, items);

    REQUIRE(items.size() == 2);
    CHECK(items[1].kind == DrawItemKind::BorderRect);
    CHECK(items[1].radius01 == doctest::Approx(0.0f));
}

TEST_CASE("Ellipse::OnRender records a SolidRect over the ellipse bounding box")
{
    vaml::Ellipse ellipse;
    (void)ellipse.set_fill(solid(0, 200, 0, 255));

    ellipse.Measure(vaml::Size{ 40.0f, 20.0f });
    ellipse.Arrange(vaml::Rect{ 10.0f, 20.0f, 40.0f, 20.0f });

    std::vector<DrawItem> items;
    render_element_to_items(ellipse, items);

    REQUIRE(items.size() == 1); // fill only (zero-width stroke)
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    // EllipseGeometry(center=(30,30), rx=20, ry=10) -> bounds {10,20,40,20}.
    CHECK(items[0].x == doctest::Approx(10.0f));
    CHECK(items[0].y == doctest::Approx(20.0f));
    CHECK(items[0].w == doctest::Approx(40.0f));
    CHECK(items[0].h == doctest::Approx(20.0f));
    CHECK(items[0].g == doctest::Approx(200.0f / 255.0f));
    // S1591 (item D): the Ellipse control draws a TRUE ellipse (not its box) — the
    // sink carries the ellipse geometry (geometry_kind() == "EllipseGeometry").
    CHECK(items[0].shape == 1);
    CHECK(items[0].g0 == doctest::Approx(30.0f));   // centre x
    CHECK(items[0].g1 == doctest::Approx(30.0f));   // centre y
    CHECK(items[0].g2 == doctest::Approx(20.0f));   // radius x
    CHECK(items[0].g3 == doctest::Approx(10.0f));   // radius y
}

TEST_CASE("Panel::OnRender fills the render bounds with Background (Panel.cs:57-69)")
{
    vaml::StackPanel panel;
    (void)panel.set_background(solid(12, 34, 56, 255)); // Brush, AffectsRender

    panel.Measure(vaml::Size{ 60.0f, 40.0f });
    panel.Arrange(vaml::Rect{ 3.0f, 4.0f, 60.0f, 40.0f });

    std::vector<DrawItem> items;
    render_element_to_items(panel, items);

    REQUIRE(items.size() == 1); // Background fill only (null pen draws no outline)
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    // Fills the whole render bounds ({layout_offset, RenderSize}).
    CHECK(items[0].x == doctest::Approx(3.0f));
    CHECK(items[0].y == doctest::Approx(4.0f));
    CHECK(items[0].w == doctest::Approx(60.0f));
    CHECK(items[0].h == doctest::Approx(40.0f));
    CHECK(items[0].r == doctest::Approx(12.0f / 255.0f));
    CHECK(items[0].g == doctest::Approx(34.0f / 255.0f));
    CHECK(items[0].b == doctest::Approx(56.0f / 255.0f));
}

TEST_CASE("Panel::OnRender with a null Background paints nothing (Panel.cs:61)")
{
    vaml::StackPanel panel; // Background default == null

    panel.Measure(vaml::Size{ 60.0f, 40.0f });
    panel.Arrange(vaml::Rect{ 0.0f, 0.0f, 60.0f, 40.0f });

    std::vector<DrawItem> items;
    render_element_to_items(panel, items);

    CHECK(items.empty());
}

TEST_CASE("Path::OnRender draws its DefiningGeometry via Shape::OnRender (Path.cs:69)")
{
    // WPF Path overrides only DefiningGeometry (Path.cs:69) and inherits
    // Shape.OnRender: DrawGeometry(Fill, GetPen(), DefiningGeometry). The parsed
    // figure stream "M0,0 L40,0 L40,20 Z" has bounds {0,0,40,20}.
    vaml::Path path;
    (void)path.set_data("M0,0 L40,0 L40,20 Z");
    (void)path.set_fill(solid(200, 100, 50, 255));
    // Default StrokeThickness == 0 -> GetPen()'s outline draws nothing.

    path.Measure(vaml::Size{ 40.0f, 20.0f });
    path.Arrange(vaml::Rect{ 0.0f, 0.0f, 40.0f, 20.0f });

    std::vector<DrawItem> items;
    render_element_to_items(path, items);

    REQUIRE(items.size() == 1); // fill only (zero-width stroke)
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].x == doctest::Approx(0.0f));
    CHECK(items[0].y == doctest::Approx(0.0f));
    CHECK(items[0].w == doctest::Approx(40.0f));
    CHECK(items[0].h == doctest::Approx(20.0f));
    CHECK(items[0].r == doctest::Approx(200.0f / 255.0f));
    CHECK(items[0].g == doctest::Approx(100.0f / 255.0f));
}

TEST_CASE("Path::OnRender draws nothing before its Data is authored")
{
    // DefiningGeometry is null until Data is set -> Shape::OnRender records
    // nothing (no phantom draw of an unauthored path).
    vaml::Path path;
    path.Measure(vaml::Size{ 40.0f, 20.0f });
    path.Arrange(vaml::Rect{ 0.0f, 0.0f, 40.0f, 20.0f });

    std::vector<DrawItem> items;
    render_element_to_items(path, items);
    CHECK(items.empty());
}

TEST_CASE("Polygon::OnRender closes its Points into a PathGeometry (Polygon.cs:92)")
{
    // Polygon.DefiningGeometry: Points "0,0 40,0 40,20" -> closed PathGeometry
    // bounds {0,0,40,20}. Inherits Shape.OnRender.
    vaml::Polygon polygon;
    (void)polygon.set_points("0,0 40,0 40,20");
    (void)polygon.set_fill(solid(10, 200, 30, 255));

    polygon.Measure(vaml::Size{ 40.0f, 20.0f });
    polygon.Arrange(vaml::Rect{ 0.0f, 0.0f, 40.0f, 20.0f });

    std::vector<DrawItem> items;
    render_element_to_items(polygon, items);

    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].x == doctest::Approx(0.0f));
    CHECK(items[0].y == doctest::Approx(0.0f));
    CHECK(items[0].w == doctest::Approx(40.0f));
    CHECK(items[0].h == doctest::Approx(20.0f));
    CHECK(items[0].g == doctest::Approx(200.0f / 255.0f));
}

TEST_CASE("Polyline::OnRender builds an open PathGeometry from its Points (Polyline.cs:92)")
{
    vaml::Polyline polyline;
    (void)polyline.set_points("0,0 40,0 40,20");
    (void)polyline.set_fill(solid(90, 60, 210, 255));

    polyline.Measure(vaml::Size{ 40.0f, 20.0f });
    polyline.Arrange(vaml::Rect{ 0.0f, 0.0f, 40.0f, 20.0f });

    std::vector<DrawItem> items;
    render_element_to_items(polyline, items);

    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].w == doctest::Approx(40.0f));
    CHECK(items[0].h == doctest::Approx(20.0f));
    CHECK(items[0].b == doctest::Approx(210.0f / 255.0f));
}

TEST_CASE("Border::OnRender draws a uniform border stroke (Border.cs simple path)")
{
    // Border.cs simple branch: uniform thickness -> one rectangle outline, inset
    // by half the thickness. 100x50, thickness 2 -> border rect {1,1,98,48}.
    vaml::Border border;
    (void)border.set_border_brush(solid(200, 10, 10, 255));
    (void)border.set_border_thickness(vaml::Thickness{ 2.0f, 2.0f, 2.0f, 2.0f });
    (void)border.set_corner_radius(vaml::Thickness{ 0.0f, 0.0f, 0.0f, 0.0f });

    border.Measure(vaml::Size{ 100.0f, 50.0f });
    border.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 50.0f });

    std::vector<DrawItem> items;
    render_element_to_items(border, items);

    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::BorderRect);
    CHECK(items[0].x == doctest::Approx(1.0f));
    CHECK(items[0].y == doctest::Approx(1.0f));
    CHECK(items[0].w == doctest::Approx(98.0f));
    CHECK(items[0].h == doctest::Approx(48.0f));
    CHECK(items[0].r == doctest::Approx(200.0f / 255.0f));
}

TEST_CASE("Border::OnRender fills Background inside the border (Border.cs background)")
{
    // Border stroke (BorderRect) then background fill (SolidRect) inset by the
    // border thickness on all edges. 100x50, thickness 2 -> border {1,1,98,48},
    // background {2,2,96,46}.
    vaml::Border border;
    (void)border.set_border_brush(solid(0, 0, 0, 255));
    (void)border.set_background(solid(0, 120, 240, 255));
    (void)border.set_border_thickness(vaml::Thickness{ 2.0f, 2.0f, 2.0f, 2.0f });
    (void)border.set_corner_radius(vaml::Thickness{ 0.0f, 0.0f, 0.0f, 0.0f });

    border.Measure(vaml::Size{ 100.0f, 50.0f });
    border.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 50.0f });

    std::vector<DrawItem> items;
    render_element_to_items(border, items);

    REQUIRE(items.size() == 2);
    CHECK(items[0].kind == DrawItemKind::BorderRect);
    CHECK(items[1].kind == DrawItemKind::SolidRect);
    CHECK(items[1].x == doctest::Approx(2.0f));
    CHECK(items[1].y == doctest::Approx(2.0f));
    CHECK(items[1].w == doctest::Approx(96.0f));
    CHECK(items[1].h == doctest::Approx(46.0f));
    CHECK(items[1].b == doctest::Approx(240.0f / 255.0f));
}

TEST_CASE("Line::OnRender strokes its authored X1/Y1->X2/Y2 segment (Line.cs endpoint geometry)")
{
    vaml::Line line;
    (void)line.set_x1(10.0);
    (void)line.set_y1(20.0);
    (void)line.set_x2(50.0);
    (void)line.set_y2(60.0);
    // A Line has no interior fill; it draws a stroked segment. WPF Shape's Stroke
    // default is null (Shape.cs:StrokeProperty), so an unauthored Line strokes
    // nothing; authoring a Stroke (with the inherited StrokeThickness 1.0) gives
    // a non-null GetPen -> a stroked segment. S1591 (item D): the DefiningGeometry
    // (a PathGeometry, Line.cs:93) is now drawn as a TRUE stroked segment (shape==2
    // capsule A(10,20)->B(50,60), half-thickness 0.5), not its bounding box.
    (void)line.set_stroke(solid(0, 0, 0, 255));

    line.Measure(vaml::Size{ 200.0f, 200.0f });
    line.Arrange(vaml::Rect{ 0.0f, 0.0f, 200.0f, 200.0f });

    std::vector<DrawItem> items;
    render_element_to_items(line, items);

    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].shape == 2);                     // stroked line capsule
    CHECK(items[0].g0 == doctest::Approx(10.0f));   // A.x
    CHECK(items[0].g1 == doctest::Approx(20.0f));   // A.y
    CHECK(items[0].g2 == doctest::Approx(50.0f));   // B.x
    CHECK(items[0].g3 == doctest::Approx(60.0f));   // B.y
    CHECK(items[0].g4 == doctest::Approx(0.5f));    // half-thickness
    // AABB = the segment box expanded by the half-thickness {10,20}->{50,60} => {9.5,19.5,41,41}.
    CHECK(items[0].x == doctest::Approx(9.5f));
    CHECK(items[0].y == doctest::Approx(19.5f));
    CHECK(items[0].w == doctest::Approx(41.0f));
    CHECK(items[0].h == doctest::Approx(41.0f));
}

TEST_CASE("Line::OnRender draws nothing when both endpoints coincide (Geometry.Empty)")
{
    vaml::Line line; // default X1==Y1==X2==Y2==0 -> a zero-length line

    line.Measure(vaml::Size{ 200.0f, 200.0f });
    line.Arrange(vaml::Rect{ 0.0f, 0.0f, 200.0f, 200.0f });

    std::vector<DrawItem> items;
    render_element_to_items(line, items);

    CHECK(items.empty());
}

TEST_CASE("ToolBarTray::OnRender fills its render bounds with Background (ToolBarTray.cs:324-334)")
{
    vaml::ToolBarTray tray;
    (void)tray.set_background(solid(20, 40, 60, 255)); // Brush, AffectsRender

    tray.Measure(vaml::Size{ 80.0f, 30.0f });
    tray.Arrange(vaml::Rect{ 2.0f, 5.0f, 80.0f, 30.0f });

    std::vector<DrawItem> items;
    render_element_to_items(tray, items);

    REQUIRE(items.size() == 1); // Background fill only (null pen draws no outline)
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].x == doctest::Approx(2.0f));
    CHECK(items[0].y == doctest::Approx(5.0f));
    CHECK(items[0].w == doctest::Approx(80.0f));
    CHECK(items[0].h == doctest::Approx(30.0f));
    CHECK(items[0].r == doctest::Approx(20.0f / 255.0f));
    CHECK(items[0].g == doctest::Approx(40.0f / 255.0f));
    CHECK(items[0].b == doctest::Approx(60.0f / 255.0f));
}

TEST_CASE("ToolBarTray::OnRender with a null Background paints nothing (ToolBarTray.cs:326)")
{
    vaml::ToolBarTray tray; // Background default == null (Panel.Background AddOwner)

    tray.Measure(vaml::Size{ 80.0f, 30.0f });
    tray.Arrange(vaml::Rect{ 0.0f, 0.0f, 80.0f, 30.0f });

    std::vector<DrawItem> items;
    render_element_to_items(tray, items);

    CHECK(items.empty());
}

TEST_CASE("TickBar::OnRender draws the primary Min/Max ticks (TickBar.cs Top branch)")
{
    // Placement default Top; TickFrequency 0 disables the secondary ticks, so only
    // the two primary Min/Max ticks draw — a deterministic count. Fill is set so
    // the 1-wide Pen is non-null (a null-brush pen draws nothing, WPF-faithful).
    vaml::TickBar bar;
    (void)bar.set_fill(solid(0, 0, 0, 255));
    (void)bar.set_minimum(0.0);
    (void)bar.set_maximum(1.0);
    (void)bar.set_tick_frequency(0.0);
    (void)bar.set_placement(vaml::TickBarPlacement::Top);

    bar.Measure(vaml::Size{ 100.0f, 10.0f });
    bar.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 10.0f });

    std::vector<DrawItem> items;
    render_element_to_items(bar, items);

    // Top branch: tickLen = -size.Height = -10; the two primary ticks are drawn.
    REQUIRE(items.size() == 2);
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[1].kind == DrawItemKind::SolidRect);
}

TEST_CASE("TickBar::OnRender with a null Fill paints nothing (null-brush Pen)")
{
    // Fill default == null -> the Pen has a null brush, so DrawLine records
    // nothing (WPF: a null-brush Pen strokes no ink).
    vaml::TickBar bar;
    (void)bar.set_tick_frequency(0.0);

    bar.Measure(vaml::Size{ 100.0f, 10.0f });
    bar.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 10.0f });

    std::vector<DrawItem> items;
    render_element_to_items(bar, items);

    CHECK(items.empty());
}

// ---------------------------------------------------------------------------
// S1591 / D7 items C+D+E — text/image/video render through OnRender + the sink.
// ---------------------------------------------------------------------------

namespace {

// A synthetic-but-real text render backend over an S202 exact-grid atlas: every
// printable ASCII codepoint has a coverage glyph whose tile is (cp-32). This is
// the SAME shape a live SdfAtlas provider supplies; it proves the sink turns a
// TextBlock's DrawText into real per-glyph quads WITHOUT a device.
RenderResources make_text_resources(vaml::vulkan::quad::AtlasLayout& layoutOut)
{
    layoutOut = vaml::vulkan::quad::atlas_layout(512u, 256u, 16u, 8u);
    RenderResources res;
    res.hasText = true;
    res.text.layout = layoutOut;
    res.text.layoutMetrics = [](std::uint32_t cp) {
        return vaml::default_text_metric(cp, 16.0f);
    };
    res.text.glyphMetrics = [layoutOut](std::uint32_t cp) -> TextGlyphRender {
        TextGlyphRender r;
        if (cp >= 32u && cp <= 126u)
        {
            r.hasGlyph  = true;
            r.tileIndex = cp - 32u;
            r.cellW     = static_cast<float>(layoutOut.tileW);
            r.cellH     = static_cast<float>(layoutOut.tileH);
            r.advance   = 9.6f;
        }
        return r;
    };
    return res;
}

} // namespace

TEST_CASE("TextBlock::OnRender renders real per-glyph atlas quads via the injected backend")
{
    vaml::TextBlock tb;
    (void)tb.set_text("AB");
    (void)tb.set_font_size(16.0);
    tb.Measure(vaml::Size{ 200.0f, 100.0f });
    tb.Arrange(vaml::Rect{ 10.0f, 20.0f, 200.0f, 100.0f });

    vaml::vulkan::quad::AtlasLayout layout{};
    RenderResources res = make_text_resources(layout);

    std::vector<DrawItem> items;
    render_element_to_items(tb, items, &res);

    REQUIRE(items.size() == 2);   // 'A' + 'B' paint (a space would not)
    CHECK(items[0].kind == DrawItemKind::TextGlyph);
    CHECK(items[1].kind == DrawItemKind::TextGlyph);
    // Glyphs are placed at the ink origin (x offset by origin.x, baseY = origin.y).
    CHECK(items[0].x == doctest::Approx(10.0f));
    CHECK(items[0].y == doctest::Approx(20.0f));
}

TEST_CASE("TextBlock::OnRender records nothing without a text backend (headless)")
{
    vaml::TextBlock tb;
    (void)tb.set_text("hi");
    (void)tb.set_font_size(16.0);
    tb.Measure(vaml::Size{ 200.0f, 100.0f });
    tb.Arrange(vaml::Rect{ 0.0f, 0.0f, 200.0f, 100.0f });

    std::vector<DrawItem> items;
    render_element_to_items(tb, items);   // no resources -> no device font -> nothing
    CHECK(items.empty());
}

TEST_CASE("Image::OnRender draws its asset as a documented fallback quad (no raster backend)")
{
    vaml::Image img;
    (void)img.set_source("res/logo.png");
    img.Measure(vaml::Size{ 32.0f, 32.0f });
    img.Arrange(vaml::Rect{ 2.0f, 3.0f, 32.0f, 32.0f });

    std::vector<DrawItem> items;
    render_element_to_items(img, items);

    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].x == doctest::Approx(2.0f));
    CHECK(items[0].y == doctest::Approx(3.0f));
    CHECK(items[0].w == doctest::Approx(32.0f));
    CHECK(items[0].h == doctest::Approx(32.0f));
}

TEST_CASE("Image::OnRender draws nothing when Source/IconKey is empty (WPF null guard)")
{
    vaml::Image img;   // Source + IconKey default ""
    img.Measure(vaml::Size{ 32.0f, 32.0f });
    img.Arrange(vaml::Rect{ 0.0f, 0.0f, 32.0f, 32.0f });

    std::vector<DrawItem> items;
    render_element_to_items(img, items);
    CHECK(items.empty());
}

TEST_CASE("MediaElement::OnRender draws a media-present quad at the arranged box")
{
    vaml::MediaElement media;
    (void)media.set_source("movie.mp4");
    media.Measure(vaml::Size{ 320.0f, 180.0f });
    media.Arrange(vaml::Rect{ 0.0f, 0.0f, 320.0f, 180.0f });

    std::vector<DrawItem> items;
    render_element_to_items(media, items);

    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::SolidRect);
    CHECK(items[0].w == doctest::Approx(320.0f));
    CHECK(items[0].h == doctest::Approx(180.0f));
}

TEST_CASE("MediaElement::OnRender draws nothing without a Source (WPF null-player guard)")
{
    vaml::MediaElement media;   // Source default ""
    media.Measure(vaml::Size{ 320.0f, 180.0f });
    media.Arrange(vaml::Rect{ 0.0f, 0.0f, 320.0f, 180.0f });

    std::vector<DrawItem> items;
    render_element_to_items(media, items);
    CHECK(items.empty());
}

TEST_CASE("DrawingContextVk: DrawImage null -> nothing; non-null -> fallback quad")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    dc.DrawImage(nullptr, vaml::Rect{ 0.0f, 0.0f, 40.0f, 30.0f });
    CHECK(out.empty());

    vaml::IconImageSource src("a.png", 40.0, 30.0);
    dc.DrawImage(&src, vaml::Rect{ 5.0f, 6.0f, 40.0f, 30.0f });
    REQUIRE(out.size() == 1);
    CHECK(out[0].kind == DrawItemKind::SolidRect);
    CHECK(out[0].x == doctest::Approx(5.0f));
}

TEST_CASE("DrawingContextVk: DrawVideo null -> nothing; non-null -> quad")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    dc.DrawVideo(nullptr, vaml::Rect{ 0.0f, 0.0f, 40.0f, 30.0f });
    CHECK(out.empty());

    vaml::MediaPlayer player;
    dc.DrawVideo(&player, vaml::Rect{ 0.0f, 0.0f, 40.0f, 30.0f });
    REQUIRE(out.size() == 1);
    CHECK(out[0].kind == DrawItemKind::SolidRect);
}

// ---------------------------------------------------------------------------
// S1591 (item D) — TRUE line + path/polygon tessellation. The sink no longer
// draws a general geometry's bounding box: Line/Path/Polygon/Polyline (all a
// PathGeometry, per Line.cs:93 / Polygon.cs:125 / Polyline.cs:113 / Path.cs:112)
// draw TRUE stroked segments (shape==2 capsule) and filled triangles (shape==3),
// which the reference compositor rasters exactly.
// ---------------------------------------------------------------------------
TEST_CASE("DrawingContextVk: DrawLine records a TRUE stroked segment (shape==2 capsule)")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    vaml::Pen pen(solid(0, 0, 0, 255), 4.0);
    dc.DrawLine(pen, vaml::Point{ 2.0f, 3.0f }, vaml::Point{ 22.0f, 43.0f });

    REQUIRE(out.size() == 1);
    CHECK(out[0].kind == DrawItemKind::SolidRect);
    CHECK(out[0].shape == 2);
    CHECK(out[0].g0 == doctest::Approx(2.0f));
    CHECK(out[0].g1 == doctest::Approx(3.0f));
    CHECK(out[0].g2 == doctest::Approx(22.0f));
    CHECK(out[0].g3 == doctest::Approx(43.0f));
    CHECK(out[0].g4 == doctest::Approx(2.0f));   // half-thickness (4/2)
    // A zero-length segment draws nothing.
    std::vector<DrawItem> out2;
    DrawingContextVk dc2(out2);
    dc2.DrawLine(pen, vaml::Point{ 5.0f, 5.0f }, vaml::Point{ 5.0f, 5.0f });
    CHECK(out2.empty());
}

TEST_CASE("DrawingContextVk: a filled PathGeometry lowers to TRUE triangles (shape==3)")
{
    // "M0,0 L40,0 L40,20 Z" -> a right triangle; its AABB is {0,0,40,20}.
    vaml::PathGeometry pg;
    (void)pg.set_figures("M0,0 L40,0 L40,20 Z");
    REQUIRE(pg.parsed());

    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    dc.DrawGeometry(solid(10, 20, 30, 255).get(), noPen, pg);

    REQUIRE(out.size() == 1);              // 3-point polygon -> 1 triangle
    CHECK(out[0].kind == DrawItemKind::SolidRect);
    CHECK(out[0].shape == 3);              // triangle primitive
    // AABB == the triangle bounds.
    CHECK(out[0].x == doctest::Approx(0.0f));
    CHECK(out[0].y == doctest::Approx(0.0f));
    CHECK(out[0].w == doctest::Approx(40.0f));
    CHECK(out[0].h == doctest::Approx(20.0f));
}

TEST_CASE("DrawingContextVk: a stroked PathGeometry emits capsule segments (shape==2)")
{
    // An OPEN 2-point figure stroked -> one segment (no fill authored).
    vaml::PathGeometry pg;
    (void)pg.set_figures("M0,0 L30,40");
    vaml::Pen pen(solid(0, 0, 0, 255), 2.0);

    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    dc.DrawGeometry(nullptr, pen, pg);

    REQUIRE(out.size() == 1);
    CHECK(out[0].shape == 2);
    CHECK(out[0].g0 == doctest::Approx(0.0f));
    CHECK(out[0].g1 == doctest::Approx(0.0f));
    CHECK(out[0].g2 == doctest::Approx(30.0f));
    CHECK(out[0].g3 == doctest::Approx(40.0f));
    CHECK(out[0].g4 == doctest::Approx(1.0f));   // half-thickness
}

TEST_CASE("DrawingContextVk: a QuadTo curve flattens to a multi-triangle fill")
{
    // A quad curve bulging out — many flattened edges -> an ear-clipped fan of
    // triangles (more than one), never a single AABB.
    vaml::PathGeometry pg;
    (void)pg.set_figures("M0,0 Q20,-20 40,0 L40,20 L0,20 Z");
    REQUIRE(pg.parsed());

    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    dc.DrawGeometry(solid(0, 90, 180, 255).get(), noPen, pg);

    REQUIRE(out.size() > 1);   // tessellated, not a single box
    for (const DrawItem& it : out)
        CHECK(it.shape == 3);
}

// ---------------------------------------------------------------------------
// S482 (S6.5) — TRUE multi-contour FILL-RULE rasterization. WPF resolves the
// fill rule (`MilFillMode` Winding/Alternate, wgx_core_types.h:975) on the CPU
// scan converter and tessellates the FILLED region (CTessellator : CScanner,
// tessellate.h:49). Previously each figure was ear-clipped INDEPENDENTLY, so an
// inner contour was FILLED instead of PUNCHING A HOLE. These prove the fill rule
// is now honoured across the whole geometry, rasters through the reference
// compositor (rasterize_items) — no per-figure AABB.
// ---------------------------------------------------------------------------
TEST_CASE("S482: a multi-figure EvenOdd path PUNCHES a hole (not filled per-figure)")
{
    // Outer square [2,18] with an inner square [6,14] (as a second figure). Both
    // are wound the SAME way; EvenOdd (FillRule default 0) makes the inner a HOLE.
    vaml::PathGeometry pg;
    (void)pg.set_figures("M2,2 L18,2 L18,18 L2,18 Z M6,6 L14,6 L14,14 L6,14 Z");
    REQUIRE(pg.parsed());
    REQUIRE(pg.fill_rule() == 0);   // EvenOdd default

    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    dc.DrawGeometry(solid(0, 0, 0, 255).get(), noPen, pg);
    REQUIRE(!out.empty());

    CompositeBuffer buf(20, 20);
    rasterize_items(out, buf);
    CHECK(buf.pixel(10, 10).a == 0);      // HOLE centre -> empty (was filled before)
    CHECK(buf.pixel(4, 10).a > 200);      // left ring band -> inked
    CHECK(buf.pixel(10, 4).a > 200);      // top ring band -> inked
    CHECK(buf.pixel(10, 16).a > 200);     // bottom ring band -> inked
}

TEST_CASE("S482: the SAME two figures under Nonzero fill the interior (no hole)")
{
    vaml::PathGeometry pg;
    (void)pg.set_figures("M2,2 L18,2 L18,18 L2,18 Z M6,6 L14,6 L14,14 L6,14 Z");
    REQUIRE(pg.parsed());
    (void)pg.set_fill_rule(1);   // Nonzero (Winding) — same winding => filled

    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    dc.DrawGeometry(solid(0, 0, 0, 255).get(), noPen, pg);
    REQUIRE(!out.empty());

    CompositeBuffer buf(20, 20);
    rasterize_items(out, buf);
    // The centre is INSIDE the filled region under Nonzero (winding 2 != 0).
    CHECK(buf.pixel(10, 10).a > 200);
}

TEST_CASE("S482: a curved path rasters the TRUE curve (round), not its AABB")
{
    // A circle of radius 10 centred (10,10) from four cubic quarter-arcs. Under
    // the correlated-flattening (0.25px tolerance) the fill is the true disc: the
    // square corners are OUTSIDE the circle and must stay empty (a coarse AABB /
    // 16-segment fill would ink them or facet the edge).
    vaml::PathGeometry pg;
    (void)pg.set_figures(
        "M10,0 C14,0 20,6 20,10 C20,14 14,20 10,20 "
        "C6,20 0,14 0,10 C0,6 6,0 10,0 Z");
    REQUIRE(pg.parsed());

    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    dc.DrawGeometry(solid(0, 0, 0, 255).get(), noPen, pg);
    REQUIRE(out.size() > 1);   // flattened into many segments -> a fan of triangles

    CompositeBuffer buf(20, 20);
    rasterize_items(out, buf);
    CHECK(buf.pixel(10, 10).a > 200);     // centre filled
    CHECK(buf.pixel(18, 10).a > 0);       // inside the disc on the +x axis
    CHECK(buf.pixel(1, 1).a == 0);        // square corner is OUTSIDE the disc -> empty
    CHECK(buf.pixel(18, 18).a == 0);      // opposite corner also outside -> empty
}
