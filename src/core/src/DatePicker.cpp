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
DatePicker::DatePicker() { ensure_datepicker_properties_registered(); }

VAML_CORE_EXPORT
SetResult DatePicker::set_selected_date(std::int64_t v)
{
    InvalidateMeasure();
    return Set(PropertyId::of("SelectedDate","DatePicker"), Value::Int64(v));
}

VAML_CORE_EXPORT
std::int64_t DatePicker::selected_date() const { return Get(PropertyId::of("SelectedDate","DatePicker")).get<std::int64_t>(); }

VAML_CORE_EXPORT
SetResult DatePicker::set_display_date(std::int64_t v) { return Set(PropertyId::of("DisplayDate","DatePicker"), Value::Int64(v)); }

VAML_CORE_EXPORT
std::int64_t DatePicker::display_date() const { return Get(PropertyId::of("DisplayDate","DatePicker")).get<std::int64_t>(); }

VAML_CORE_EXPORT
SetResult DatePicker::set_is_drop_down_open(bool v) { return Set(PropertyId::of("IsDropDownOpen","DatePicker"), Value::Int32(v ? 1 : 0)); }

VAML_CORE_EXPORT
bool DatePicker::is_drop_down_open() const { return Get(PropertyId::of("IsDropDownOpen","DatePicker")).get<int>() != 0; }

VAML_CORE_EXPORT
Size DatePicker::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 140.0f;
    const float h = available.height > 0.0f ? std::min(available.height, 28.0f) : 28.0f;
    return Size{ w, h };
}

} // namespace vaml
