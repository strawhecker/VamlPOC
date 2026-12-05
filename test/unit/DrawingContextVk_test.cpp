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

TEST_CASE("DrawingContextVk: PushOpacity folds the group alpha into each item")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto brush = solid(255, 255, 255, 255);

    dc.PushOpacity(0.5);
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });
    dc.Pop();
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });

    REQUIRE(out.size() == 2);
    CHECK(out[0].a == doctest::Approx(0.5f));   // inside the push
    CHECK(out[1].a == doctest::Approx(1.0f));   // after the pop
}

TEST_CASE("DrawingContextVk: nested PushOpacity multiplies")
{
    std::vector<DrawItem> out;
    DrawingContextVk dc(out);
    const vaml::Pen noPen;
    auto brush = solid(255, 255, 255, 255);

    dc.PushOpacity(0.5);
    dc.PushOpacity(0.5);
    dc.DrawRectangle(brush.get(), noPen, vaml::Rect{ 0.0f, 0.0f, 10.0f, 10.0f });
    dc.Pop();
    dc.Pop();

    REQUIRE(out.size() == 1);
    CHECK(out[0].a == doctest::Approx(0.25f));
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
    CHECK(items[1].x == doctest::Approx(5.0f));
    CHECK(items[1].y == doctest::Approx(6.0f));
    CHECK(items[1].w == doctest::Approx(40.0f));
    CHECK(items[1].h == doctest::Approx(30.0f));
    // thickness 2 / minDim 30; radius max(5,5) / (minDim*0.5 = 15) == 1/3.
    CHECK(items[1].thickness01 == doctest::Approx(2.0f / 30.0f));
    CHECK(items[1].radius01 == doctest::Approx(5.0f / 15.0f));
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
    // a non-null GetPen -> a BorderRect (pen) at the segment's bounding box; the
    // null fill brush -> no SolidRect.
    (void)line.set_stroke(solid(0, 0, 0, 255));

    line.Measure(vaml::Size{ 200.0f, 200.0f });
    line.Arrange(vaml::Rect{ 0.0f, 0.0f, 200.0f, 200.0f });

    std::vector<DrawItem> items;
    render_element_to_items(line, items);

    REQUIRE(items.size() == 1);
    CHECK(items[0].kind == DrawItemKind::BorderRect);
    // LineGeometry((10,20),(50,60)) bounds -> {10,20,40,40}.
    CHECK(items[0].x == doctest::Approx(10.0f));
    CHECK(items[0].y == doctest::Approx(20.0f));
    CHECK(items[0].w == doctest::Approx(40.0f));
    CHECK(items[0].h == doctest::Approx(40.0f));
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
