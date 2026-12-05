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
Polygon::Polygon()
{
    ensure_polygon_properties_registered();
}

VAML_CORE_EXPORT
SetResult Polygon::set_points(std::string points)
{
    auto* st = static_cast<PolygonState*>(state_.get());
    if (!st) { st = new PolygonState; state_.reset(st); }
    bool ok = false;
    st->points = parse_points(points, &ok);
    st->parsed = ok;
    InvalidateMeasure();
    InvalidateArrange();
    return SetResult::APPLIED;
}

VAML_CORE_EXPORT
const std::vector<std::pair<float, float>>& Polygon::points() const noexcept
{
    static const std::vector<std::pair<float, float>> kEmpty;
    const auto* st = static_cast<const PolygonState*>(state_.get());
    return st ? st->points : kEmpty;
}

VAML_CORE_EXPORT
bool Polygon::parsed() const noexcept
{
    const auto* st = static_cast<const PolygonState*>(state_.get());
    return st ? st->parsed : false;
}

VAML_CORE_EXPORT
SetResult Polygon::set_fill_rule(std::int32_t rule)
{
    return Set(::vaml::ids::Polygon::FillRule, Value::Int32(rule));
}

VAML_CORE_EXPORT
std::int32_t Polygon::fill_rule() const
{
    return Get(::vaml::ids::Polygon::FillRule).get<int>();
}

VAML_CORE_EXPORT
Size Polygon::MeasureOverride(const Size& available)
{
    return MeasureShape(available);
}

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Polygon::defining_geometry() const
{
    // WPF Polygon.DefiningGeometry (Polygon.cs:92): the authored `Points` as a
    // CLOSED PathGeometry (PathFigure IsClosed=true, IsFilled=true). The parsed
    // point list is re-expressed as an equivalent MiniLanguage stream so the ONE
    // path parser builds the figure set (no second geometry authority).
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
    data += " Z";   // Polygon closes its figure (WPF IsClosed=true)

    auto geometry = std::make_shared<PathGeometry>();
    (void)geometry->set_figures(data);
    return geometry;
}

} // namespace vaml
