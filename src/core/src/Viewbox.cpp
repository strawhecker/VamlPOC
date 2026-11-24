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
Viewbox::Viewbox()
{
    ensure_viewbox_properties_registered();
}

VAML_CORE_EXPORT
SetResult Viewbox::set_stretch(std::int32_t value)
{
    return Set(PropertyId::of("Stretch", "Viewbox"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Viewbox::stretch() const
{
    return Get(PropertyId::of("Stretch", "Viewbox")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult Viewbox::set_stretch_direction(std::int32_t value)
{
    return Set(PropertyId::of("StretchDirection", "Viewbox"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Viewbox::stretch_direction() const
{
    return Get(PropertyId::of("StretchDirection", "Viewbox")).get<std::int32_t>();
}

VAML_CORE_EXPORT
void Viewbox::set_content(std::unique_ptr<UIElement> child)
{
    // WPF-faithful single-content slot (mirrors Window/Border): replace any
    // prior. The parent OWNS its children (add_child wires the S121 parent
    // link); content_ is a NON-OWNING observer.
    if (!child)
    {
        InvalidateMeasure();
        InvalidateArrange();
        return;
    }
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
UIElement* Viewbox::content() const noexcept
{
    return content_;
}

VAML_CORE_EXPORT
Size Viewbox::MeasureOverride(const Size& available)
{
    // 11k-2 real Viewbox algorithm: measure the single content child at the
    // offered box and report its desired size (a scale-contain decorator sizes
    // to its content within the offered bounds). The base Measure finalizer
    // applies the S123 stretch-vs-wrap + the Stretch policy.
    if (content_)
    {
        content_->Measure(available);
        return content_->desired_size();
    }
    return Size{ 0.0f, 0.0f };
}

VAML_CORE_EXPORT
vaml::Size Viewbox::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    // Arrange the single content child to FILL the viewbox's final rect (the
    // Decorator scale-contain: the content child fills the box, scaled by the
    // S123 stretch policy). The base clip clips the child to the box.
    if (content_)
    {
        content_->Arrange(finalSlot);
    }
    return finalSize;
}

} // namespace vaml
