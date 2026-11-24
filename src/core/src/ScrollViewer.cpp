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
ScrollViewer::ScrollViewer()
{
    (void)RoutedEvent::registered("ScrollChanged", RouteEventDirection::Bubble);
}

VAML_CORE_EXPORT
SetResult ScrollViewer::set_vertical_offset(double v)
{
    const double scrollable = scrollable_height();
    const double clamped = std::clamp(v, 0.0, scrollable);
    if (vertical_ == clamped)
        return vaml::SetResult::NO_CHANGE;
    vertical_ = clamped;
    onScrollChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::RoutedEvent::registered("\1", vaml::RouteEventDirection::Bubble),
               args);
    return vaml::SetResult::APPLIED;
}

VAML_CORE_EXPORT
double ScrollViewer::vertical_offset() const { return vertical_; }

VAML_CORE_EXPORT
SetResult ScrollViewer::set_horizontal_offset(double v)
{
    if (horizontal_ == v)
        return vaml::SetResult::NO_CHANGE;
    horizontal_ = std::max(0.0, v);
    onScrollChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::RoutedEvent::registered("\1", vaml::RouteEventDirection::Bubble),
               args);
    return vaml::SetResult::APPLIED;
}

VAML_CORE_EXPORT
double ScrollViewer::horizontal_offset() const { return horizontal_; }

VAML_CORE_EXPORT
void ScrollViewer::set_content_height(double h) { contentH_ = std::max(0.0, h); }

VAML_CORE_EXPORT
double ScrollViewer::content_height() const { return contentH_; }

VAML_CORE_EXPORT
double ScrollViewer::viewport_height() const { return std::max(0.0, static_cast<double>(ink_rect().height)); }

VAML_CORE_EXPORT
double ScrollViewer::scrollable_height() const { return std::max(0.0, contentH_ - viewport_height()); }

VAML_CORE_EXPORT
double ScrollViewer::scroll_by_vertical(double delta)
{
    const double target = vertical_ + delta;
    const double clamped = std::clamp(target, 0.0, scrollable_height());
    if (clamped != vertical_)
        (void)set_vertical_offset(clamped);
    return vertical_;
}

VAML_CORE_EXPORT
Rect ScrollViewer::clip_content(const Rect& content) const
{
    // The S124/S833 clip: the child content rect, translated by the current
    // vertical offset, intersected with the arranged viewport via the PURE value
    // op vaml::clip_to_bounds (the same rectangular clip the S208 renderer uses).
    //
    // S833 (dep:S832) point (2): the ScrollViewer still clips its viewport, but
    // the op is the pure value op — the *trigger* is what is conditional. A
    // viewport that FULLY shows its content clips NOTHING: when the offset
    // content is a subset of the viewport, clip_to_bounds returns it unchanged
    // (the fully-visible case degenerates to no clip), and a fully-hidden
    // content yields an empty zero-rect. The deeper per-content needs_clip re-key
    // of the ink/conditional model is S1017 (recorded, not pre-empted here).
    const vaml::Rect viewport = ink_rect(); // S841: the viewport is the element's INK box
    const Rect moved{ content.x - static_cast<float>(vertical_offset()),
                      content.y,
                      content.width,
                      content.height };
    return vaml::clip_to_bounds(moved, viewport);
}

VAML_CORE_EXPORT
void ScrollViewer::apply_offset(double /*newV*/, double /*newH*/) {}

VAML_CORE_EXPORT
Size ScrollViewer::MeasureOverride(const Size& available)
{
    // The S405 real ScrollViewer algorithm: the viewport is the arranged box
    // (the scrollable content beyond it is the S409_1 viewer draw). A
    // ScrollViewer measures to the viewport offer (or a bounded default).
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 200.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 120.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
