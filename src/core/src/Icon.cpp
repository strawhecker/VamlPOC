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
Icon::Icon()
{
    ensure_icon_properties_registered();
}

VAML_CORE_EXPORT
SetResult Icon::set_icon_key(std::string value)
{
    return Set(PropertyId::of("IconKey", "Icon"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string Icon::icon_key() const
{
    return Get(PropertyId::of("IconKey", "Icon")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult Icon::set_source(std::string value)
{
    return Set(PropertyId::of("Source","Icon"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string Icon::source() const
{
    return Get(PropertyId::of("Source","Icon")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult Icon::set_tint_mode(std::int32_t value)
{
    return Set(PropertyId::of("TintMode","Icon"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Icon::tint_mode() const
{
    return Get(PropertyId::of("TintMode","Icon")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult Icon::set_foreground(std::shared_ptr<Brush> brush)
{
    if (!brush)
        brush = default_black_brush();
    return Set(PropertyId::of("Foreground","Icon"), Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Icon::foreground() const
{
    const Value v = Get(PropertyId::of("Foreground","Icon"));
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Icon::set_width(double value)
{
    return Set(PropertyId::of("Width","Icon"), Value::Double(value));
}

VAML_CORE_EXPORT
double Icon::width() const
{
    return Get(PropertyId::of("Width","Icon")).get<double>();
}

VAML_CORE_EXPORT
SetResult Icon::set_height(double value)
{
    return Set(PropertyId::of("Height","Icon"), Value::Double(value));
}

VAML_CORE_EXPORT
double Icon::height() const
{
    return Get(PropertyId::of("Height","Icon")).get<double>();
}

VAML_CORE_EXPORT
SetResult Icon::set_stretch(std::int32_t value)
{
    return Set(PropertyId::of("Stretch","Icon"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Icon::stretch() const
{
    return Get(PropertyId::of("Stretch","Icon")).get<std::int32_t>();
}

VAML_CORE_EXPORT
Size Icon::MeasureOverride(const Size& available)
{
    // The S400_1 real Icon algorithm: the icon's measured box is driven by the
    // Width/Height DPs (0 = auto) → the authored asset's natural extent (when
    // it resolves) or a bounded default. The base Measure finalizer then
    // applies the S123 infinity-aware stretch-vs-wrap rule, so the STRETCH DP
    // (None/Fill/Uniform/UniformToFill) governs the final box through the
    // alignment/measure contract (the render quad is emitted by the classifier
    // via the cached icon provider).
    //
    // The natural extent: when the control carries a Width/Height, the box uses
    // those (a bounded icon box). When either is 0 (auto), the asset's natural
    // size is NOT available at measure time (device-free core — the atlas slot
    // is a vulkan-side read); a DEFAULT 16px icon box stands in (the S400_1
    // nominal icon box), recorded NO-GAP — the asset's true authored extent is
    // resolved at RENDER by the cached provider + best-fit (S213_1) and the
    // final arranger clamps the box (the render never overflows the measured
    // slot the class-of-fits governs).
    const float w = static_cast<float>(width() > 0.0 ? width() : (std::isfinite(available.width) && available.width > 0.0f ? available.width : 16.0f));
    const float h = static_cast<float>(height() > 0.0 ? height() : (std::isfinite(available.height) && available.height > 0.0f ? available.height : 16.0f));
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
