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
#include <string>
#include <utility>
#include <vector>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
Polyline::Polyline()
{
    ensure_polyline_properties_registered();
}

VAML_CORE_EXPORT
SetResult Polyline::set_points(std::string points)
{
    auto* st = static_cast<PolylineState*>(state_.get());
    if (!st) { st = new PolylineState; state_.reset(st); }
    bool ok = false;
    st->points = parse_points(points, &ok);
    st->parsed = ok;
    InvalidateMeasure();
    InvalidateArrange();
    return SetResult::APPLIED;
}

VAML_CORE_EXPORT
const std::vector<std::pair<float, float>>& Polyline::points() const noexcept
{
    static const std::vector<std::pair<float, float>> kEmpty;
    const auto* st = static_cast<const PolylineState*>(state_.get());
    return st ? st->points : kEmpty;
}

VAML_CORE_EXPORT
bool Polyline::parsed() const noexcept
{
    const auto* st = static_cast<const PolylineState*>(state_.get());
    return st ? st->parsed : false;
}

VAML_CORE_EXPORT
Size Polyline::MeasureOverride(const Size& available)
{
    return MeasureShape(available);
}

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Polyline::defining_geometry() const
{
    // WPF Polyline.DefiningGeometry (Polyline.cs:92): the authored `Points` as an
    // OPEN PathGeometry (PathFigure IsClosed=false). The geometry is the same
    // figure stream as Polygon without the closing "Z"; the inherited
    // Shape.OnRender draws it with Fill + GetPen.
    const std::vector<std::pair<float, float>>& pts = points();
    if (pts.empty())
    {
        return nullptr;
    }
    std::string data = "M";
    for (std::size_t i = 0; i < pts.size(); ++i)
    {
        if (i != 0)
        {
            data += " L";
        }
        data += std::to_string(pts[i].first);
        data += ",";
        data += std::to_string(pts[i].second);
    }
    // No trailing "Z": Polyline is open (unlike Polygon).

    auto geometry = std::make_shared<PathGeometry>();
    (void)geometry->set_figures(data);
    return geometry;
}

} // namespace vaml
