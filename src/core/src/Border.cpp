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
Border::Border()
{
    ensure_border_properties_registered();
}

VAML_CORE_EXPORT
SetResult Border::set_border_brush(std::shared_ptr<Brush> brush)
{
    if (!brush)
        brush = default_black_brush();
    return Set(PropertyId::of("BorderBrush","Border"), Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Border::border_brush() const
{
    const Value v = Get(PropertyId::of("BorderBrush","Border"));
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Border::set_border_thickness(vaml::Thickness value)
{
    return Set(PropertyId::of("BorderThickness","Border"), Value::Thickness(value));
}

VAML_CORE_EXPORT
vaml::Thickness Border::border_thickness() const
{
    return Get(PropertyId::of("BorderThickness","Border")).get<vaml::Thickness>();
}

VAML_CORE_EXPORT
SetResult Border::set_corner_radius(vaml::Thickness value)
{
    return Set(PropertyId::of("CornerRadius","Border"), Value::Thickness(value));
}

VAML_CORE_EXPORT
vaml::Thickness Border::corner_radius() const
{
    return Get(PropertyId::of("CornerRadius","Border")).get<vaml::Thickness>();
}

VAML_CORE_EXPORT
SetResult Border::set_padding(vaml::Thickness value)
{
    // 11s: Padding is re-added owner-qualified under Border's real WPF owner
    // (distinct from Control.Padding; see register_border_properties).
    return Set(PropertyId::of("Padding", "Border"), Value::Thickness(value));
}

VAML_CORE_EXPORT
vaml::Thickness Border::padding() const
{
    return Get(PropertyId::of("Padding", "Border")).get<vaml::Thickness>();
}

VAML_CORE_EXPORT
void Border::set_content(std::unique_ptr<UIElement> child)
{
    // WPF-faithful single-content slot (mirrors Window): replace any prior.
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
UIElement* Border::content() const noexcept
{
    return content_;
}

VAML_CORE_EXPORT
Size Border::MeasureOverride(const Size& available)
{
    // The S481 real Border algorithm: measure the single content child within
    // the offered box minus the Padding + BorderThickness insets; report the
    // child's desired size PLUS the insets (the border box wraps its content).
    const vaml::Thickness bt = border_thickness();
    const vaml::Thickness pd = padding();
    const float insetW = bt.left + bt.right + pd.left + pd.right;
    const float insetH = bt.top + bt.bottom + pd.top + pd.bottom;
    Size inner{ std::isfinite(available.width) && available.width > 0.0f ? std::max(0.0f, available.width - insetW) : 0.0f,
                std::isfinite(available.height) && available.height > 0.0f ? std::max(0.0f, available.height - insetH) : 0.0f };
    if (content_)
        content_->Measure(inner);
    const float cw = content_ ? content_->desired_size().width : 0.0f;
    const float ch = content_ ? content_->desired_size().height : 0.0f;
    return Size{ std::max(0.0f, cw + insetW), std::max(0.0f, ch + insetH) };
}

VAML_CORE_EXPORT
vaml::Size Border::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    // Arrange the single content child into the INNER slot (behind the border +
    // padding). The border bezel itself is drawn by the classifier (S481 —
    // MaterialKind::Border at the arranged box).
    if (!content_)
        return finalSize;
    const vaml::Thickness bt = border_thickness();
    const vaml::Thickness pd = padding();
    const float ox = bt.left + pd.left;
    const float oy = bt.top + pd.top;
    const float ow = std::max(0.0f, finalSlot.width - (bt.left + bt.right + pd.left + pd.right));
    const float oh = std::max(0.0f, finalSlot.height - (bt.top + bt.bottom + pd.top + pd.bottom));
    content_->Arrange(vaml::Rect{ finalSlot.x + ox, finalSlot.y + oy, ow, oh });
    return finalSize;
}

} // namespace vaml
