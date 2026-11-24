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
Label::Label()
{
    ensure_label_properties_registered();
}

VAML_CORE_EXPORT
SetResult Label::set_content(std::string value)
{
    return Set(PropertyId::of("Content","Label"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string Label::content() const
{
    return Get(PropertyId::of("Content","Label")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult Label::set_font_size(double value)
{
    // 11j-5: FontSize is the shared Control base DP (bare name, owner "Control").
    return Set(PropertyId::of("FontSize", "Control"), Value::Double(value));
}

VAML_CORE_EXPORT
double Label::font_size() const
{
    return Get(PropertyId::of("FontSize", "Control")).get<double>();
}

VAML_CORE_EXPORT
SetResult Label::set_font_family(std::string value)
{
    // 11j-5: FontFamily is the shared Control base DP (bare name, owner "Control").
    return Set(PropertyId::of("FontFamily", "Control"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string Label::font_family() const
{
    return Get(PropertyId::of("FontFamily", "Control")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult Label::set_foreground(std::shared_ptr<Brush> brush)
{
    if (!brush)
        brush = default_black_brush();
    return Set(PropertyId::of("Foreground","Label"), Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Label::foreground() const
{
    const Value v = Get(PropertyId::of("Foreground","Label"));
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Label::set_horizontal_content_alignment(std::int32_t value)
{
    // 11j-5: HorizontalContentAlignment is the shared Control base DP (bare).
    return Set(PropertyId::of("HorizontalContentAlignment", "Control"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Label::horizontal_content_alignment() const
{
    return Get(PropertyId::of("HorizontalContentAlignment", "Control")).get<std::int32_t>();
}

VAML_CORE_EXPORT
Size Label::MeasureOverride(const Size& available)
{
    // The S480 real Label algorithm: wrap the Content through the S400
    // text_layout_plan (the S400 basis — same wrap rule S400 Text uses). The
    // returned extent is the wrapped text box; the base Measure finalizer
    // applies the S123 stretch-vs-wrap. The content glyphs render via the S400
    // Text path at the classifier (recorded NO-GAP not silent); the Label
    // CONTRIBUTES the Solid containing box at the vertical slice.
    const float fontSize = static_cast<float>(font_size());
    const std::string content = this->content();
    const TextLayoutPlan plan = text_layout_plan(
        content, fontSize, available.width,
        [fontSize](std::uint32_t cp) { return default_text_metric(cp, fontSize); });
    return Size{ plan.measuredWidth, plan.measuredHeight };
}

} // namespace vaml
