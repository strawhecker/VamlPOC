#include "vaml/core/Element.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/Element.h"
#include "vaml/core/ControlTemplate.h"   // S364/S365 — the Button's default template + visual states
#include "vaml/core/ContentPresenter.h"  // S500 — the per-item ContentPresenter host
#include "vaml/core/DataTemplate.h"      // S500 — the authored per-item DataTemplate
#include "vaml/core/Scaffolding.h"       // S550 — derived-base + scaffolding types (item/header/presenter/panel)
#include "vaml/core/EventTriggerBehavior.h" // S502 — the interactivity EventTrigger (authorable element)
#include "vaml/core/InvokeCommandAction.h"  // S502 — the InvokeCommandAction (authorable element)
#include "vaml/core/BindingExpression.h" // S500 — per-item live binding intents
#include "vaml/core/Brush.h"             // S453 — SolidColorBrush (authored resource type)
#include "vaml/core/VectorDrawing.h"     // 11k-4 — the vector/drawing/geometry resource types
#include "vaml/core/Viewport3D.h"        // 11n-5 — the 3D scene root + camera family
#include "vaml/core/Geometry3D.h"        // 11n-5 — Geometry3D / MeshGeometry3D
#include "vaml/core/Model3D.h"           // 11n-5 — Model3D / GeometryModel3D / Model3DGroup
#include "vaml/core/Visual3D.h"          // 11n-5 — Visual3D / ModelVisual3D
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/FocusManager.h"      // S325/S402 — KeyCode (the TextBox edits on)
#include "vaml/core/Geometry.h"
#include "vaml/core/DrawingContext.h"    // S1591 — Rectangle::OnRender record surface
#include "vaml/core/GridLength.h"
#include "vaml/core/LayoutSlot.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/ResourceDictionary.h" // 11j-2 — ResourceDictionaryHolder owns a ResourceDictionary
#include "vaml/core/RoutedEvent.h"       // S320/S321 — ClickEvent (the Button's routed event)
#include "vaml/core/Style.h"             // S453/S454 — Style (authored resource type)
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
Rectangle::Rectangle()
{
    ensure_rectangle_properties_registered();
    // WPF `static Rectangle() { StretchProperty.OverrideMetadata(typeof(Rectangle),
    //     new FrameworkPropertyMetadata(Stretch.Fill)); }` (Rectangle.cs:30-33).
    register_property(
        PropertyKey(::vaml::ids::Shape::Stretch, ValueType::Int32,
                    ::vaml::ids::Shape::Stretch.owner(),
                    PropertyFlags::AffectsMeasure | PropertyFlags::AffectsArrange),
        PropertyMetadata::WithDefault(Value::Int32(static_cast<std::int32_t>(::vaml::Stretch::Fill)),
                                      PropertyFlags::AffectsMeasure | PropertyFlags::AffectsArrange));
}

// S1591 shape band de-duplication: Fill / Stroke / StrokeThickness accessors are
// INHERITED from Shape (WPF Rectangle.cs declares only RadiusX/RadiusY). Only
// the Rectangle-owned radius accessors remain here.

VAML_CORE_EXPORT
SetResult Rectangle::set_radius_x(double value)
{
    return Set(::vaml::ids::Rectangle::RadiusX, Value::Double(value));
}

VAML_CORE_EXPORT
double Rectangle::radius_x() const
{
    return Get(::vaml::ids::Rectangle::RadiusX).get<double>();
}

VAML_CORE_EXPORT
SetResult Rectangle::set_radius_y(double value)
{
    return Set(::vaml::ids::Rectangle::RadiusY, Value::Double(value));
}

VAML_CORE_EXPORT
double Rectangle::radius_y() const
{
    return Get(::vaml::ids::Rectangle::RadiusY).get<double>();
}

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Rectangle::rendered_geometry() const
{
    // WPF Rectangle.RenderedGeometry (Rectangle.cs:85-96):
    //     return new RectangleGeometry(_rect, RadiusX, RadiusY);
    // The default RadiusX/RadiusY are 0, so this IS the defining geometry; the
    // rounded variant is the same primitive the OnRender path draws as a
    // rounded-rect (Rectangle.cs:230). Geometry identity is preserved here.
    return defining_geometry();
}

VAML_CORE_EXPORT
vaml::Matrix2D Rectangle::geometry_transform() const
{
    return vaml::Matrix2D::identity();   // Rectangle.cs:99-115
}

VAML_CORE_EXPORT
Size Rectangle::MeasureOverride(const Size& available)
{
    // WPF Rectangle.MeasureOverride (Rectangle.cs:119-147).
    if (stretch() == ::vaml::Stretch::UniformToFill)
    {
        double width = static_cast<double>(available.width);
        double height = static_cast<double>(available.height);
        const bool infW = !std::isfinite(width);
        const bool infH = !std::isfinite(height);
        if (infW && infH)
        {
            return get_natural_size();
        }
        if (infW || infH)
        {
            width = std::min(width, height);
        }
        else
        {
            width = std::max(width, height);
        }
        return Size{ static_cast<float>(width), static_cast<float>(width) };
    }
    return get_natural_size();
}

VAML_CORE_EXPORT
Size Rectangle::ArrangeOverride(Size finalSize)
{
    // WPF Rectangle.ArrangeOverride (Rectangle.cs:157-203).
    const double penThickness = get_stroke_thickness();
    const double margin = penThickness / 2;
    double w = std::max(0.0, static_cast<double>(finalSize.width) - penThickness);
    double h = std::max(0.0, static_cast<double>(finalSize.height) - penThickness);

    switch (stretch())
    {
        case ::vaml::Stretch::None:
            w = 0.0;
            h = 0.0;
            break;
        case ::vaml::Stretch::Fill:
            break;
        case ::vaml::Stretch::Uniform:
            if (w > h) { w = h; } else { h = w; }
            break;
        case ::vaml::Stretch::UniformToFill:
            if (w < h) { w = h; } else { h = w; }
            break;
    }

    rect_ = vaml::Rect{ static_cast<float>(margin), static_cast<float>(margin),
                        static_cast<float>(w), static_cast<float>(h) };
    rectSet_ = true;
    return finalSize;
}

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Rectangle::defining_geometry() const
{
    // WPF Rectangle.DefiningGeometry (Rectangle.cs:205-212):
    //     return new RectangleGeometry(_rect, RadiusX, RadiusY);
    if (!rectSet_)
    {
        return nullptr;
    }
    auto geometry = std::make_shared<RectangleGeometry>();
    (void)geometry->set_rect(std::to_string(rect_.x) + "," + std::to_string(rect_.y) + "," +
                             std::to_string(rect_.width) + "," + std::to_string(rect_.height));
    return geometry;
}

VAML_CORE_EXPORT
void Rectangle::cache_defining_geometry()
{
    // WPF Rectangle.CacheDefiningGeometry (Rectangle.cs:236-241).
    const double margin = get_stroke_thickness() / 2;
    rect_ = vaml::Rect{ static_cast<float>(margin), static_cast<float>(margin), 0.0f, 0.0f };
    rectSet_ = true;
}

VAML_CORE_EXPORT
Size Rectangle::get_natural_size() const
{
    // WPF Rectangle.GetNaturalSize (Rectangle.cs:247-251).
    const double t = get_stroke_thickness();
    return Size{ static_cast<float>(t), static_cast<float>(t) };
}

VAML_CORE_EXPORT
vaml::Rect Rectangle::get_defining_geometry_bounds() const
{
    return rect_;   // Rectangle.cs:256-259
}

VAML_CORE_EXPORT
void Rectangle::OnRender(DrawingContext& drawingContext)
{
    // WPF Rectangle.OnRender (Rectangle.cs:230), verbatim:
    //     Pen pen = GetPen();
    //     drawingContext.DrawRoundedRectangle(Fill, pen, _rect, RadiusX, RadiusY);
    // _rect is the arranged drawable box (pen-inset by ArrangeOverride); RadiusX/
    // RadiusY == 0 (the default) yields the identical sharp-cornered primitive
    // through the same DrawRoundedRectangle call, exactly as WPF routes both cases.
    // The recorded rect is WORLD-space (the sink's items are root-space), so the
    // element's layout offset translates the local _rect (the Panel/TickBar
    // convention).
    if (!rectSet_)
    {
        return;
    }
    const Point origin = layout_offset();
    const Rect rect{ origin.x + rect_.x, origin.y + rect_.y, rect_.width, rect_.height };
    drawingContext.DrawRoundedRectangle(fill().get(), get_pen(), rect, radius_x(), radius_y());
}

} // namespace vaml
