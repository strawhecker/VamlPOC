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
Path::Path()
{
    ensure_path_properties_registered();
}

VAML_CORE_EXPORT
SetResult Path::set_data(std::string data)
{
    auto* st = static_cast<PathState*>(state_.get());
    if (!st)
    {
        st = new PathState; // owned by the element's state slot (S039)
        state_.reset(st);
    }
    std::string src;
    st->figures = vaml::parse_path_geometry(data, &src);
    st->dataSource = data;
    st->parsed = true;
    InvalidateMeasure();
    InvalidateArrange();
    return SetResult::APPLIED;
}

VAML_CORE_EXPORT
const std::string& Path::data_source() const noexcept
{
    static const std::string kEmpty;
    const auto* st = static_cast<const PathState*>(state_.get());
    return st ? st->dataSource : kEmpty;
}

VAML_CORE_EXPORT
bool Path::parsed() const noexcept
{
    const auto* st = static_cast<const PathState*>(state_.get());
    return st ? st->parsed : false;
}

VAML_CORE_EXPORT
SetResult Path::set_fill_rule(std::int32_t rule)
{
    return Set(::vaml::ids::Path::FillRule, Value::Int32(rule));
}

VAML_CORE_EXPORT
std::int32_t Path::fill_rule() const
{
    return Get(::vaml::ids::Path::FillRule).get<int>();
}

VAML_CORE_EXPORT
Size Path::MeasureOverride(const Size& available)
{
    return MeasureShape(available);
}

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Path::defining_geometry() const
{
    // WPF Path.DefiningGeometry (Path.cs:69): the parsed `Data` as a geometry.
    // Empty until authored (no Data => no figure stream => nothing to draw).
    if (!parsed())
    {
        return nullptr;
    }
    auto geometry = std::make_shared<PathGeometry>();
    (void)geometry->set_figures(data_source());
    return geometry;
}

} // namespace vaml
