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
#include "vaml/core/DrawingContext.h"    // S1591 — Ellipse::OnRender record surface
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
Ellipse::Ellipse()
{
    ensure_ellipse_properties_registered();
    // WPF `static Ellipse() { StretchProperty.OverrideMetadata(typeof(Ellipse),
    //     new FrameworkPropertyMetadata(Stretch.Fill)); }` (Ellipse.cs:31-34) — the
    // Ellipse's Stretch default is Fill, NOT the Shape base's None.
    register_property(
        PropertyKey(::vaml::ids::Shape::Stretch, ValueType::Int32,
                    ::vaml::ids::Shape::Stretch.owner(),
                    PropertyFlags::AffectsMeasure | PropertyFlags::AffectsArrange),
        PropertyMetadata::WithDefault(Value::Int32(static_cast<std::int32_t>(::vaml::Stretch::Fill)),
                                      PropertyFlags::AffectsMeasure | PropertyFlags::AffectsArrange));
}

// S1591 shape band de-duplication: Fill / Stroke / StrokeThickness accessors are
// INHERITED from Shape (WPF Ellipse.cs declares no fill/stroke members). Ellipse
// overrides the layout trio + DefiningGeometry + RenderedGeometry +
// GeometryTransform + OnRender, exactly as Ellipse.cs does.

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Ellipse::rendered_geometry() const
{
    // WPF Ellipse.RenderedGeometry (Ellipse.cs:47-56): "For an Ellipse,
    // RenderedGeometry = defining geometry and GeometryTransform = Identity".
    return defining_geometry();
}

VAML_CORE_EXPORT
vaml::Matrix2D Ellipse::geometry_transform() const
{
    return vaml::Matrix2D::identity();   // Ellipse.cs:62-72
}

VAML_CORE_EXPORT
Size Ellipse::MeasureOverride(const Size& available)
{
    // WPF Ellipse.MeasureOverride (Ellipse.cs:81-109).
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
Size Ellipse::ArrangeOverride(Size finalSize)
{
    // WPF Ellipse.ArrangeOverride (Ellipse.cs:119-190) — the rectangle fits
    // finalSize under the Stretch mode, so the render transform is the identity.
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
std::shared_ptr<Geometry> Ellipse::defining_geometry() const
{
    // WPF Ellipse.DefiningGeometry (Ellipse.cs:158-169): Geometry.Empty when
    // _rect is empty, else EllipseGeometry(_rect).
    if (!rectSet_ || (rect_.width <= 0.0f && rect_.height <= 0.0f))
    {
        return nullptr;   // Geometry.Empty
    }
    auto geometry = std::make_shared<EllipseGeometry>();
    (void)geometry->set_center(Point{ rect_.x + rect_.width * 0.5f,
                                      rect_.y + rect_.height * 0.5f });
    (void)geometry->set_radius_x(static_cast<double>(rect_.width) * 0.5);
    (void)geometry->set_radius_y(static_cast<double>(rect_.height) * 0.5);
    return geometry;
}

VAML_CORE_EXPORT
void Ellipse::cache_defining_geometry()
{
    // WPF Ellipse.CacheDefiningGeometry (Ellipse.cs:207-212): a zero-extent rect
    // at the pen margin (the natural size is the stroke thickness).
    const double margin = get_stroke_thickness() / 2;
    rect_ = vaml::Rect{ static_cast<float>(margin), static_cast<float>(margin), 0.0f, 0.0f };
    rectSet_ = true;
}

VAML_CORE_EXPORT
Size Ellipse::get_natural_size() const
{
    // WPF Ellipse.GetNaturalSize (Ellipse.cs:223-227): (strokeThickness,
    // strokeThickness) — an Ellipse with no arranged box is just its pen.
    const double t = get_stroke_thickness();
    return Size{ static_cast<float>(t), static_cast<float>(t) };
}

VAML_CORE_EXPORT
vaml::Rect Ellipse::get_defining_geometry_bounds() const
{
    return rect_;   // Ellipse.cs:232-236
}

VAML_CORE_EXPORT
void Ellipse::OnRender(DrawingContext& drawingContext)
{
    // WPF Ellipse.OnRender (Ellipse.cs:180):
    //     if (!_rect.IsEmpty) { Pen pen = GetPen();
    //         drawingContext.DrawGeometry(Fill, pen, new EllipseGeometry(_rect)); }
    // The recorded geometry is expressed in WORLD coordinates (the sink's items are
    // root-space; the composition node localises them), so _rect (local) is
    // translated by the element's layout offset — the same convention Panel and
    // TickBar use.
    if (!rectSet_ || (rect_.width <= 0.0f && rect_.height <= 0.0f))
    {
        return;
    }
    const Point origin = layout_offset();
    EllipseGeometry geometry;
    (void)geometry.set_center(Point{ origin.x + rect_.x + rect_.width * 0.5f,
                                     origin.y + rect_.y + rect_.height * 0.5f });
    (void)geometry.set_radius_x(static_cast<double>(rect_.width) * 0.5);
    (void)geometry.set_radius_y(static_cast<double>(rect_.height) * 0.5);

    drawingContext.DrawGeometry(fill().get(), get_pen(), geometry);
}

} // namespace vaml
