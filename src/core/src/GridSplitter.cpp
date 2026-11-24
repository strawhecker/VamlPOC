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
GridSplitter::GridSplitter()
{
    ensure_gridsplitter_properties_registered();
}

VAML_CORE_EXPORT
SetResult GridSplitter::set_resize_direction(std::int32_t value)
{
    return Set(PropertyId::of("ResizeDirection","GridSplitter"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t GridSplitter::resize_direction() const
{
    return Get(PropertyId::of("ResizeDirection","GridSplitter")).get<int>();
}

VAML_CORE_EXPORT
SetResult GridSplitter::set_resize_behavior(std::int32_t value)
{
    return Set(PropertyId::of("ResizeBehavior","GridSplitter"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t GridSplitter::resize_behavior() const
{
    return Get(PropertyId::of("ResizeBehavior","GridSplitter")).get<int>();
}

VAML_CORE_EXPORT
SetResult GridSplitter::set_drag_increment(double value)
{
    return Set(PropertyId::of("DragIncrement","GridSplitter"), Value::Double(value));
}

VAML_CORE_EXPORT
double GridSplitter::drag_increment() const
{
    return Get(PropertyId::of("DragIncrement","GridSplitter")).get<double>();
}

VAML_CORE_EXPORT
SetResult GridSplitter::set_keyboard_increment(double value)
{
    return Set(PropertyId::of("KeyboardIncrement","GridSplitter"), Value::Double(value));
}

VAML_CORE_EXPORT
double GridSplitter::keyboard_increment() const
{
    return Get(PropertyId::of("KeyboardIncrement","GridSplitter")).get<double>();
}

VAML_CORE_EXPORT
vaml::GridLength GridSplitter::drag_resize_track(vaml::GridLength current, double delta)
{
    // The S174-composition spirit: a resize is a CONSTANT-TIME destination-rect
    // mapping — the track length becomes the resolved length + delta, carried
    // back as a Pixel length (zero object churn, no re-allocation). An Auto
    // track's current length is its resolved 0 baseline; a Star track's weight
    // is folded with the delta into the resolved pixel length.
    float base = 0.0f;
    switch (current.unitType)
    {
        case GridUnitType::Pixel: base = current.value; break;
        case GridUnitType::Auto:  base = 0.0f;          break;
        case GridUnitType::Star:  base = current.value; break;
    }
    const float step = static_cast<float>(drag_increment() > 0.0 ? drag_increment() : 1.0);
    const float snapped = static_cast<float>(std::round(delta / step)) * step;
    const float newLen = std::max(0.0f, base + snapped);
    return GridLength{ GridUnitType::Pixel, newLen };
}

VAML_CORE_EXPORT
Size GridSplitter::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 6.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 6.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
