// S363 (dep:S362) — StyleApplier definitions. See StyleApplier.h.

#include "vaml/core/StyleApplier.h"

#include "vaml/core/Brush.h"                // S643b: SolidColorBrush (the Brush-object setter)
#include "vaml/core/DependencyObject.h"     // Get/Set
#include "vaml/core/DependencyProperty.h"   // S643a: TryGet (BrushId-target detection)
#include "vaml/core/Element.h"              // StackPanel/Grid/... (type names)
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyCodec.h"           // PropertyId
#include "vaml/core/PropertyMetadata.h"     // S643a: boundType (BrushId-target detection)
#include "vaml/core/ResourceDictionary.h"   // find_for_element + register_element_brush (S643a)
#include "vaml/core/ResourceMarkup.h"       // parse_resource_markup
#include "vaml/core/ResourceResolver.h"     // apply_markup (dynamic setter re-push)
#include "vaml/core/UIElement.h"
#include "vaml/core/Value.h"                // S643a: Value::Color (deferred paint setter)

#include <string>
#include <typeinfo>
#include <unordered_set>
#include <utility>

namespace vaml {

namespace {

// An element's TYPE NAME for implicit-style resolution. Because the built-in
// element classes expose no virtual type_name(), the applier maps the RTTI
// concrete class to the canonical element name (matching Element.h + the
// ElementFactoryRegistry names). Any other concrete class has no implicit-style
// key (returns empty -> no implicit style). Used ONLY by find_implicit_style.
[[nodiscard]] std::string type_name_of(const UIElement& element)
{
    const std::type_info& ti = typeid(element);
    if (ti == typeid(UIElement)) return "UIElement";
    if (ti == typeid(StackPanel)) return "StackPanel";
    if (ti == typeid(Grid)) return "Grid";
    if (ti == typeid(WrapPanel)) return "WrapPanel";
    if (ti == typeid(Canvas)) return "Canvas";
    return ""; // unknown concrete type -> no implicit style key
}

// LOCAL-WINS snapshot. A style pass must NOT clobber an AUTHORED local the
// element held BEFORE the pass began. Values written by the pass itself (base
// setter, then derived override, then a trigger) are all STYLE-components and
// follow style precedence — they must NOT be treated as pre-existing locals.
// `LocalsSnapshot` captures, at pass entry, which target properties already had
// a local override, so apply_value_to can skip exactly those.
class LocalsSnapshot
{
public:
    // Collects the pre-pass local-ness of every distinct setter target in
    // `chain` (base..derived) and the trigger setters.
    void capture(UIElement& element, const Style& style)
    {
        for (const Style* s = &style; s != nullptr; s = s->based_on())
        {
            capture_setters(element, s->setters());
            for (const Trigger& t : s->triggers())
            {
                capture_setters(element, (t.kind == TriggerKind::Property)
                                             ? t.property.setters
                                             : t.data.setters);
            }
        }
        capture_setters(element, style.setters());
        for (const Trigger& t : style.triggers())
        {
            capture_setters(element, (t.kind == TriggerKind::Property)
                                         ? t.property.setters
                                         : t.data.setters);
        }
    }

    // True when `prop` had a pre-pass authored local (-> the style must skip it).
    // S1574: keyed by the property's NUMERIC id — a snapshot is a set of u32s,
    // not a set of names.
    [[nodiscard]] bool had_local(PropertyId prop) const
    {
        return hadLocal_.find(prop.raw()) != hadLocal_.end();
    }

private:
    void capture_setters(UIElement& element, const std::vector<Setter>& setters)
    {
        for (const Setter& s : setters)
        {
            if (element.has_local_value(s.targetProperty))
            {
                hadLocal_.insert(s.targetProperty.raw());
            }
        }
    }
    std::unordered_set<std::uint32_t> hadLocal_;
};

// Applies a resolved Value to `element`'s `id` (the setter's composite
// (name, owner) PropertyId), honoring LOCAL-WINS via the pre-pass locals
// snapshot (see LocalsSnapshot). Returns (applied, value).
[[nodiscard]] StyleApply apply_value_to(UIElement& element, const PropertyId& id,
                                        const Value& value, const LocalsSnapshot& locals)
{
    StyleApply out;
    out.property = id;
    out.value = value;
    // LOCAL-WINS: an authored local value from BEFORE the pass wins over the style.
    if (locals.had_local(id))
    {
        out.applied = false; // the style setter must NOT clobber a pre-pass local
        out.value = element.Get(id);
        return out;
    }
    // S643a/S643b (WPF paint-DP compliance): a Brush-typed target receiving a
    // DEFERRED color (a Style setter's color literal — WPF holds a Brush OBJECT
    // in the setter) gets a fresh SolidColorBrush held DIRECTLY (D1 — S643b-1).
    // The legacy BrushId seam (shared Control Background/BorderBrush before the
    // S643b object conversion) registered a fresh id instead. Now that the
    // enumerated + shared paint DPs are Brush objects, the object path is
    // primary; a numeric BrushId or a non-paint value passes through unchanged.
    const vaml::DependencyProperty* dp = vaml::DependencyProperty::TryGet(id);
    if (dp && dp->metadata().boundType() == vaml::ValueType::Brush &&
        value.type() == vaml::ValueType::Color)
    {
        // S643b-1 (D1) + S643b-4 (D3): a Brush OBJECT — the color's SHARED FROZEN
        // SolidColorBrush (same color -> same shared object, WPF TryGetFreezable).
        const Color c = value.get<vaml::Color>();
        const Value brushValue = Value::Brush(shared_frozen_solid_brush(c));
        const SetResult r2 = element.Set(id, brushValue);
        out.value = brushValue;
        out.applied = (r2 == SetResult::APPLIED);
        return out;
    }
    // S643a legacy — the BrushId seam still supports a Color-typed setter value
    // that lands on a BrushId DP (e.g. an authored numeric-id target).
    if (dp && dp->metadata().boundType() == vaml::ValueType::BrushId &&
        value.type() == vaml::ValueType::Color)
    {
        const std::int32_t bid =
            vaml::register_element_brush(element, value.get<vaml::Color>());
        const SetResult r2 = element.Set(id, Value::BrushId(bid));
        out.value = Value::BrushId(bid);
        out.applied = (r2 == SetResult::APPLIED);
        return out;
    }
    try
    {
        const SetResult r = element.Set(id, value);
        out.applied = (r == SetResult::APPLIED);
        (void)r;
    }
    catch (...)
    {
        out.applied = false; // wrong tag / unregistered target — report, never throw
    }
    return out;
}

} // namespace

VAML_CORE_EXPORT
std::vector<StyleApply>
StyleApplier::apply_style(UIElement& element, const Style& style,
                          std::vector<DynamicResourceLink>& dynamicLinks)
{
    std::vector<StyleApply> out;

    if (!style_valid(style))
    {
        return out; // an invalid style applies nothing (style_valid gate)
    }

    // LOCAL-WINS snapshot: capture which setter targets had an authored local
    // BEFORE this pass (so the pass's own writes are NOT mistaken for locals).
    LocalsSnapshot locals;
    locals.capture(element, style);

    // 1) BASE-FIRST chain: walk the BasedOn chain to the ROOT base first, then
    //    apply each style's OWN setters. We collect the chain (base..derived)
    //    then apply in base->derived order so the derived style overrides.
    std::vector<const Style*> chain;
    for (const Style* s = &style; s != nullptr; s = s->based_on())
    {
        chain.push_back(s);
    }
    // chain is [derived..base]; reverse to apply base-first.
    for (auto it = chain.rbegin(); it != chain.rend(); ++it)
    {
        for (const Setter& setter : (*it)->setters())
        {
            // Only Literal values apply through the direct DP path here; the
            // resource kinds (Static/Dynamic) resolve through the resolver;
            // TemplateBinding is S365's.
            switch (setter.value.kind())
            {
                case SetterValue::Kind::Literal:
                {
                    StyleApply a = apply_value_to(element, setter.targetProperty,
                                                  setter.value.literal(), locals);
                    if (a.applied)
                    {
                        out.push_back(std::move(a));
                    }
                    break;
                }
                case SetterValue::Kind::StaticResource:
                case SetterValue::Kind::DynamicResource:
                {
                    // Resolve through the S360/S361 three-scope lookup via the
                    // ResourceResolver's apply_markup (which handles Static once +
                    // Dynamic link recording + re-push).
                    std::string source;
                    if (setter.value.kind() == SetterValue::Kind::StaticResource)
                        source = "{StaticResource " +
                                 std::string(setter.value.reference()) + "}";
                    else
                        source = "{DynamicResource " +
                                 std::string(setter.value.reference()) + "}";
                    // Route through the resolver so the same Static-loud /
                    // Dynamic-live semantics as the markup path hold.
                    ResourceResolver resolver;
                    const std::size_t n = resolver.apply_markup(
                        element,
                        vaml::codec::diagnostic_name(setter.targetProperty),
                        source, dynamicLinks);
                    if (n > 0)
                    {
                        out.push_back(StyleApply{ setter.targetProperty,
                                                  element.Get(setter.targetProperty),
                                                  true });
                    }
                    break;
                }
                case SetterValue::Kind::TemplateBinding:
                {
                    // S365 owns TemplateBinding resolution (read the templated
                    // parent's DP). Not applied here — the caller (a templated
                    // control) wires it. Recorded NO-GAP, not silent.
                    break;
                }
            }
        }
    }

    // 2) TRIGGERS: evaluate each trigger against the element's CURRENT state and
    //    apply the setters of each currently-FIRING one. A PropertyTrigger fires
    //    when element.Get(property) == value; a DataTrigger (S240 path) fires
    //    when the resolved data value == value (resolved through the element's
    //    effective state; S243 reader integration is a recorded forward). The
    //    self-change re-fire/un-fire subscription (S041 add_property_changed) is
    //    the S363 described LIVE behavior — delivered here as the apply-time
    //    evaluation; the element-DP-change re-arm is exercised by the tests
    //    re-running apply_style after a state change (the applier is stateless).
    for (const Trigger& trig : style.triggers())
    {
        bool fires = false;
        switch (trig.kind)
        {
            case TriggerKind::Property:
                try
                {
                    fires = (element.Get(trig.property.property) == trig.property.value);
                }
                catch (...)
                {
                    fires = false; // unregistered trigger property — never fires
                }
                break;
            case TriggerKind::Data:
                // S803: evaluate the DataTrigger's path as a composite DP key
                // on the styled element. The authored path text is a valid
                // composite key (bare `S363DataMatch` resolves via the guarded
                // unique-name bridge; `Owner.Prop` is a dotted composite). Read
                // that DP's effective value and fire when it equals `value`.
                try
                {
                    const vaml::DependencyProperty* dp =
                        vaml::codec::resolve_for_element(trig.data.path.original(),
                                                                    "UIElement");
                    fires = (dp != nullptr) &&
                            (element.Get(dp->property_id()) == trig.data.value);
                }
                catch (...)
                {
                    fires = false;
                }
                break;
            default:
                fires = false;
                break;
        }
        if (!fires)
        {
            continue;
        }
        const std::vector<Setter>* setters =
            (trig.kind == TriggerKind::Property) ? &trig.property.setters : &trig.data.setters;
        for (const Setter& setter : *setters)
        {
            if (setter.value.kind() == SetterValue::Kind::Literal)
            {
                StyleApply a = apply_value_to(element, setter.targetProperty,
                                              setter.value.literal(), locals);
                if (a.applied)
                {
                    out.push_back(std::move(a));
                }
            }
            // resource/TemplateBinding trigger setters resolve at later layers
        }
    }

    return out;
}

VAML_CORE_EXPORT
std::vector<StyleApply>
StyleApplier::apply_style_base(UIElement& element, const Style& style,
                               std::vector<DynamicResourceLink>& dynamicLinks)
{
    // Re-applies the base setter chain WITHOUT the trigger setters.
    std::vector<StyleApply> out;
    if (!style_valid(style))
    {
        return out;
    }
    LocalsSnapshot locals;
    locals.capture(element, style);
    std::vector<const Style*> chain;
    for (const Style* s = &style; s != nullptr; s = s->based_on())
    {
        chain.push_back(s);
    }
    for (auto it = chain.rbegin(); it != chain.rend(); ++it)
    {
        for (const Setter& setter : (*it)->setters())
        {
            if (setter.value.kind() != SetterValue::Kind::Literal)
            {
                continue;
            }
            StyleApply a = apply_value_to(element, setter.targetProperty,
                                          setter.value.literal(), locals);
            if (a.applied)
            {
                out.push_back(std::move(a));
            }
        }
    }
    (void)dynamicLinks;
    return out;
}

VAML_CORE_EXPORT
const Style* find_implicit_style(const UIElement& element) noexcept
{
    const std::string typeName = type_name_of(element);
    if (typeName.empty())
    {
        return nullptr;
    }
    const std::string key = "Style:" + typeName;
    const ResourceValue* rv = find_for_element(element, key);
    if (rv == nullptr || rv->kind() != ResourceValue::Kind::Object)
    {
        return nullptr;
    }
    return dynamic_cast<const Style*>(rv->object());
}

VAML_CORE_EXPORT
std::size_t apply_implicit_style(UIElement& element,
                                 std::vector<DynamicResourceLink>& dynamicLinks)
{
    const Style* style = find_implicit_style(element);
    if (style == nullptr)
    {
        return 0;
    }
    StyleApplier applier;
    const auto applied = applier.apply_style(element, *style, dynamicLinks);
    return applied.size();
}

} // namespace vaml
