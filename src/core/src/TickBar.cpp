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
#include <cstdlib>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "vaml/core/DrawingContext.h"   // S1591 / D7 — TickBar::OnRender record surface
#include "vaml/core/VectorDrawing.h"    // PathGeometry (the selection-tick figure)
#include "vaml/core/DependencyProperty.h"

namespace vaml {

using namespace vaml::detail;

namespace {

// Parses the shared Object carrier of `Ticks` into doubles (comma/space list),
// mirroring the authored `Ticks="1,2,3"` form. Empty -> no explicit ticks (the
// TickFrequency path).
std::vector<double> parse_ticks(const std::string& s)
{
    std::vector<double> out;
    std::string cur;
    auto flush = [&]() {
        if (!cur.empty()) { out.push_back(std::atof(cur.c_str())); cur.clear(); }
    };
    for (const char ch : s)
    {
        if (ch == ',' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')
        {
            flush();
            continue;
        }
        cur.push_back(ch);
    }
    flush();
    return out;
}

} // namespace

VAML_CORE_EXPORT
TickBar::TickBar()
{
    ensure_tickbar_properties_registered();
    // WPF static-ctor OverrideMetadata (TickBar.cs:58-61 e.a.): SnapsToDevicePixels
    // defaults TRUE for a TickBar, and the Slider AddOwner aliases SelectionStart /
    // SelectionEnd default to -1.0 (NOT Slider's 0.0) — the per-type metadata the
    // WPF AddOwner declares.
    override_tickbar_metadata(*this);
}

VAML_CORE_EXPORT
SetResult TickBar::set_minimum(double value)
{
    return Set(::vaml::ids::TickBar::Minimum, Value::Double(value));
}

VAML_CORE_EXPORT
double TickBar::minimum() const
{
    return Get(::vaml::ids::TickBar::Minimum).get<double>();
}

VAML_CORE_EXPORT
SetResult TickBar::set_maximum(double value)
{
    return Set(::vaml::ids::TickBar::Maximum, Value::Double(value));
}

VAML_CORE_EXPORT
double TickBar::maximum() const
{
    return Get(::vaml::ids::TickBar::Maximum).get<double>();
}

VAML_CORE_EXPORT
SetResult TickBar::set_is_direction_reversed(bool value)
{
    return Set(::vaml::ids::TickBar::IsDirectionReversed, Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool TickBar::is_direction_reversed() const
{
    return Get(::vaml::ids::TickBar::IsDirectionReversed).get<int>() != 0;
}

// --- Fill (Brush, default null) --------------------------------------------
VAML_CORE_EXPORT
SetResult TickBar::set_fill(std::shared_ptr<Brush> value)
{
    return Set(::vaml::ids::TickBar::Fill, Value::Brush(std::move(value)));
}
VAML_CORE_EXPORT
std::shared_ptr<Brush> TickBar::fill() const
{
    return Get(::vaml::ids::TickBar::Fill).get<std::shared_ptr<Brush>>();
}

// --- Placement (TickBarPlacement, default Top) -----------------------------
VAML_CORE_EXPORT
SetResult TickBar::set_placement(TickBarPlacement value)
{
    return Set(::vaml::ids::TickBar::Placement, Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
TickBarPlacement TickBar::placement() const
{
    return static_cast<TickBarPlacement>(Get(::vaml::ids::TickBar::Placement).get<std::int32_t>());
}

// --- ReservedSpace (double, default 0) -------------------------------------
VAML_CORE_EXPORT
SetResult TickBar::set_reserved_space(double value)
{
    return Set(::vaml::ids::TickBar::ReservedSpace, Value::Double(value));
}
VAML_CORE_EXPORT
double TickBar::reserved_space() const
{
    return Get(::vaml::ids::TickBar::ReservedSpace).get<double>();
}

// --- TickFrequency (double, default 1.0) -----------------------------------
VAML_CORE_EXPORT
SetResult TickBar::set_tick_frequency(double value)
{
    return Set(::vaml::ids::TickBar::TickFrequency, Value::Double(value));
}
VAML_CORE_EXPORT
double TickBar::tick_frequency() const
{
    return Get(::vaml::ids::TickBar::TickFrequency).get<double>();
}

// --- Ticks (DoubleCollection over the shared Object carrier) ---------------
VAML_CORE_EXPORT
SetResult TickBar::set_ticks(const DoubleCollection& value)
{
    // Serialize the DoubleCollection to the shared Object String carrier
    // (comma-separated) — the same carrier the authored `Ticks=` resolves to.
    std::string s;
    const auto& vals = value.values();
    for (std::size_t i = 0; i < vals.size(); ++i)
    {
        if (i != 0) { s.push_back(','); }
        s += std::to_string(vals[i]);
    }
    return Set(::vaml::ids::TickBar::Ticks, Value::Object(std::move(s)));
}
VAML_CORE_EXPORT
DoubleCollection TickBar::ticks() const
{
    // The shared Object carrier stores the authored literal (a String tag).
    const Value v = Get(::vaml::ids::TickBar::Ticks);
    std::string s;
    if (v.type() == ValueType::String) { s = v.get<std::string>(); }
    else if (v.type() == ValueType::Object) { s = v.get<std::string>(); }
    return DoubleCollection{ parse_ticks(s) };
}

// --- SelectionStart / SelectionEnd (double) --------------------------------
VAML_CORE_EXPORT
SetResult TickBar::set_selection_start(double value)
{
    return Set(::vaml::ids::TickBar::SelectionStart, Value::Double(value));
}
VAML_CORE_EXPORT
double TickBar::selection_start() const
{
    return Get(::vaml::ids::TickBar::SelectionStart).get<double>();
}
VAML_CORE_EXPORT
SetResult TickBar::set_selection_end(double value)
{
    return Set(::vaml::ids::TickBar::SelectionEnd, Value::Double(value));
}
VAML_CORE_EXPORT
double TickBar::selection_end() const
{
    return Get(::vaml::ids::TickBar::SelectionEnd).get<double>();
}

// --- IsSelectionRangeEnabled (bool) ----------------------------------------
VAML_CORE_EXPORT
SetResult TickBar::set_is_selection_range_enabled(bool value)
{
    return Set(::vaml::ids::TickBar::IsSelectionRangeEnabled, Value::Int32(value ? 1 : 0));
}
VAML_CORE_EXPORT
bool TickBar::is_selection_range_enabled() const
{
    return Get(::vaml::ids::TickBar::IsSelectionRangeEnabled).get<int>() != 0;
}

// ---------------------------------------------------------------------------
// OnRender (WPF Primitives\TickBar.cs:346-660) — the tick population.
// ---------------------------------------------------------------------------
void TickBar::OnRender(DrawingContext& dc)
{
    const double actualW = static_cast<double>(render_size().width);
    const double actualH = static_cast<double>(render_size().height);
    const double ox = static_cast<double>(layout_offset().x);
    const double oy = static_cast<double>(layout_offset().y);
    auto P = [ox, oy](double x, double y) { return Point{ static_cast<float>(x + ox), static_cast<float>(y + oy) }; };

    Size size{ static_cast<float>(actualW), static_cast<float>(actualH) };
    const double range = maximum() - minimum();
    double tickLen = 0.0;       // primary tick length (Min/Max)
    double tickLen2 = 0.0;      // secondary tick length
    double logicalToPhysical = 1.0;
    double progression = 1.0;
    Point startPoint{ 0.0f, 0.0f };
    Point endPoint{ 0.0f, 0.0f };

    const double halfReservedSpace = reserved_space() * 0.5;
    const TickBarPlacement place = placement();

    switch (place)
    {
        case TickBarPlacement::Top:
            if (reserved_space() >= static_cast<double>(size.width)) { return; }
            size.width -= static_cast<float>(reserved_space());
            tickLen = -static_cast<double>(size.height);
            startPoint = Point{ static_cast<float>(halfReservedSpace), size.height };
            endPoint = Point{ static_cast<float>(halfReservedSpace + size.width), size.height };
            logicalToPhysical = static_cast<double>(size.width) / range;
            progression = 1.0;
            break;
        case TickBarPlacement::Bottom:
            if (reserved_space() >= static_cast<double>(size.width)) { return; }
            size.width -= static_cast<float>(reserved_space());
            tickLen = static_cast<double>(size.height);
            startPoint = Point{ static_cast<float>(halfReservedSpace), 0.0f };
            endPoint = Point{ static_cast<float>(halfReservedSpace + size.width), 0.0f };
            logicalToPhysical = static_cast<double>(size.width) / range;
            progression = 1.0;
            break;
        case TickBarPlacement::Left:
            if (reserved_space() >= static_cast<double>(size.height)) { return; }
            size.height -= static_cast<float>(reserved_space());
            tickLen = -static_cast<double>(size.width);
            startPoint = Point{ size.width, static_cast<float>(static_cast<double>(size.height) + halfReservedSpace) };
            endPoint = Point{ size.width, static_cast<float>(halfReservedSpace) };
            logicalToPhysical = static_cast<double>(size.height) / range * -1.0;
            progression = -1.0;
            break;
        case TickBarPlacement::Right:
            if (reserved_space() >= static_cast<double>(size.height)) { return; }
            size.height -= static_cast<float>(reserved_space());
            tickLen = static_cast<double>(size.width);
            startPoint = Point{ 0.0f, static_cast<float>(static_cast<double>(size.height) + halfReservedSpace) };
            endPoint = Point{ 0.0f, static_cast<float>(halfReservedSpace) };
            logicalToPhysical = static_cast<double>(size.height) / range * -1.0;
            progression = -1.0;
            break;
    }

    tickLen2 = tickLen * 0.75;

    if (is_direction_reversed())
    {
        progression = -progression;
        logicalToPhysical *= -1.0;
        const Point pt = startPoint;
        startPoint = endPoint;
        endPoint = pt;
    }

    const Pen pen(fill(), 1.0);

    // SnapsToDevicePixels (WPF UIElement DP, default false). Read safely: the DP
    // is registered by the DP-fidelity closure; if absent (bare test) the WPF
    // default (false) holds.
    bool snapsToDevicePixels = false;
    if (DependencyProperty::FromId(::vaml::ids::UIElement::SnapsToDevicePixels) != nullptr)
    {
        snapsToDevicePixels = Get(::vaml::ids::UIElement::SnapsToDevicePixels).get<int>() != 0;
    }
    DoubleCollection xLines;
    DoubleCollection yLines;

    const bool vertical = (place == TickBarPlacement::Left) || (place == TickBarPlacement::Right);
    if (vertical)
    {
        double interval = tick_frequency();
        if (interval > 0.0)
        {
            const double minInterval = (maximum() - minimum()) / static_cast<double>(size.height);
            if (interval < minInterval) { interval = minInterval; }
        }

        // Primary Min & Max ticks.
        dc.DrawLine(pen, P(startPoint.x, startPoint.y), P(static_cast<double>(startPoint.x) + tickLen, startPoint.y));
        dc.DrawLine(pen, P(startPoint.x, endPoint.y), P(static_cast<double>(startPoint.x) + tickLen, endPoint.y));

        if (snapsToDevicePixels)
        {
            xLines.add(startPoint.x);
            yLines.add(static_cast<double>(startPoint.y) - 0.5);
            xLines.add(static_cast<double>(startPoint.x) + tickLen);
            yLines.add(static_cast<double>(endPoint.y) - 0.5);
            xLines.add(static_cast<double>(startPoint.x) + tickLen2);
        }

        const std::vector<double> ticks = parse_ticks(
            [this]() { const Value v = Get(::vaml::ids::TickBar::Ticks);
                       return v.type() == ValueType::String || v.type() == ValueType::Object
                                  ? v.get<std::string>() : std::string{}; }());

        if (!ticks.empty())
        {
            for (const double t : ticks)
            {
                if (t <= minimum() || t >= maximum()) { continue; }
                const double adjustedTick = t - minimum();
                const double y = adjustedTick * logicalToPhysical + static_cast<double>(startPoint.y);
                dc.DrawLine(pen, P(startPoint.x, y), P(static_cast<double>(startPoint.x) + tickLen2, y));
                if (snapsToDevicePixels) { yLines.add(y - 0.5); }
            }
        }
        else if (interval > 0.0)
        {
            for (double i = interval; i < range; i += interval)
            {
                const double y = i * logicalToPhysical + static_cast<double>(startPoint.y);
                dc.DrawLine(pen, P(startPoint.x, y), P(static_cast<double>(startPoint.x) + tickLen2, y));
                if (snapsToDevicePixels) { yLines.add(y - 0.5); }
            }
        }

        if (is_selection_range_enabled())
        {
            double y0 = (selection_start() - minimum()) * logicalToPhysical + static_cast<double>(startPoint.y);
            Point pt0{ startPoint.x, static_cast<float>(y0) };
            Point pt1{ static_cast<float>(static_cast<double>(startPoint.x) + tickLen2), static_cast<float>(y0) };
            Point pt2{ static_cast<float>(static_cast<double>(startPoint.x) + tickLen2),
                       static_cast<float>(y0 + std::fabs(tickLen2) * progression) };
            // Translate the figure by the element origin (draw in world coords).
            PathGeometry placed;
            (void)placed.set_figures(
                "M " + std::to_string(static_cast<double>(pt1.x) + ox) + "," + std::to_string(static_cast<double>(pt1.y) + oy) +
                " L " + std::to_string(static_cast<double>(pt2.x) + ox) + "," + std::to_string(static_cast<double>(pt2.y) + oy) +
                " L " + std::to_string(static_cast<double>(pt0.x) + ox) + "," + std::to_string(static_cast<double>(pt0.y) + oy) + " Z");
            dc.DrawGeometry(fill().get(), pen, placed);

            y0 = (selection_end() - minimum()) * logicalToPhysical + static_cast<double>(startPoint.y);
            pt0 = Point{ startPoint.x, static_cast<float>(y0) };
            pt1 = Point{ static_cast<float>(static_cast<double>(startPoint.x) + tickLen2), static_cast<float>(y0) };
            pt2 = Point{ static_cast<float>(static_cast<double>(startPoint.x) + tickLen2),
                         static_cast<float>(y0 - std::fabs(tickLen2) * progression) };
            PathGeometry placed2;
            (void)placed2.set_figures(
                "M " + std::to_string(static_cast<double>(pt1.x) + ox) + "," + std::to_string(static_cast<double>(pt1.y) + oy) +
                " L " + std::to_string(static_cast<double>(pt2.x) + ox) + "," + std::to_string(static_cast<double>(pt2.y) + oy) +
                " L " + std::to_string(static_cast<double>(pt0.x) + ox) + "," + std::to_string(static_cast<double>(pt0.y) + oy) + " Z");
            dc.DrawGeometry(fill().get(), pen, placed2);
        }
    }
    else // Top || Bottom
    {
        double interval = tick_frequency();
        if (interval > 0.0)
        {
            const double minInterval = (maximum() - minimum()) / static_cast<double>(size.width);
            if (interval < minInterval) { interval = minInterval; }
        }

        dc.DrawLine(pen, P(startPoint.x, startPoint.y), P(startPoint.x, static_cast<double>(startPoint.y) + tickLen));
        dc.DrawLine(pen, P(endPoint.x, startPoint.y), P(endPoint.x, static_cast<double>(startPoint.y) + tickLen));

        if (snapsToDevicePixels)
        {
            xLines.add(static_cast<double>(startPoint.x) - 0.5);
            yLines.add(startPoint.y);
            xLines.add(static_cast<double>(startPoint.x) - 0.5);
            yLines.add(static_cast<double>(endPoint.y) + tickLen);
            yLines.add(static_cast<double>(endPoint.y) + tickLen2);
        }

        const std::vector<double> ticks = parse_ticks(
            [this]() { const Value v = Get(::vaml::ids::TickBar::Ticks);
                       return v.type() == ValueType::String || v.type() == ValueType::Object
                                  ? v.get<std::string>() : std::string{}; }());

        if (!ticks.empty())
        {
            for (const double t : ticks)
            {
                if (t <= minimum() || t >= maximum()) { continue; }
                const double adjustedTick = t - minimum();
                const double x = adjustedTick * logicalToPhysical + static_cast<double>(startPoint.x);
                dc.DrawLine(pen, P(x, startPoint.y), P(x, static_cast<double>(startPoint.y) + tickLen2));
                if (snapsToDevicePixels) { xLines.add(x - 0.5); }
            }
        }
        else if (interval > 0.0)
        {
            for (double i = interval; i < range; i += interval)
            {
                const double x = i * logicalToPhysical + static_cast<double>(startPoint.x);
                dc.DrawLine(pen, P(x, startPoint.y), P(x, static_cast<double>(startPoint.y) + tickLen2));
                if (snapsToDevicePixels) { xLines.add(x - 0.5); }
            }
        }

        if (is_selection_range_enabled())
        {
            double x0 = (selection_start() - minimum()) * logicalToPhysical + static_cast<double>(startPoint.x);
            Point pt0{ static_cast<float>(x0), startPoint.y };
            Point pt1{ static_cast<float>(x0), static_cast<float>(static_cast<double>(startPoint.y) + tickLen2) };
            Point pt2{ static_cast<float>(x0 + std::fabs(tickLen2) * progression),
                       static_cast<float>(static_cast<double>(startPoint.y) + tickLen2) };
            PathGeometry placed;
            (void)placed.set_figures(
                "M " + std::to_string(static_cast<double>(pt1.x) + ox) + "," + std::to_string(static_cast<double>(pt1.y) + oy) +
                " L " + std::to_string(static_cast<double>(pt2.x) + ox) + "," + std::to_string(static_cast<double>(pt2.y) + oy) +
                " L " + std::to_string(static_cast<double>(pt0.x) + ox) + "," + std::to_string(static_cast<double>(pt0.y) + oy) + " Z");
            dc.DrawGeometry(fill().get(), pen, placed);

            x0 = (selection_end() - minimum()) * logicalToPhysical + static_cast<double>(startPoint.x);
            pt0 = Point{ static_cast<float>(x0), startPoint.y };
            pt1 = Point{ static_cast<float>(x0), static_cast<float>(static_cast<double>(startPoint.y) + tickLen2) };
            pt2 = Point{ static_cast<float>(x0 - std::fabs(tickLen2) * progression),
                         static_cast<float>(static_cast<double>(startPoint.y) + tickLen2) };
            PathGeometry placed2;
            (void)placed2.set_figures(
                "M " + std::to_string(static_cast<double>(pt1.x) + ox) + "," + std::to_string(static_cast<double>(pt1.y) + oy) +
                " L " + std::to_string(static_cast<double>(pt2.x) + ox) + "," + std::to_string(static_cast<double>(pt2.y) + oy) +
                " L " + std::to_string(static_cast<double>(pt0.x) + ox) + "," + std::to_string(static_cast<double>(pt0.y) + oy) + " Z");
            dc.DrawGeometry(fill().get(), pen, placed2);
        }
    }

    if (snapsToDevicePixels)
    {
        xLines.add(actualW);
        yLines.add(actualH);
        SetVisualXSnappingGuidelines(xLines);
        SetVisualYSnappingGuidelines(yLines);
    }
}

VAML_CORE_EXPORT
Size TickBar::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 100.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 4.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
