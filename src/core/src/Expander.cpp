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
Expander::Expander()
{
    ensure_expander_properties_registered();
}

VAML_CORE_EXPORT
SetResult Expander::set_header(std::string value)
{
    return Set(PropertyId::of("Header","Expander"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string Expander::header() const
{
    return Get(PropertyId::of("Header","Expander")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult Expander::set_is_expanded(std::int32_t value)
{
    const int v = value ? 1 : 0;
    SetResult result = Set(PropertyId::of("IsExpanded","Expander"), Value::Int32(v));
    // S829 (WPF AffectsMeasure/Arrange): expanding/collapsing shows or hides the
    // content child, changing this element's DesiredSize + layout. Invalidate so
    // the S829 clean-element early-out recomputes rather than returning a stale
    // cached DesiredSize at an unchanged constraint.
    InvalidateMeasure();
    InvalidateArrange();
    return result;
}

VAML_CORE_EXPORT
bool Expander::is_expanded() const
{
    return Get(PropertyId::of("IsExpanded","Expander")).get<int>() != 0;
}

VAML_CORE_EXPORT
void Expander::set_content(std::unique_ptr<UIElement> child)
{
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
UIElement* Expander::content() const noexcept
{
    return content_;
}

VAML_CORE_EXPORT
Size Expander::MeasureOverride(const Size& available)
{
    // The S485 real Expander: when IsExpanded, measure the content child below
    // the header band; when collapsed, only the header (content hidden). The
    // classifier draws the container fill (Solid) at the arranged rect.
    const float innerH = is_expanded() && available.height > 0.0f
                             ? std::max(0.0f, available.height - 24.0f)
                             : 0.0f;
    vaml::Size inner{ std::isfinite(available.width) && available.width > 0.0f ? available.width : 0.0f, innerH };
    if (content_ && is_expanded())
        content_->Measure(inner);
    const float cw = content_ && is_expanded() ? content_->desired_size().width : 0.0f;
    const float ch = content_ && is_expanded() ? content_->desired_size().height : 0.0f;
    const float headerH = is_expanded() ? 24.0f : 24.0f;
    return Size{ std::max(0.0f, cw), std::max(0.0f, ch + headerH) };
}

VAML_CORE_EXPORT
vaml::Size Expander::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (!content_ || !is_expanded())
        return finalSize; // collapsed: the content is hidden (the classifier draws only the header)
    const float headerH = 24.0f;
    const float ch = std::max(0.0f, finalSlot.height - headerH);
    content_->Arrange(vaml::Rect{ finalSlot.x, finalSlot.y + headerH, finalSlot.width, ch });
    return finalSize;
}

} // namespace vaml
