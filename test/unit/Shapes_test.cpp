// S482 (dep:S481) — Rectangle + Ellipse + Line shapes RESOLVED: REAL re-based
// UIElements with Fill/Stroke/StrokeThickness + Width/Height.
//
// Under test (headless):
//   1. The shape DP surfaces round-trip (Fill/Stroke/StrokeThickness/Width/Height).
//   2. Each shape measures to its Width/Height box (0 = a bounded default).
//   3. The classifier maps Rectangle/Ellipse/Line to MaterialKind::Solid (the
//      fill/stroke box; Ellipse's CURVED outline is the S209/S649
//      continuation, recorded NO-GAP not silent).

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/Element.h"

#include <memory>

using vaml::Rectangle;
using vaml::Ellipse;
using vaml::Line;
using vaml::SolidColorBrush;

TEST_CASE("S1591: the WPF Shape DP surface is REAL — Stretch + the stroke cosmetics")
{
    // WPF Shape.cs:41-330 — the Stretch DP + the 8 stroke cosmetic DPs, with the
    // WPF defaults/ordinals. Every one is a live (name, owner="Shape") DP here.
    Rectangle r;
    // WPF `static Rectangle()` OverrideMetadata -> Stretch default Fill (1).
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stretch())).ShouldBe(1));
    (void)r.set_stretch(vaml::Stretch::Uniform);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stretch())).ShouldBe(2));
    (void)r.set_stretch(vaml::Stretch::None);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stretch())).ShouldBe(0));

    // An Ellipse's Stretch default is Fill too (Ellipse.cs:31-34).
    Ellipse e;
    SHOULD(ShouldlyIntegral(static_cast<int>(e.stretch())).ShouldBe(1));

    // The cosmetic surface: WPF defaults Flat/Flat/Flat/Miter/10.0/0.0/empty.
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_start_line_cap())).ShouldBe(0));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_end_line_cap())).ShouldBe(0));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_dash_cap())).ShouldBe(0));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_line_join())).ShouldBe(0));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_miter_limit())).ShouldBe(10));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_dash_offset())).ShouldBe(0));
    SHOULD(ShouldlyIntegral(r.stroke_dash_array().count()).ShouldBe(0u));

    (void)r.set_stroke_start_line_cap(vaml::PenLineCap::Round);
    (void)r.set_stroke_end_line_cap(vaml::PenLineCap::Square);
    (void)r.set_stroke_dash_cap(vaml::PenLineCap::Triangle);
    (void)r.set_stroke_line_join(vaml::PenLineJoin::Bevel);
    (void)r.set_stroke_miter_limit(4.0);
    (void)r.set_stroke_dash_offset(1.5);
    (void)r.set_stroke_dash_array(vaml::DoubleCollection{ { 2.0, 1.0 } });
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_start_line_cap())).ShouldBe(2));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_end_line_cap())).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_dash_cap())).ShouldBe(3));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_line_join())).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_miter_limit())).ShouldBe(4));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_dash_offset() * 10.0)).ShouldBe(15));
    SHOULD(ShouldlyIntegral(r.stroke_dash_array().count()).ShouldBe(2u));

    // GetPen carries every cosmetic member (WPF Shape.GetPen, Shape.cs:468-508).
    auto stroke = std::make_shared<SolidColorBrush>();
    (void)stroke->set_color(vaml::Color{ 1, 2, 3, 255 });
    (void)r.set_stroke(stroke);
    (void)r.set_stroke_thickness(2.0);
    r.Measure(vaml::Size{ 40.0f, 30.0f });
    r.Arrange(vaml::Rect{ 0.0f, 0.0f, 40.0f, 30.0f });
    // RenderedGeometry / GeometryTransform (Shape.cs:58-104) are live.
    SHOULD(ShouldlyIntegral(r.rendered_geometry() != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(r.geometry_transform().is_identity() ? 1 : 0).ShouldBe(1));
}

TEST_CASE("S482: Rectangle DP surface round-trips + measures to its box")
{
    Rectangle r;
    // S643b-1: Fill/Stroke are Brush OBJECTs.
    auto fill = std::make_shared<SolidColorBrush>();
    (void)fill->set_color(vaml::Color{ 3, 3, 3, 255 });
    auto stroke = std::make_shared<SolidColorBrush>();
    (void)stroke->set_color(vaml::Color{ 4, 4, 4, 255 });
    (void)r.set_fill(fill);
    (void)r.set_stroke(stroke);
    (void)r.set_stroke_thickness(2.0);
    (void)r.set_width(80.0);
    (void)r.set_height(30.0);
    SHOULD(ShouldlyIntegral(r.fill() == fill).ShouldBe(1));
    SHOULD(ShouldlyIntegral(r.stroke() == stroke).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stroke_thickness() == 2.0)).ShouldBe(1));
    // An UNBOUNDED offer (Size::Infinite) lets the intrinsic DP box survive
    // (the S123 wrap rule — a bounded offer would stretch a default-Stretch
    // element to fill it).
    r.Measure(vaml::Size::Infinite());
    SHOULD(ShouldlyIntegral(static_cast<int>(r.desired_size().width == 80.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.desired_size().height == 30.0f)).ShouldBe(1));
}

TEST_CASE("S482: Ellipse + Line measure to their boxes; Line honors StrokeThickness")
{
    Ellipse e;
    auto eFill = std::make_shared<SolidColorBrush>();
    (void)eFill->set_color(vaml::Color{ 2, 2, 2, 255 });
    (void)e.set_fill(eFill);
    e.Measure(vaml::Size::Infinite());
    // WPF Ellipse.GetNaturalSize (Ellipse.cs:223-227) = (strokeThickness,
    // strokeThickness). An UNSTROKED Ellipse therefore has a ZERO natural size
    // (it has no authored box of its own — MeasureShape no longer invents one),
    // exactly as WPF reports it.
    SHOULD(ShouldlyIntegral(static_cast<int>(e.desired_size().width == 0.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(e.desired_size().height == 0.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(e.fill() == eFill).ShouldBe(1));
    // Authored StrokeThickness -> the natural size IS that thickness.
    (void)e.set_stroke(eFill);
    (void)e.set_stroke_thickness(6.0);
    e.Measure(vaml::Size::Infinite());
    SHOULD(ShouldlyIntegral(static_cast<int>(e.desired_size().width == 6.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(e.desired_size().height == 6.0f)).ShouldBe(1));

    Line ln;
    auto lStroke = std::make_shared<SolidColorBrush>();
    (void)lStroke->set_color(vaml::Color{ 9, 9, 9, 255 });
    (void)ln.set_stroke(lStroke);
    (void)ln.set_stroke_thickness(3.0);
    ln.Measure(vaml::Size::Infinite());
    // A default Line uses the stroke thickness for the rule's cross extent.
    SHOULD(ShouldlyIntegral(static_cast<int>(ln.desired_size().height == 3.0f)).ShouldBe(true));
    SHOULD(ShouldlyIntegral(ln.stroke() == lStroke).ShouldBe(1));
}
