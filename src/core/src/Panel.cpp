// S1501 (dep:S1500) — Panel implementation. Source of truth:
// PresentationFramework\System\Windows\Controls\Panel.cs. Row-for-row citations
// live on the declarations in Panel.h.

#include "vaml/core/Panel.h"

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/DrawingContext.h"   // S1591 / D7 — Panel::OnRender record surface
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace vaml {

namespace {

// Panel.cs:132-138 — BackgroundProperty: typeof(Brush), default null,
// AffectsRender | SubPropertiesDoNotAffectRender, [CommonDependencyProperty].
//
// Panel.cs:206-214 — IsItemsHostProperty: typeof(bool), default
// BooleanBoxes.FalseBox, FrameworkPropertyMetadataOptions.NotDataBindable +
// PropertyChangedCallback(OnIsItemsHostChanged).
//
// Panel.cs:900-907 — ZIndexProperty: RegisterAttached("ZIndex", typeof(int),
// typeof(Panel), new FrameworkPropertyMetadata(c_zDefaultValue,
//                                       OnZIndexPropertyChanged)).
void register_panel_properties()
{
    if (DependencyProperty::FromId(::vaml::ids::Panel::Background) == nullptr)
    {
        (void)DependencyProperty::Register(::vaml::ids::Panel::Background, ValueType::Brush, PropertyMetadata::WithDefault(
                Value::Brush(std::shared_ptr<Brush>{}),
                PropertyFlags::AffectsRender |
                    PropertyFlags::SubPropertiesDoNotAffectRender));
    }
    if (DependencyProperty::FromId(::vaml::ids::Panel::IsItemsHost) == nullptr)
    {
        (void)DependencyProperty::Register(::vaml::ids::Panel::IsItemsHost, ValueType::Bool, PropertyMetadata::WithDefault(Value::Bool(false),
                                          PropertyFlags::NotDataBindable));
    }
    if (DependencyProperty::FromId(::vaml::ids::Panel::ZIndex) == nullptr)
    {
        (void)DependencyProperty::Register(::vaml::ids::Panel::ZIndex, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    }
}

} // namespace

void detail::ensure_panel_properties_registered()
{
    static bool registered = false;
    if (!registered)
    {
        registered = true;
        register_panel_properties();
    }
}

// Panel.cs:39-42 — `protected Panel() { _zConsonant = (int)GetValue
// (ZIndexProperty); }`. The constructor seeds the z-state consonant from the
// ZIndex default (c_zDefaultValue == 0).
Panel::Panel()
{
    detail::ensure_panel_properties_registered();
    z_consonant_ = c_z_default_value;
}

Panel::~Panel() = default;

// ---------------------------------------------------------------------------
// Background (Panel.cs:122-138)
// ---------------------------------------------------------------------------
SetResult Panel::set_background(std::shared_ptr<Brush> value)
{
    return Set(::vaml::ids::Panel::Background, Value::Brush(std::move(value)));
}

std::shared_ptr<Brush> Panel::background() const
{
    return Get(::vaml::ids::Panel::Background)
        .get<std::shared_ptr<Brush>>();
}

const DependencyProperty& Panel::background_property()
{
    detail::ensure_panel_properties_registered();
    return DependencyProperty::Get(::vaml::ids::Panel::Background);
}

const DependencyProperty& Panel::resolve_background_property(const DependencyObject& obj)
{
    // The element's real class chain decides the owner (composite identity):
    // Panel -> Panel-owned Background (Panel.cs:132-138); otherwise the
    // Control-owned pair. A panel that carries no LOCAL Panel value falls
    // through to Control.Background, which is the WPF chain continuation.
    if (dynamic_cast<const Panel*>(&obj) != nullptr)
    {
        const DependencyProperty& panel_dp = background_property();
        if (obj.has_local_value(panel_dp.property_id()))
        {
            return panel_dp;
        }
    }
    return DependencyProperty::Get(::vaml::ids::Control::Background);
}

Value Panel::resolve_background(const DependencyObject& obj)
{
    return obj.Get(resolve_background_property(obj).property_id());
}

// ---------------------------------------------------------------------------
// OnRender (Panel.cs:57-69)
// ---------------------------------------------------------------------------
void Panel::OnRender(DrawingContext& drawingContext)
{
    // WPF (Panel.cs:60-68):
    //     Brush background = Background;
    //     if (background != null)
    //     {
    //         Size renderSize = RenderSize;
    //         dc.DrawRectangle(background, null,
    //                          new Rect(0.0, 0.0, renderSize.Width, renderSize.Height));
    //     }
    // A null Background paints nothing. The `null` pen is the default (empty)
    // Pen — it draws no outline (same convention as Ellipse/Rectangle::OnRender).
    std::shared_ptr<Brush> background = this->background();
    if (background)
    {
        const Rect renderBounds = ink_rect(); // {layout_offset, RenderSize}
        drawingContext.DrawRectangle(background.get(), Pen{}, renderBounds);
    }
}

// ---------------------------------------------------------------------------
// IsItemsHost (Panel.cs:206-283)
// ---------------------------------------------------------------------------
SetResult Panel::set_is_items_host(bool value)
{
    const bool oldValue = is_items_host();
    const SetResult result = Set(::vaml::ids::Panel::IsItemsHost,
                                 Value::Bool(value));
    if (result == SetResult::APPLIED && oldValue != value)
    {
        // The DP PropertyChangedCallback target (Panel.cs:206-214 -> :240-283).
        on_is_items_host_changed(oldValue, value);
    }
    return result;
}

bool Panel::is_items_host() const
{
    return Get(::vaml::ids::Panel::IsItemsHost).get<bool>();
}

const DependencyProperty& Panel::is_items_host_property()
{
    detail::ensure_panel_properties_registered();
    return DependencyProperty::Get(::vaml::ids::Panel::IsItemsHost);
}

void Panel::on_is_items_host_changed(bool oldValue, bool newValue)
{
    // Panel.cs:240-283 pushes `this` into ItemsControl.ItemsHost /
    // GroupItem.ItemsHost (`generator.GetItemContainerGeneratorForPanel(this)`)
    // and then calls VerifyBoundState(). That body needs the ItemContainer-
    // Generator chain (S1501-E) — recorded there, not silently dropped. The two
    // Panel-local observable effects of the flag (add_child refuses children,
    // logical_children is empty) are live HERE because they read is_items_host().
    (void)oldValue;
    (void)newValue;
}

// ---------------------------------------------------------------------------
// ZIndex (Panel.cs:900-954)
// ---------------------------------------------------------------------------
SetResult Panel::set_z_index(DependencyObject& obj, std::int32_t value)
{
    const SetResult result = obj.Set(::vaml::ids::Panel::ZIndex, Value::Int32(value));
    if (result == SetResult::APPLIED)
    {
        // Panel.cs:936-954 — OnZIndexPropertyChanged redirects to the child's
        // visual parent: `UIElement child = d as UIElement; if (child != null) {
        // Panel panel = child.InternalVisualParent as Panel; if (panel != null)
        // panel.InvalidateZState(); }`.
        if (auto* panel = dynamic_cast<Panel*>(obj.parent()))
        {
            panel->invalidate_z_state();
        }
    }
    return result;
}

std::int32_t Panel::z_index(const DependencyObject& obj)
{
    return obj.Get(::vaml::ids::Panel::ZIndex).get<std::int32_t>();
}

const DependencyProperty& Panel::z_index_property()
{
    detail::ensure_panel_properties_registered();
    return DependencyProperty::Get(::vaml::ids::Panel::ZIndex);
}

// Panel.cs:859-891 — OnVisualChildrenChanged dirties THIS panel's z state
// (`if (visualChildrenCount == 0) { ... } InvalidateZState();`): the child list
// changed, so the logical->visual map must be rebuilt on next read.
void Panel::on_children_changed()
{
    invalidate_z_state();
}

// ---------------------------------------------------------------------------
// Children / LogicalChildren / ShouldSerializeChildren (Panel.cs:143-198)
// ---------------------------------------------------------------------------
std::vector<UIElement*> Panel::children_view() const
{
    std::vector<UIElement*> view;
    view.reserve(child_count());
    for (std::size_t i = 0; i < child_count(); ++i)
    {
        view.push_back(child_at(i));
    }
    return view;
}

bool Panel::should_serialize_children() const
{
    // Panel.cs:187-198 — `return InternalChildren.Count != 0;`
    return child_count() != 0;
}

std::vector<UIElement*> Panel::logical_children() const
{
    // Panel.cs:143-157 — an items host, or a panel with no visual children,
    // contributes ZERO logical children.
    if (is_items_host() || visual_child_count() == 0)
    {
        return {};
    }
    return children_view();
}

// ---------------------------------------------------------------------------
// Orientation surface (Panel.cs:288-316)
// ---------------------------------------------------------------------------
Orientation Panel::logical_orientation() const
{
    return Orientation::Vertical; // Panel.cs:297-300
}

bool Panel::has_logical_orientation() const
{
    return false; // Panel.cs:313-316
}

Orientation Panel::logical_orientation_public() const
{
    return logical_orientation();
}

bool Panel::has_logical_orientation_public() const
{
    return has_logical_orientation();
}

// ---------------------------------------------------------------------------
// VisualChildrenCount / GetVisualChild (Panel.cs:353-381)
// ---------------------------------------------------------------------------
std::size_t Panel::visual_child_count() const
{
    return child_count();
}

UIElement* Panel::visual_child_at(std::size_t index) const
{
    if (is_z_state_dirty())
    {
        recompute_z_state();
    }
    if (index >= child_count())
    {
        return nullptr;
    }
    const std::size_t visualIndex = z_lut_.empty() ? index : z_lut_[index];
    return child_at(visualIndex);
}

// ---------------------------------------------------------------------------
// Byte store (Panel.cs:794-809, :831-842)
// ---------------------------------------------------------------------------
bool Panel::get_bool_field(BoolField field) const
{
    return (static_cast<std::uint8_t>(bool_field_store_) &
            static_cast<std::uint8_t>(field)) != 0;
}

void Panel::set_bool_field(BoolField field, bool value) const
{
    std::uint8_t bits = static_cast<std::uint8_t>(bool_field_store_);
    const std::uint8_t mask = static_cast<std::uint8_t>(field);
    bits = value ? static_cast<std::uint8_t>(bits | mask)
                 : static_cast<std::uint8_t>(bits & static_cast<std::uint8_t>(~mask));
    bool_field_store_ = static_cast<BoolField>(bits);
}

bool Panel::is_z_state_dirty() const
{
    return get_bool_field(BoolField::IsZStateDirty);
}

void Panel::invalidate_z_state()
{
    set_bool_field(BoolField::IsZStateDirty, true);
}

// Panel.cs:983-1052 — RecomputeZState.
//
//   `bool lutRequired = IsZStateDiverse;`
//   walk the children: `int z = (int)((UIElement)_uiElementCollection[i])
//     .GetValue(ZIndexProperty); lutRequired |= (z < prevZ); prevZ = z;`
//   `IsZStateDirty = false;`
//   if (!lutRequired) { _zLut = null; return; }
//   build `_zConsonant`-keyed stable keys `((Int64)z << 32) + i` and sort.
//
// The child collection is NEVER reordered (Panel.cs:170-179, :627-792): only the
// logical->visual index map changes, which is exactly why VSP can reuse
// containers and mutate visual order independently
// (VirtualizingStackPanel.cs:1686-1698).
void Panel::recompute_z_state() const
{
    const std::size_t count = child_count();
    if (count == 0)
    {
        z_lut_.clear();
        set_bool_field(BoolField::IsZStateDirty, false);
        set_bool_field(BoolField::IsZStateDiverse, false);
        return;
    }

    bool lutRequired = get_bool_field(BoolField::IsZStateDiverse);
    std::int32_t previousZ = std::numeric_limits<std::int32_t>::min();
    std::int32_t firstZ = c_z_default_value;
    bool haveFirst = false;
    bool diverse = false;

    for (std::size_t i = 0; i < count; ++i)
    {
        const UIElement* child = child_at(i);
        if (child == nullptr)
        {
            continue;
        }
        const std::int32_t z = z_index(*child);
        if (!haveFirst)
        {
            firstZ = z;
            haveFirst = true;
        }
        else if (z != firstZ)
        {
            diverse = true;
        }
        if (z < previousZ)
        {
            lutRequired = true;
        }
        previousZ = z;
    }

    z_consonant_ = firstZ;
    set_bool_field(BoolField::IsZStateDiverse, diverse);
    set_bool_field(BoolField::IsZStateDirty, false);

    if (!lutRequired)
    {
        // Panel.cs:1046 — the monotonic fast path: no LUT at all.
        z_lut_.clear();
        return;
    }

    std::vector<std::pair<std::int64_t, std::size_t>> keys;
    keys.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const UIElement* child = child_at(i);
        const std::int32_t z = child == nullptr ? c_z_default_value : z_index(*child);
        keys.emplace_back((static_cast<std::int64_t>(z) << 32) +
                              static_cast<std::int64_t>(i),
                          i);
    }
    std::stable_sort(keys.begin(), keys.end(),
                     [](const std::pair<std::int64_t, std::size_t>& a,
                        const std::pair<std::int64_t, std::size_t>& b) {
                         return a.first < b.first;
                     });

    z_lut_.clear();
    z_lut_.reserve(keys.size());
    for (const auto& key : keys)
    {
        z_lut_.push_back(key.second);
    }
}

// ---------------------------------------------------------------------------
// IAddChild.AddChild (Panel.cs:79-95) + generator accessor (Panel.cs:396-402)
// ---------------------------------------------------------------------------
void Panel::add_child(std::unique_ptr<UIElement> child)
{
    // Panel.cs:82-85 — `if (IsItemsHost) throw new
    // InvalidOperationException(SR.Get(SRID.Panel_BoundPanel_NoChildren));`
    if (is_items_host())
    {
        throw std::logic_error(
            "Panel_BoundPanel_NoChildren: a Panel used as an ItemsHost cannot "
            "accept children (Panel.cs:79-95)");
    }
    UIElement::add_child(std::move(child));
}

bool Panel::is_data_bound() const
{
    // Panel.cs:552-558 — `return IsItemsHost && (_itemContainerGenerator != null);`
    return is_items_host() && generator() != nullptr;
}

ItemContainerGenerator* Panel::generator() const
{
    return item_container_generator_;
}

} // namespace vaml
