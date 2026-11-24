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
TextBlock::TextBlock()
{
    ensure_textblock_properties_registered();
}

VAML_CORE_EXPORT
SetResult TextBlock::set_text(std::string value)
{
    return Set(PropertyId::of("Text", "TextBlock"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string TextBlock::text() const
{
    return Get(PropertyId::of("Text", "TextBlock")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult TextBlock::set_font_size(double value)
{
    return Set(PropertyId::of("FontSize", "TextBlock"), Value::Double(value));
}

VAML_CORE_EXPORT
double TextBlock::font_size() const
{
    return Get(PropertyId::of("FontSize", "TextBlock")).get<double>();
}

VAML_CORE_EXPORT
SetResult TextBlock::set_font_weight(std::int32_t value)
{
    return Set(PropertyId::of("FontWeight", "TextBlock"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t TextBlock::font_weight() const
{
    return Get(PropertyId::of("FontWeight", "TextBlock")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult TextBlock::set_foreground(std::shared_ptr<Brush> brush)
{
    // A null brush is a degenerate write -> reset to the shared default black.
    if (!brush)
        brush = default_black_brush();
    return Set(PropertyId::of("Foreground", "TextBlock"), Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> TextBlock::foreground() const
{
    const Value v = Get(PropertyId::of("Foreground", "TextBlock"));
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
Size TextBlock::MeasureOverride(const Size& available)
{
    // The S400 real TextBlock algorithm: run the CPU text-LAYOUT + WRAP engine
    // (text_layout_plan) with the default metrics (a fontSize-based estimate —
    // device-free, so this needs no Vulkan atlas). Wrap within the offered
    // `available` width (the S123 infinity-aware basis: an unbounded offer -> no
    // wrap -> one line; a bounded offer -> word-wrap). The returned extent
    // {measuredWidth, measuredHeight} is the TextBlock's natural content extent;
    // the base Measure finalizer (compute_measured_desired) then applies the
    // S123 stretch-vs-wrap rule against `available`.
    //
    // KEY DESIGN (recorded, NO-GAP not silent): the MEASURE basis uses
    // default_text_metric (a fontSize-proportional estimate), while the RENDER
    // basis (vulkan build_text_glyph_items) uses the REAL atlas advances — but
    // BOTH use the SAME wrap RULE (text_layout_plan), so the box this Measure
    // reports and the extent the renderer lays out stay in lock-step. A bounded
    // available width -> word-wrap here, and the renderer re-runs the same wrap
    // with the real advances, so the glyphs never overflow the measured box.
    const float fontSize = static_cast<float>(font_size());
    const std::string content = text();
    const TextLayoutPlan plan = text_layout_plan(
        content, fontSize, available.width,
        [fontSize](std::uint32_t cp) { return default_text_metric(cp, fontSize); });
    return Size{ plan.measuredWidth, plan.measuredHeight };
}

} // namespace vaml
