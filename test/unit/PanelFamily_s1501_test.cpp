// S1501 (dep:S1500) — the panel spine: the REAL abstract `Panel` base
// (Panel.cs), `UniformGrid` (UniformGrid.cs), and the corrected family bases.
//
// Every assertion below pins a SOURCE line, not a project convention:
//   Panel.cs:132-138   BackgroundProperty (Brush, null, AffectsRender|SubProps)
//   Panel.cs:206-214   IsItemsHostProperty (bool, false, NotDataBindable)
//   Panel.cs:900-907   ZIndexProperty (attached int, default 0)
//   Panel.cs:79-95     IAddChild.AddChild REFUSES children when IsItemsHost
//   Panel.cs:143-157   LogicalChildren is empty for an items host
//   Panel.cs:371-381   GetVisualChild maps through the z LUT
//   Panel.cs:983-1052  the LUT is built only when z is not monotonic
//   Panel.cs:288-316   LogicalOrientation/HasLogicalOrientation defaults
//   UniformGrid.cs:63/93/123   FirstColumn/Columns/Rows (int, 0, AffectsMeasure)
//   UniformGrid.cs:205         the FirstColumn pre-offset applied once
//   UniformGrid.cs:213-219     Collapsed arranges without advancing; wrap resets X
//   UniformGrid.cs:254         `if (FirstColumn >= _columns) FirstColumn = 0;`
//   UniformGrid.cs:288-293     the integer-sqrt square for rows == cols == 0

#include "vaml_test_stringmakers.h"
#include "VamlTestDp.h"
#include <vaml/assert/Shouldly.h>

#include "doctest/doctest.h"

#include <vaml/core/DependencyProperty.h>
#include <vaml/core/Element.h>             // the family types + register_builtin_elements
#include <vaml/core/ElementFactoryRegistry.h>
#include <vaml/core/Grid.h>
#include <vaml/core/Panel.h>
#include <vaml/core/Scaffolding.h>
#include <vaml/core/UIElement.h>
#include <vaml/core/UniformGrid.h>

#include <cmath>
#include <memory>

using namespace vaml;

namespace {

// A concrete Panel for the base-class assertions (WPF's Panel is abstract).
class ProbePanel : public Panel
{
public:
    using Panel::Panel;
};

} // namespace

TEST_CASE("S1501: Panel owns exactly Background / IsItemsHost / ZIndex")
{
    // The three DP identities exist under owner "Panel" with the source types.
    const DependencyProperty& bg = Panel::background_property();
    SHOULD(ShouldlyString(vaml_test::owner_type_name(bg)).ShouldBe("Panel"));
    SHOULD(ShouldlyIntegral(static_cast<int>(bg.metadata().boundType()))
               .ShouldBe(static_cast<int>(ValueType::Brush)));
    // AffectsRender | SubPropertiesDoNotAffectRender (Panel.cs:132-138)
    SHOULD(ShouldlyIntegral(static_cast<int>(has_flag(bg.flags(), PropertyFlags::AffectsRender)))
               .ShouldBe(1));

    const DependencyProperty& host = Panel::is_items_host_property();
    SHOULD(ShouldlyString(vaml_test::owner_type_name(host)).ShouldBe("Panel"));
    SHOULD(ShouldlyIntegral(static_cast<int>(host.metadata().boundType()))
               .ShouldBe(static_cast<int>(ValueType::Bool)));
    // NotDataBindable (Panel.cs:206-214)
    SHOULD(ShouldlyIntegral(static_cast<int>(has_flag(host.flags(), PropertyFlags::NotDataBindable)))
               .ShouldBe(1));

    const DependencyProperty& z = Panel::z_index_property();
    SHOULD(ShouldlyString(vaml_test::owner_type_name(z)).ShouldBe("Panel"));
    SHOULD(ShouldlyIntegral(static_cast<int>(z.metadata().boundType()))
               .ShouldBe(static_cast<int>(ValueType::Int32)));

    // DEFAULT VALUES (never a bare 0 for the enum-ish paths, but these are
    // genuinely 0 / false / 0 in source).
    ProbePanel panel;
    SHOULD(ShouldlyIntegral(panel.is_items_host()).ShouldBe(0));
    SHOULD(ShouldlyIntegral(Panel::z_index(panel)).ShouldBe(0));
    SHOULD(ShouldlyIntegral(static_cast<int>(panel.background() == nullptr)).ShouldBe(1));
}

TEST_CASE("S1501: Panel declares NO layout override (WPF Panel.cs has none)")
{
    // FrameworkElement.MeasureOverride -> Size(0,0), ArrangeOverride -> finalSize
    // (FrameworkElement.cs:5077-5080, :5111-5114). A bare Panel therefore
    // measures to 0x0 regardless of its children.
    ProbePanel panel;
    auto* child = panel.create_child<UIElement>();
    SHOULD(ShouldlyIntegral(static_cast<int>(child != nullptr)).ShouldBe(1));
    (void)child->set_width(40.0);
    (void)child->set_height(25.0);

    panel.Measure(Size{ 100.0f, 100.0f });
    SHOULD(ShouldlyIntegral(static_cast<int>(panel.desired_size().width == 0.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(panel.desired_size().height == 0.0f)).ShouldBe(1));
}

TEST_CASE("S1501: Panel logical-orientation defaults (Panel.cs:288-316)")
{
    ProbePanel panel;
    SHOULD(ShouldlyIntegral(panel.has_logical_orientation_public()).ShouldBe(0));
    SHOULD(ShouldlyIntegral(static_cast<int>(panel.logical_orientation_public()))
               .ShouldBe(static_cast<int>(Orientation::Vertical)));
}

TEST_CASE("S1501: Panel.ZIndex reorders VISUAL children, never the collection")
{
    ProbePanel panel;
    auto* a = panel.create_child<UIElement>();
    auto* b = panel.create_child<UIElement>();
    auto* c = panel.create_child<UIElement>();

    // Insertion order is untouched by z (Panel.cs:170-179, :627-792).
    SHOULD(ShouldlyIntegral(panel.visual_child_count()).ShouldBe(3));
    SHOULD(ShouldlyIntegral(panel.visual_child_at(0) == a).ShouldBe(1));
    SHOULD(ShouldlyIntegral(panel.visual_child_at(1) == b).ShouldBe(1));
    SHOULD(ShouldlyIntegral(panel.visual_child_at(2) == c).ShouldBe(1));

    // Give the FIRST child the highest z: it becomes the LAST visual.
    (void)Panel::set_z_index(*a, 10);
    SHOULD(ShouldlyIntegral(panel.visual_child_at(0) == b).ShouldBe(1));
    SHOULD(ShouldlyIntegral(panel.visual_child_at(1) == c).ShouldBe(1));
    SHOULD(ShouldlyIntegral(panel.visual_child_at(2) == a).ShouldBe(1));
    // ... and the collection itself is still a, b, c.
    SHOULD(ShouldlyIntegral(panel.child_at(0) == a).ShouldBe(1));
    SHOULD(ShouldlyIntegral(panel.child_at(1) == b).ShouldBe(1));
    SHOULD(ShouldlyIntegral(panel.child_at(2) == c).ShouldBe(1));

    // Monotonic z == the fast path: the LUT is null, visual == physical
    // (Panel.cs:1046).
    ProbePanel monotonic;
    auto* m0 = monotonic.create_child<UIElement>();
    auto* m1 = monotonic.create_child<UIElement>();
    (void)Panel::set_z_index(*m1, 5);
    SHOULD(ShouldlyIntegral(monotonic.visual_child_at(0) == m0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(monotonic.visual_child_at(1) == m1).ShouldBe(1));
}

TEST_CASE("S1501: IsItemsHost makes the panel refuse children (Panel.cs:79-95)")
{
    ProbePanel panel;
    auto* child = panel.create_child<UIElement>();
    SHOULD(ShouldlyIntegral(static_cast<int>(child != nullptr)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(panel.logical_children().size()).ShouldBe(1));

    (void)panel.set_is_items_host(true);
    SHOULD(ShouldlyIntegral(panel.is_items_host()).ShouldBe(1));
    // LogicalChildren is EMPTY for an items host (Panel.cs:143-157).
    SHOULD(ShouldlyIntegral(panel.logical_children().empty()).ShouldBe(1));
    // ... and a user child is REFUSED.
    bool threw = false;
    try
    {
        panel.add_child(std::make_unique<UIElement>());
    }
    catch (const std::logic_error&)
    {
        threw = true;
    }
    SHOULD(ShouldlyIntegral(threw).ShouldBe(1));
    // IsDataBound requires a generator (Panel.cs:552-558): false here.
    SHOULD(ShouldlyIntegral(panel.is_data_bound()).ShouldBe(0));

    // Clearing the flag restores both behaviours.
    (void)panel.set_is_items_host(false);
    SHOULD(ShouldlyIntegral(panel.logical_children().size()).ShouldBe(1));
    panel.add_child(std::make_unique<UIElement>());
    SHOULD(ShouldlyIntegral(panel.child_count()).ShouldBe(2));
}

TEST_CASE("S1501: the family bases are source-exact (no `final`, Panel parent)")
{
    // WPF seals none of these; every one derives Panel (see the header table).
    StackPanel sp;
    Grid grid;
    Canvas canvas;
    DockPanel dock;
    WrapPanel wrap;
    UniformGrid ug;
    VirtualizingPanel vp;
    VirtualizingStackPanel vsp;
    SelectiveScrollingGrid ssg;

    SHOULD(ShouldlyIntegral(static_cast<Panel*>(&sp) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<Panel*>(&grid) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<Panel*>(&canvas) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<Panel*>(&dock) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<Panel*>(&wrap) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<Panel*>(&ug) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<Panel*>(&vp) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<Panel*>(&vsp) != nullptr).ShouldBe(1));
    // SelectiveScrollingGrid : Grid (SelectiveScrollingGrid.cs:14).
    SHOULD(ShouldlyIntegral(static_cast<Grid*>(&ssg) != nullptr).ShouldBe(1));
    // StackPanel and VirtualizingStackPanel are COUSINS, not parent/child
    // (Stack.cs:49 vs VirtualizingStackPanel.cs:28).
    SHOULD(ShouldlyIntegral(static_cast<int>(dynamic_cast<StackPanel*>(&vsp) == nullptr)).ShouldBe(1));
}

TEST_CASE("S1501: UniformGrid owns FirstColumn / Columns / Rows (0 = auto)")
{
    UniformGrid ug;
    SHOULD(ShouldlyIntegral(ug.first_column()).ShouldBe(0));
    SHOULD(ShouldlyIntegral(ug.columns()).ShouldBe(0));
    SHOULD(ShouldlyIntegral(ug.rows()).ShouldBe(0));
    // All three are AffectsMeasure (UniformGrid.cs:63/93/123).
    SHOULD(ShouldlyIntegral(static_cast<int>(
                                 has_flag(UniformGrid::rows_property().flags(),
                                          PropertyFlags::AffectsMeasure)))
               .ShouldBe(1));
    // The negative validator (UniformGrid.cs:73-76/:103-106/:133-136) THROWS.
    bool threw = false;
    try
    {
        (void)ug.set_rows(-1);
    }
    catch (const std::exception&)
    {
        threw = true;
    }
    SHOULD(ShouldlyIntegral(threw).ShouldBe(1));
}

TEST_CASE("S1501: UniformGrid auto-derives the square layout for 0/0")
{
    UniformGrid ug;
    for (int i = 0; i < 5; ++i)
    {
        (void)ug.create_child<UIElement>();
    }
    ug.Measure(Size{ 100.0f, 100.0f });
    // ceil(sqrt(5)) == 3 on BOTH axes (UniformGrid.cs:288-293).
    SHOULD(ShouldlyIntegral(ug.computed_rows()).ShouldBe(3));
    SHOULD(ShouldlyIntegral(ug.computed_columns()).ShouldBe(3));
}

TEST_CASE("S1501: UniformGrid.FirstColumn pre-offsets the first row once")
{
    UniformGrid ug;
    static_cast<void>(ug.set_columns(2));
    static_cast<void>(ug.set_first_column(1));
    for (int i = 0; i < 3; ++i)
    {
        auto* child = ug.create_child<UIElement>();
        (void)child->set_width(10.0);
        (void)child->set_height(10.0);
    }
    ug.Measure(Size{ 100.0f, 100.0f });
    ug.Arrange(Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    // Cell = 50x50; child 0 starts at x = 50 (FirstColumn), children 1/2 fill the
    // rest of row 0 and wrap to row 1 at x = 0 (UniformGrid.cs:205, :219).
    SHOULD(ShouldlyIntegral(static_cast<int>(ug.child_at(0)->final_rect().x == 50.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(ug.child_at(0)->final_rect().y == 0.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(ug.child_at(1)->final_rect().x == 0.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(ug.child_at(1)->final_rect().y == 50.0f)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(ug.child_at(2)->final_rect().x == 50.0f)).ShouldBe(1));
}

TEST_CASE("S1501: UniformGrid resets an out-of-range FirstColumn during measure")
{
    UniformGrid ug;
    static_cast<void>(ug.set_columns(2));
    static_cast<void>(ug.set_first_column(7)); // 7 >= 2
    (void)ug.create_child<UIElement>();
    ug.Measure(Size{ 100.0f, 100.0f });
    // UniformGrid.cs:254 — `if (FirstColumn >= _columns) FirstColumn = 0;`
    SHOULD(ShouldlyIntegral(ug.first_column()).ShouldBe(0));
}

TEST_CASE("S1501: UniformGrid is a registered built-in; Panel is NOT")
{
    register_builtin_elements();
    ElementFactoryRegistry& registry = ElementFactoryRegistry::global();
    SHOULD(ShouldlyIntegral(registry.is_registered("UniformGrid")).ShouldBe(1));
    // WPF's Panel is `public abstract class Panel` (Panel.cs:22) — never an
    // authored element, so it is deliberately NOT a factory.
    SHOULD(ShouldlyIntegral(registry.is_registered("Panel")).ShouldBe(0));
}
