// S092 (dep:S091) — VamlReader out-of-line definitions. Builds a LIVE
// dependency-object tree from a parsed (S085) tree. See VamlReader.h for the
// full design + ownership model. S092 ADDS: the x:Name registry (Strand A),
// deferred markup extensions / the S2 tag (Strand B), and the MINIMAL REAL
// event-hook surface (Strand C, resolved by S322).

#include "vaml/core/VamlReader.h"

#include "vaml/core/BindingAccess.h"           // S250_1: view_binding_diagnostics + view_binding_policy_default
#include "vaml/core/BindingDiagnostics.h"      // S322: emitting shared binding-diagnostics notes
#include "vaml/core/BindingMarkup.h"           // S252: parse_markup_binding
#include "vaml/core/Brush.h"                   // S460: GradientStopHost + LinearGradientBrush
#include "vaml/core/Color.h"                   // 11k-3: parse_color (value-type element)
#include "vaml/core/DependencyProperty.h"      // DependencyProperty
#include "vaml/core/EnumDomainRegistry.h"      // S600: per-DP enum-domain table
#include "vaml/core/Element.h"                 // register_builtin_elements
#include "vaml/core/ElementResolver.h"         // resolve_element + exception
#include "vaml/core/GridLength.h"              // 11j-9: GridLength (grid definition authoring) + 11k-3 parse_grid_length
#include "vaml/core/ItemCollection.h"          // S1503: Items/ItemsSource (ItemCollection) + item_collection_from_string
#include "vaml/core/Intern.h"                  // S140/S144: interned string_view keys for the x:Name registry
#include "vaml/core/ParsedElement.h"           // ParsedElement/ParsedAttribute + parse_vaml
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyCodec.h"              // PropertyId
#include "vaml/core/PropertyPath.h"            // S454: DataTrigger Binding path (S240)
#include "vaml/core/ResourceDictionary.h"      // S361: x:Key capture -> element Resources
#include "vaml/core/ResourceMarkup.h"          // S361: parse_resource_markup (Static/Dynamic)
#include "vaml/core/ResourceResolver.h"        // S361: apply_markup / dynamic reapply
#include "vaml/core/Style.h"                   // S454: authored <Style>/<Setter>/<Trigger>
#include "vaml/core/Thickness.h"               // 11k-3: parse_thickness (value-type element)
#include "vaml/core/UIElement.h"               // S322: add_routed_handler target
#include "vaml/core/EventTriggerBehavior.h"     // S502/S503: the interactivity EventTrigger behavior
#include "vaml/core/InvokeCommandAction.h"      // S502/S503: the InvokeCommandAction action
#include "vaml/core/BehaviorCollection.h"       // S502/S503: get_element_behaviors + BehaviorCollection
#include "vaml/core/DataTemplate.h"             // S500/S503: ListBox.ItemTemplate -> DataTemplate + load_content
#include "vaml/core/ContentPresenter.h"         // S500/S503: per-item ContentPresenter host
#include "vaml/core/ValueConverter.h"          // ValueConverterRegistry + register_builtin_converters
#include "vaml/core/XmlScanner.h"              // XmlDirectiveType

#include <algorithm>
#include <charconv> // 11j-9: std::from_chars for Grid track lengths (clang needs it explicitly)
#include <cmath>    // 11j-9: std::isfinite (clang does not pull <cmath> transitively)
#include <string>
#include <utility>

namespace vaml {

namespace {

// S092: true iff `name` is already registered in the reader's x:Name registry.
// Linear scan over interned string_view keys (S144 — the small per-Load registry).
[[nodiscard]] bool name_registered(
    const std::vector<std::pair<std::string_view, DependencyObject*>>& names,
    std::string_view name)
{
    const auto it = std::find_if(
        names.begin(), names.end(),
        [&](const std::pair<std::string_view, DependencyObject*>& entry) {
            return entry.first == name;
        });
    return it != names.end();
}

// S463 — the EVENT TAIL of an event-attribute key. The RAISED-ATTACHED form
// `Owner.Event` (e.g. `StackPanel.Button.Click="Handler"`) names the EVENT as
// the LAST dotted segment ("Click"; the WPF `Class.Owner.Event` raised-attached
// convention, where Owner = the element the event is authored on). A non-dotted
// key is its own tail. Used to route event declarations + BindEvents.
[[nodiscard]] std::string_view event_tail(std::string_view key) noexcept
{
    const std::size_t dot = key.rfind('.');
    return (dot == std::string_view::npos) ? key : key.substr(dot + 1);
}

} // namespace

VAML_CORE_EXPORT
VamlReaderException::VamlReaderException(VamlReaderError kind, std::string property,
                                         std::string what)
    : std::runtime_error(std::move(what))
    , kind_(kind)
    , property_(std::move(property))
{
}

VAML_CORE_EXPORT
VamlReader::VamlReader() = default;

VAML_CORE_EXPORT
VamlReader::~VamlReader() = default;

namespace {

// 11k-3 — the set of AUTHORABLE VALUE-TYPE resource elements (the promotion of
// the S089/11j-3/S440 value *parsers* to *element* types consumed by
// build_resource_dictionary's value-type branch). Each entry maps the authored
// local element name to the converter type-name used to parse its inline
// content. <Geometry> is deliberately absent (WPF abstract — OUT-OF-SCOPE
// 11k-4, recorded in the spine docs). Returns "" for a non-value-type child.
[[nodiscard]] const char* value_type_element(std::string_view localName)
{
    if (localName == "Color")      { return "Color"; }
    if (localName == "Thickness")  { return "Thickness"; }
    if (localName == "Double")     { return "Double"; }
    if (localName == "FontFamily") { return "FontFamily"; }
    if (localName == "GridLength") { return "GridLength"; }
    return "";
}

// 11k-3 — converts an authored value-type element's INLINE CONTENT into a typed
// Value, WPF TypeConverter-faithful (parse at authoring time). FontFamily is a
// String (Vaml's FontFamily DP is string-backed); the others parse via their
// real parser/converter. Malformed content -> ValueConversionException
// {MalformedValue} (fail loud, never silent).
[[nodiscard]] Value convert_value_type_element(std::string_view localName,
                                               std::string_view literal)
{
    if (localName == "Color")
    {
        return Value::Color(parse_color(literal));
    }
    if (localName == "Thickness")
    {
        return Value::Thickness(parse_thickness(literal));
    }
    if (localName == "GridLength")
    {
        return Value::GridLength(parse_grid_length(literal));
    }
    if (localName == "Double")
    {
        return ValueConverterRegistry::global().convert("Double", literal);
    }
    if (localName == "FontFamily")
    {
        // String-backed (the FontFamily DP stores its family name as a string).
        return Value::String(std::string(literal));
    }
    // Unreachable (guarded by value_type_element), but fail loud anyway.
    throw ValueConversionException(
        ValueConversionError::UnknownType, std::string(localName), std::string(literal),
        "not an authorable value-type resource element (UnknownType)");
}

// 11k-4 — parses a plain decimal ASCII integer (a numeric brush id) into `out`.
// Returns false for any non-numeric / signed-exotic input (the caller skips).
[[nodiscard]] bool parse_int32(std::string_view s, std::int32_t& out) noexcept
{
    if (s.empty())
    {
        return false;
    }
    std::int32_t v = 0;
    std::size_t i = 0;
    bool neg = false;
    if (s[0] == '-' || s[0] == '+')
    {
        neg = (s[0] == '-');
        i = 1;
        if (i >= s.size())
        {
            return false;
        }
    }
    for (; i < s.size(); ++i)
    {
        const char c = s[i];
        if (c < '0' || c > '9')
        {
            return false;
        }
        v = v * 10 + (c - '0');
    }
    out = neg ? -v : v;
    return true;
}

// S091: the type-name a ValueType maps to for VALUE conversion. Only the tags
// the S089 built-in converters can produce are represented (Int32/Bool/Color/
// Thickness + S440's Double); String is handled by identity in convertLiteral
// and is NOT routed here. Returns an empty string for a value type with no
// converter (the caller throws UnknownType).
[[nodiscard]] std::string_view converterNameFor(ValueType t) noexcept
{
    switch (t)
    {
        case ValueType::Int32:     return "Int32";
        case ValueType::Bool:      return "Bool";
        case ValueType::Color:     return "Color";
        case ValueType::Thickness: return "Thickness";
        case ValueType::Double:    return "Double";   // S440: FontSize / Slider.* / Canvas.* route through the Double converter
        case ValueType::GridLength: return "GridLength"; // S601: Grid track / grid-length DPs ("Auto"/"1*"/"42")
        case ValueType::Point:      return "Point";      // S823: RenderTransformOrigin ("x,y")
        default:                   return "";
    }
}

// S091: idempotent startup. The reader depends on the GLOBAL element registry
// (S087) and the GLOBAL converter registry (S089) being populated. Registering
// twice is a no-op guard (mirrors the single-registration guard inside
// register_builtin_elements / register_builtin_converters), so calling this on
// every Load is cheap and safe. Documented single-threaded startup.
void ensure_startup_registrations()
{
    static bool done = false;
    if (!done)
    {
        register_builtin_elements();
        register_builtin_converters();
        register_builtin_enum_domains();   // S600: per-DP enum-domain table (A1)
        done = true;
    }
}

// S144: counts the NON-ROOT nodes in a parsed tree (used to reserve retained_).
[[nodiscard]] std::size_t count_non_root_descendants(const ParsedElement& el)
{
    std::size_t n = el.children.size();
    for (const ParsedElement& c : el.children)
    {
        n += count_non_root_descendants(c);
    }
    return n;
}

// S803 COMPOSITE owner-chain lookup. A DOTTED attribute key (`Grid.Row`,
// `Canvas.Left`, `Button.Command`) splits at the LAST dot into
// `(name = tail, owner = prefix)` and resolves natively as the (name, owner)
// composite — WPF-faithful (`RegisterAttached("Row", ..., typeof(Grid))`: owner
// is the declaring type, name is the bare tail; the dot is split-only, never
// stored). A BARE key (`Padding`, `Orientation`, `Text`, `Command`) has no
// owner segment in the markup; it resolves by walking the ELEMENT's DECLARED
// OWNER-CHAIN (WPF's XAML type-inheritance resolution — a DP's owner is its
// declaring type and a bare key resolves against the element's type hierarchy,
// so `Padding=5` on a Button hits owner "Control", `Text=...` on a TextBlock
// hits owner "TextBlock"). The chain is a static per-element-type table keyed
// on the element TYPE-NAME string (authored alongside the S087 factory table,
// no runtime reflection, no concrete-type header dependency), walked
// most-derived-first calling TryGet(name, owner) at each level. NO TryGetByName,
// NO name-flatten.

// S803 — resolve an OWNED attribute key to its global DependencyProperty.
//   * DOTTED key -> TryGet(tail, prefix) — explicit (name, owner), NO chain
//     (the dot is split-only; WPF-faithful: owner is the declaring type, name
//     is the bare tail).
//   * BARE key  -> codec::resolve_for_element(name, elementTypeName)
//     walks the element-type's DECLARED OWNER-CHAIN (the SINGLE shared
//     authority in DependencyProperty.cpp) calling TryGet(name, owner) at each
//     level — WPF's XAML type-inheritance DP resolution. NO TryGetByName, NO
//     name-flatten, NO duplicated table.
// `elementTypeName` is the authored/type-name of the built element. Returns
// nullptr when the (key, element) pair has no registered owner-level DP (the
// caller reports UnknownProperty).
[[nodiscard]] const vaml::DependencyProperty* lookup_dp_for_attr(
    std::string_view key, std::string_view elementTypeName)
{
    // The single authority resolves BOTH forms (DependencyProperty.cpp):
    //   * DOTTED key -> exact (name, owner) pair first, then the owner type's
    //     base-type walk (WPF FromName(name, ownerType)) — so a dotted authored
    //     `RadioButton.IsChecked` resolves the ToggleButton-declared shared DP
    //     through the honest single-authority base-owner registration.
    //   * BARE key -> the element type's declared owner-chain.
    return vaml::codec::resolve_for_element(key, elementTypeName);
}

// S803 — a DOUBLE math-literal converter for the drawing/geometry resource
// builders that ONLY need to parse an "x,y" / scalar Double pair (never a DP to
// SET on): converts the literal via the Double value converter, throwing
// ValueConversionException on a bad literal (the same contract the DP-based
// convertLiteral would impose). No fake DP, no bare-name lookup, no owner.
// int32 parse helper reused by the numeric brush-id path.
[[nodiscard]] Value convert_double_literal(std::string_view literal)
{
    return ValueConverterRegistry::global().convert("Double", literal);
}

} // namespace

VAML_CORE_EXPORT
Value VamlReader::convertLiteral(const DependencyProperty& dp,
                                 std::string_view literal)
{
    const ValueType bound = dp.metadata().boundType();

    // A String-typed property takes the literal verbatim (no converter).
    if (bound == ValueType::String)
    {
        return Value::String(std::string(literal)); // value PAST the parser holds owned data
    }

    // S1503 — Items / ItemsSource are ItemCollection-typed (WPF ItemCollection /
    // IEnumerable): an authored literal "a, b, c" builds an ItemCollection whose
    // items are the split string literals (each a Value::String — the WPF object).
    if (bound == ValueType::ItemCollection)
    {
        return Value::ItemCollection(
            std::make_shared<ItemCollection>(item_collection_from_string(std::string(literal))));
    }

    // S1503 — Selector.SelectedItem / SelectedValue are object-typed: a literal
    // attribute is boxed as a Value::Object holding the string value (the stored
    // tag must equal the DP's object bound type — PropertyMetadata::ensureTag).
    if (bound == ValueType::Object)
    {
        return Value::Object(std::string(literal));
    }

    // S600 (dep:S596) root A1 — TYPE-AWARE enum conversion. An Int32-typed DP
    // that DECLARES an enum domain (via EnumDomainRegistry) converts its literal
    // through that DP's OWN name->ordinal table (WPF Enum.Parse semantics): a
    // name resolves ONLY against the DP's declared members, and a name not in
    // the domain fails with MalformedValue (never a silent cross-cut guess).
    // A numeric literal is always valid on any Int32 DP (tried first). A DP
    // with NO registered domain keeps the numeric-only path — it does NOT enter
    // the old S440 cross-cut `enum_name_to_int32` behavior map.
    if (bound == ValueType::Int32)
    {
        // S600 (A1): TYPE-AWARE enum conversion shared with the S7 reader.
        return vaml::convert_int32_for_dp(dp, literal);
    }

    const std::string_view typeName = converterNameFor(bound);
    if (typeName.empty())
    {
        // A property whose bound type has no registered converter cannot be set
        // from a plain literal — UnknownType, since no target converter exists.
        throw ValueConversionException(
            ValueConversionError::UnknownType, std::string(), std::string(literal),
            "no value converter registered for the property's bound type (UnknownType)");
    }

    return ValueConverterRegistry::global().convert(typeName, literal);
}

// S643a (dep:S643) — HEX-COLOR LITERAL ON BrushId DPs. See the VamlReader.h
// member comment for the full design. Implements the WPF-faithful
// `Parsers.ParseBrush` analogue: numeric -> BrushId (unchanged), color ->
// allocate a fresh SolidColorBrush + defer registration, else -> MalformedValue.
VAML_CORE_EXPORT
Value VamlReader::convertBrushIdLiteral(const DependencyProperty& dp,
                                        DependencyObject* target,
                                        std::string_view literal)
{
    using vaml::Value;
    const bool isObject = (dp.metadata().boundType() == ValueType::Brush); // S643b-1 (D1)

    // 1) NUMERIC brush id — the GeometryDrawing / StaticResource numeric
    //    convention. Only the LEGACY BrushId DP keeps the numeric-id path
    //    (the internal render seam). A numeric literal on a Brush OBJECT DP is
    //    not WPF-faithful (WPF's BrushConverter has no numeric form for a Brush
    //    object) -> fails loud (MalformedValue), never silent.
    std::int32_t id = 0;
    if (parse_int32(literal, id))
    {
        if (!isObject)
        {
            return Value::BrushId(id);
        }
        throw ValueConversionException(
            ValueConversionError::MalformedValue, std::string(),
            std::string(literal),
            "a numeric literal on a Brush OBJECT DP is not WPF-faithful (a Brush "
            "object has no numeric id form); author a color literal (MalformedValue)");
    }

    // 2) COLOR literal (#RRGGBB/#AARRGGBB/#RGB/#ARGB or a WPF named color).
    //    The close counterpart of S602's parse_color building block. On success
    //    it yields a real parsed Color; a malformed literal throws the S089
    //    structured ValueConversionException(MalformedValue, "Color") which
    //    propagates (never silent), exactly as WPF's ParseHexColor throws
    //    FormatException.
    const Color c = parse_color(literal);

    // 3) Brush OBJECT DP (S643b-1 D1 CLOSED + S643b-4 D3): hold the color's SHARED
    //    FROZEN SolidColorBrush DIRECTLY in the DP as a Value::Brush object — the
    //    WPF-faithful `new SolidColorBrush(ParseHexColor(...))` (Parsers.cs:252-290)
    //    that WPF's TryGetFreezable SHARES for the same color (Brush.cs:55-77).
    //    Context-free, NO id registry, NO element registration; the DP holds the
    //    object the renderer reads. Same literal -> same shared frozen object (D3).
    if (isObject)
    {
        return Value::Brush(shared_frozen_solid_brush(c));
    }

    // 4) Legacy BrushId DP (the S643a seam): the colored brush needs a TARGET
    //    element whose resources dict the render-time find_for_element walk (via
    //    resolve_foreground_color) resolves. That target must be a UIElement
    //    (the only DO with the S360 element-resources slot). A color literal on
    //    a NON-UIElement target (e.g. GeometryDrawing.Brush, whose scalar id has
    //    no render resolution seam — see the 11k-4 recorded NO-GAP) fails loud
    //    rather than registering dead code.
    UIElement* ui = dynamic_cast<UIElement*>(target);
    if (ui == nullptr)
    {
        throw ValueConversionException(
            ValueConversionError::MalformedValue, std::string(),
            std::string(literal),
            "a color literal on a BrushId DP requires a UIElement target to "
            "register the brush under 'Brush:<id>' for render-time resolution "
            "(MalformedValue)");
    }

    // Assign a fresh high-base auto-id (never collides with app small ids) and
    // defer the registration: the brush is OWNED in pending_brushes_ only until
    // flush_pending_brushes() moves it into the element's resources dict (the
    // single owner). Fresh-object-per-conversion — a color on multiple elements
    // yields a separate brush per element, exactly like WPF.
    const std::int32_t autoId = next_auto_brush_id();
    auto brush = std::make_unique<SolidColorBrush>();
    (void)brush->set_color(c);
    pending_brushes_.push_back(PendingBrush{ ui, autoId, std::move(brush) });
    return Value::BrushId(autoId);
}

// S643a — flushes every pending literal brush into its target element's
// resources dict (see the member comment). Called at the end of build() so the
// children loop's authored <X.Resources> has already attached via
// set_element_resources (REPLACING the dict); here we MERGE into that existing
// dict (or create + attach a fresh one when the element never authored
// resources), so a BrushId color literal never clobbers an authored dictionary.
// The dict (via the S360 side-table) becomes the brush's SINGLE owner.
VAML_CORE_EXPORT
void VamlReader::flush_pending_brushes()
{
    for (PendingBrush& pending : pending_brushes_)
    {
        ResourceDictionary* dict = pending.target->resources();
        std::unique_ptr<ResourceDictionary> ownedDict;
        if (dict == nullptr)
        {
            ownedDict = std::make_unique<ResourceDictionary>();
            dict = ownedDict.get();
        }
        // The fresh-object-per-conversion auto-id is unique within one Load, so
        // a duplicate-key throw is impossible here (one-line collision guard).
        dict->set("Brush:" + std::to_string(pending.brushId), std::move(pending.brush));
        if (ownedDict)
        {
            vaml::detail::set_element_resources(pending.target, std::move(ownedDict));
        }
    }
    pending_brushes_.clear();
}

VAML_CORE_EXPORT
std::unique_ptr<DependencyObject> VamlReader::build(const ParsedElement& element,
                                                    std::size_t depth)
{
    // Step 1 — resolve into a live instance (global registry; unknown type
    // throws ElementResolutionException naming type + line:col — S088).
    std::unique_ptr<DependencyObject> obj = resolve_element(element);

    // 11j-2 (dep:S453) — RESOURCE-DICTIONARY as a LOADABLE ELEMENT (a standalone
    // `.xaml` root OR a nested legal position). A resolved `ResourceDictionary`
    // element is the ResourceDictionaryHolder; its authored children are the
    // RESOURCES (keyed, merged) captured via S453's build_resource_dictionary —
    // NEVER ordinary visual children. This reuses the existing capture verbatim
    // and attaches the owned dictionary to the holder.
    if (ResourceDictionaryHolder* rdh = dynamic_cast<ResourceDictionaryHolder*>(obj.get()))
    {
        std::unique_ptr<ResourceDictionary> dict =
            build_resource_dictionary(element, obj.get(), depth);
        rdh->set_dictionary(std::move(dict));
        return obj; // a resource store; nothing is retained as a visual child
    }

    // S454 — STYLE AUTHORING (the S362/S363 engine authored from .vaml). A
    // `<Style>` is a RESOURCE (a Dict capture / implicit-style), never a visual:
    // its TargetType/BasedOn/Setters/Triggers are consumed by build_style into
    // the live S362 data model, and the Style is returned as an OWNED dict
    // resource. This replaces the generic attribute/child handling for Style.
    if (Style* st = dynamic_cast<Style*>(obj.get()))
    {
        build_style(*st, element);
        return obj; // a resource; nothing is retamed as a visual child
    }

    // S460 (dep:S456) — BRUSH AUTHORING. A `<LinearGradientBrush>` is a RESOURCE
    // (captured by x:Key into the authored dict, registered under its "Brush:<id>"
    // convention), never a visual: its StartPoint/EndPoint + authored
    // `<GradientStop>` children are consumed into the brush's data model. A
    // `<GradientStop>` alone builds into a GradientStopHost (the authored stop is
    // folded into its owning brush by build_linear_gradient's property-element).
    if (LinearGradientBrush* lb = dynamic_cast<LinearGradientBrush*>(obj.get()))
    {
        build_linear_gradient(*lb, element);
        return obj; // a resource; nothing is retamed as a visual child
    }

    // 11k-4 (dep:11k-3/S453/S460) — VECTOR-DRAWING AUTHORING. A `<Geometry>`
    // concrete leaf, a `<GeometryDrawing>`/`<DrawingGroup>`, or a
    // `<DrawingBrush>`/`<DrawingImage>`/`<ImageBrush>` is a RESOURCE (captured
    // by x:Key into the authored dict, registered like a brush), never a visual.
    // Each is consumed into its owned data model by a dedicated builder (the
    // S460 build_linear_gradient precedent — child property-elements wire the
    // owned shared_ptr geometry/drawing graph). The abstract Geometry/Drawing
    // bases are NOT authorable (WPF-faithful: abstract + internal ctor) — only
    // the concrete DO leaves reach here.
    if (auto* pg = dynamic_cast<PathGeometry*>(obj.get()))
    {
        build_path_geometry(*pg, element);
        return obj;
    }
    if (auto* gg = dynamic_cast<GeometryGroup*>(obj.get()))
    {
        build_geometry_group(*gg, element, depth);
        return obj;
    }
    if (auto* rg = dynamic_cast<RectangleGeometry*>(obj.get()))
    {
        build_rectangle_geometry(*rg, element);
        return obj;
    }
    if (auto* eg = dynamic_cast<EllipseGeometry*>(obj.get()))
    {
        build_ellipse_geometry(*eg, element);
        return obj;
    }
    if (auto* gd = dynamic_cast<GeometryDrawing*>(obj.get()))
    {
        build_geometry_drawing(*gd, element, depth);
        return obj;
    }
    if (auto* dg = dynamic_cast<DrawingGroup*>(obj.get()))
    {
        build_drawing_group(*dg, element, depth);
        return obj;
    }
    if (auto* db = dynamic_cast<DrawingBrush*>(obj.get()))
    {
        build_drawing_brush(*db, element, depth);
        return obj;
    }
    if (auto* di = dynamic_cast<DrawingImage*>(obj.get()))
    {
        build_drawing_image(*di, element, depth);
        return obj;
    }
    if (auto* ib = dynamic_cast<ImageBrush*>(obj.get()))
    {
        build_image_brush(*ib, element);
        return obj;
    }

    // 11n-5 (dep:11k-4) — 3D-ROOT authoring. A `<Viewport3D>` builds into the
    // owned 3D scene root; its authored Visual3D/Model3D/Geometry3D/Camera
    // children build into the owned shared_ptr model graph (the 11k-4 owned-
    // graph precedent). The abstract bases (Visual3D/Model3D/Geometry3D/
    // Camera/Material) are NOT authorable as bare elements (WPF-faithful +
    // the 11k-4 abstract-base precedent); only the concrete DO leaves reach
    // here.
    if (auto* vp = dynamic_cast<Viewport3D*>(obj.get()))
    {
        build_viewport3d(*vp, element, depth);
        return obj;
    }
    if (auto* mv = dynamic_cast<ModelVisual3D*>(obj.get()))
    {
        build_model_visual3d(*mv, element, depth);
        return obj;
    }
    if (auto* mesh = dynamic_cast<MeshGeometry3D*>(obj.get()))
    {
        build_mesh_geometry3d(*mesh, element, depth);
        return obj;
    }
    if (auto* gm = dynamic_cast<GeometryModel3D*>(obj.get()))
    {
        build_geometry_model3d(*gm, element, depth);
        return obj;
    }
    if (auto* mg = dynamic_cast<Model3DGroup*>(obj.get()))
    {
        build_model3d_group(*mg, element, depth);
        return obj;
    }
    if (auto* dm = dynamic_cast<DiffuseMaterial*>(obj.get()))
    {
        build_diffuse_material(*dm, element);
        return obj;
    }
    if (auto* pc = dynamic_cast<PerspectiveCamera*>(obj.get()))
    {
        build_perspective_camera(*pc, element);
        return obj;
    }
    if (auto* oc = dynamic_cast<OrthographicCamera*>(obj.get()))
    {
        build_orthographic_camera(*oc, element);
        return obj;
    }

    // Step 2 — attributes: set plain-literal properties, CONSUME the S092
    // strands (Name/Class directives, isExtension retention, event routing).
    for (const ParsedAttribute& attr : element.attributes)
    {
        // --- 11d — DESIGN-TIME attributes stripped, never resolved. --------
        // WPF-faithful minimal guard: an attribute whose PREFIX is the designer
        // abbreviation (`d`) is DESIGN-TIME "crap" (d:DesignHeight,
        // d:DataContext, ...) — skip it verbatim, before ANY directive/value/
        // extension/property handling, so it never reaches the name-keyed
        // resolver and never throws UnknownProperty. This is prefix-keyed (not
        // per-file, not via a propagated ignorable set), so it covers the
        // attributes on any depth with no propagation cost. `mc:Ignorable` is
        // honored only as belt-and-suspenders: the `mc:Ignorable` declaration
        // itself is consumed here too (it is a markup-compatibility directive,
        // not a property), so a file that declares it still loads. The general
        // abbreviation/URI namespace model is the 11h/11i syntax work — NOT
        // this sprint (roadmap token added there).
        if (attr.prefix == "d" || attr.key == "mc:Ignorable" || attr.key == "Ignorable")
        {
            continue;
        }

        // --- S092 Strand A — x:Name / x:Class directives (now CONSUMED). ---
        // S083 classified these; S091 skipped them; S092 records them. The
        // x:Null -> S084 path remains deferred unchanged.
        if (attr.directive == XmlDirectiveType::Name)
        {
            // x:Name registry keys are INTERNED string_views (S144 — S140
            // discipline: pool-backed, stable for this thread, content-equal),
            // NOT owned std::string per entry (no owned-name gotcha). The
            // duplicate scan + named() both compare BY CONTENT.
            const std::string_view name = vaml::intern(attr.value);
            if (name_registered(names_, name))
            {
                // WPF-faithful: a name scope with a repeated name is an error;
                // fail loud, never silently last-wins. (DuplicateName — the one
                // genuinely-new reader error S092 introduces.)
                throw VamlReaderException(
                    VamlReaderError::DuplicateName, std::string(name),
                    "duplicate x:Name '" + std::string(name) + "'");
            }
            names_.emplace_back(name, obj.get());
            continue;
        }
        if (attr.directive == XmlDirectiveType::Class)
        {
            // Record the AUTHORED root class name only; binding it to an owner
            // object/type is Sprint 8 / S286 / InitializeComponent-analogue
            // (recorded NO-GAP, not silent). S094 (the error-taxonomy gate
            // this hand-off was recorded for) resolves the deferred decision:
            // x:Class is root-only by definition (WPF-faithful), so a Class
            // directive authored on a NON-root element is an authoring error —
            // fail loud, never silently overwrite root_class_ (last-wins hole).
            if (depth != 0)
            {
                throw VamlReaderException(
                    VamlReaderError::ClassOnNonRoot, std::string(attr.value),
                    "x:Class on a non-root element '" + std::string(attr.value) + "'");
            }
            root_class_ = std::string(attr.value);
            continue;
        }
        if (attr.directive == XmlDirectiveType::Key)
        {
            // x:Key stays DEFERRED at the reader (S092 -> S361 deferral). The
            // S361 StaticResource/DynamicResource resolution (BindResources /
            // ReapplyDynamicResources) is delivered at S361; the x:Key-to-
            // dictionary AUTHORING capture requires the `<X.Resources>` /
            // `<ResourceDictionary>` property-element syntax this parser does
            // NOT yet accept — so a bare x:Key on a non-resource child remains
            // a visual/tree element here (WPF-correct for this reader surface;
            // the GoldenDocs contract asserts exactly this). Recorded NO-GAP:
            // the x:Key dictionary-capture is the S360/S366-style resource-
            // authoring surface, NOT silently backfilled. (See writeup.)
            continue;
        }
        if (attr.directive != XmlDirectiveType::None)
        {
            // Remaining directives (x:Null -> S084): still deferred, recorded
            // NO-GAP, NOT silent.
            continue;
        }

        // --- S462 (dep:S461) — FrameworkElement `Name` attribute. ----------
        // A plain (non-directive) `Name="submitButton"` attribute registers the
        // built object in the S092 name registry ON PAR with `x:Name` (the
        // FrameworkElement.Name analogue is not a DP — it is the name-scope
        // identity, so the same interned-registry path is used). It does NOT set
        // a DP (no registered "Name" global DP exists; a control that later owns
        // a Name DP is a recorded-NO-GAP future surface). A duplicate Name, like
        // a duplicate x:Name, is the DuplicateName authoring error (never last-wins).
        if (attr.key == "Name")
        {
            const std::string_view name = vaml::intern(attr.value);
            if (name_registered(names_, name))
            {
                throw VamlReaderException(
                    VamlReaderError::DuplicateName, std::string(name),
                    "duplicate Name '" + std::string(name) + "'");
            }
            names_.emplace_back(name, obj.get());
            continue;
        }

        // --- S092 Strand C — event routing (MINIMAL REAL seed). ------------
        // S1583 — CLASSIFIER PRECEDENCE: DIRECTIVE -> PROPERTY -> EVENT. An
        // attribute resolves to a PROPERTY first (a real DP on the element's
        // owner-chain), and only when it is NOT a property does a declared
        // event-key (its tail in event_names_) route as an EVENT. So a key that
        // is both a DP and a declared event name is a PROPERTY (WPF: an
        // attribute resolves to a member; a real DP wins). S463 — the
        // RAISED-ATTACHED form `Owner.Event` (`StackPanel.Button.Click`) is
        // still recognized: its DP lookup fails, so its tail ("Click") routes as
        // an event. Never a property set, never an unknown-property throw.
        const std::string_view tail = event_tail(attr.key);
        const std::string_view elementTypeName =
            element.local_name.empty() ? element.tagName : element.local_name;
        const bool declaredEvent =
            std::find(event_names_.begin(), event_names_.end(), tail) != event_names_.end();
        if (declaredEvent && lookup_dp_for_attr(attr.key, elementTypeName) == nullptr)
        {
            deferred_event_handlers_.push_back(
                DeferredEventHandler{obj.get(), attr.key, attr.value});
            continue;
        }

        // --- S092 Strand B — deferred markup extensions (the S2 tag). -------
        // An S084-classified isExtension attribute ({Binding Title}) is NOT
        // skipped silently anymore: record it as a DeferredExtension with the
        // ORIGINAL source text retained verbatim (S2 tag). The reader does NOT
        // resolve the extension — S252/S253 (the Binding sprint) consumes these
        // records ("S2 tag: resolved by S252"). Never converted/set here.
        if (attr.isExtension)
        {
            deferred_extensions_.push_back(DeferredExtension{
                obj.get(), attr.key, attr.value,
                element.local_name.empty() ? element.tagName : element.local_name});
            continue;
        }

        // --- Ordinary plain-literal property (S091, unchanged). -------------
        // Resolve the property definition globally. S801 composite: a DOTTED
        // attribute key (`Grid.Row`) carries its OWNER in the last-dot prefix —
        // resolve natively as (name, owner). A BARE key (`Orientation`) has no
        // owner segment; it resolves via the GUARDED unique-name bridge (returns
        // the DP only when exactly one registration owns the name — MINIMAL
        // REAL, S803-resolved, never silently picks among ambiguous names).
        // An attribute naming a property with no global DependencyProperty ->
        // VamlReaderException (S091's unknown-property baseline; S094 owns the
        // full taxonomy).
        const std::string_view typeName = element.local_name.empty() ? element.tagName
                                                                     : element.local_name;
        const DependencyProperty* dp = lookup_dp_for_attr(attr.key, typeName);
        if (dp == nullptr)
        {
            report_unknown_property(
                std::string(attr.key),
                "unknown property '" + std::string(attr.key) + "'");
            continue;   // collect mode: skip the (never-valid) set, keep scanning
        }

        // S643a/S643b — a Brush-typed paint DP (Brush OBJECT — S643b-1) and a
        // legacy BrushId DP both take the literal through the brush converter:
        //   * ValueType::Brush   (TextBlock.Foreground, Border.BorderBrush,
        //     Shape.Fill/Stroke, InkCanvas.Background, ...) -> a Brush OBJECT,
        //   * ValueType::BrushId (shared Control Background/BorderBrush,
        //     GeometryDrawing.Brush/Pen — the internal id render seam) -> the
        //     S643a id path.
        // All other bound types use the unchanged generic literal converter.
        const ValueType bt = dp->metadata().boundType();
        const Value value =
            (bt == ValueType::Brush || bt == ValueType::BrushId)
                ? convertBrushIdLiteral(*dp, obj.get(), attr.value)
                : convertLiteral(*dp, attr.value);
        (void)obj->Set(dp->property_id(), value); // S803 composite (name, owner)
    }

    // 11k-11 (dep:11k-1) — GENERAL CONTENT-OWNER ROUTING. 11k-1's TextBlock-
    // scoped proof (`<TextBlock>label</TextBlock>` → Text DP) is GENERALIZED
    // into the declarative content→DP rule: an element registers a SINGLE
    // content-owning DP, and the reader routes that element's INLINE AUTHORED
    // TEXT through it IN DOCUMENT ORDER (the S085 mixed-content conscience note,
    // resolved IN-11K — the ordered stream is `element.contentRuns`, captured by
    // parse_vaml). The mapping follows WPF IAddChild / ContentControl:
    //   * TextBlock  → "Text" DP (11k-1's recipient, unchanged — a regression
    //     pinned by the 11k-1 suite);
    //   * Label      → "Content" DP (the ContentControl-family String content);
    //   * (other) content-owning containers route their SINGLE OBJECT child via
    //     the S440 finalize set_content slot, NOT a Text DP — handled after;
    //   * value-type/resource elements consume inline content as their parsed
    //     value (11k-3 build_resource_dictionary), NOT here.
    // Whitespace trim mirrors the S452 property-element literal path. The TEXT
    // runs are concatenated + trimmed as the DP value; the ordered contentRuns
    // STREAM (Text|Child) is what a mixed/interleaved authoring asserts (the
    // 11k-11 ordering proof) — the reader routes each TEXT run through the
    // content DP; child runs enter the visual tree (the children loop below),
    // preserving document order.
    {
        const char* contentDpName = nullptr;
        if (dynamic_cast<TextBlock*>(obj.get()) != nullptr) { contentDpName = "Text"; }
        else if (dynamic_cast<Label*>(obj.get()) != nullptr) { contentDpName = "Label.Content"; }

        if (contentDpName != nullptr)
        {
            const std::string_view typeName = element.local_name.empty() ? element.tagName
                                                                         : element.local_name;
            const DependencyProperty* dp = lookup_dp_for_attr(contentDpName, typeName);
            if (dp != nullptr)
            {
                // Build the routed text from the ORDERED contentRuns (the lossless
                // stream): concatenate every TEXT run IN DOCUMENT ORDER (a run is
                // the element's own text chunk; child runs are skipped here — they
                // are the visual children built by the loop below). This is the
                // mixed-content ordering honored (a test asserts run order).
                std::string orderedText;
                for (const ParsedElement::ContentRun& run : element.contentRuns)
                {
                    if (run.is_text)
                    {
                        orderedText += run.text;
                    }
                }
                // Fall back to the concatenated content when no runs were captured
                // (a defensive zero-case — path safety, not a silent default).
                if (element.contentRuns.empty())
                {
                    orderedText = element.content;
                }
                // Pursuant to the S452 literal trim: leading/trailing whitespace.
                const std::size_t b = orderedText.find_first_not_of(" \t\r\n");
                if (b != std::string::npos)
                {
                    const std::size_t e = orderedText.find_last_not_of(" \t\r\n");
                    orderedText = orderedText.substr(b, e - b + 1);
                }
                else
                {
                    orderedText.clear();
                }
                if (!orderedText.empty())
                {
                    const Value value = convertLiteral(*dp, orderedText);
                    (void)obj->Set(dp->property_id(), value);
                }
            }
        }
    }

    // Step 3 — property-elements (S452, the S366 NO-GAP hand-off RESOLVED) then
    // ordinary children (visual tree transfer, S440).
    //
    // S452 — a PROPERTY-ELEMENT is a child whose tag is `<X.Owner.Property>`
    // (dotted; the '.' is NOT a namespace separator per S082). It does NOT
    // produce a visual child; instead it SETS the named Property onto the
    // PARENT (this built instance) via the S043 attached-aware DP path:
    //   - an OBJECT child element (`<Button.Content><StackPanel/></Button.Content>`)
    //     → the owned built child is set as the parent's DP VALUE as
    //     `Value::UntypedPtr` (the object is reader-retained; x:Name/child
    //     directives still apply to it). This is the "populated via the DP
    //     path" headline: a property-element's object value lands on the named
    //     DP, not in the S121 visual children (a post-S440 ContentControl
    //     materialization is a later, recorded step — see the S452 scope note).
    //   - a literal/extension (`<Button.Background>Red</Button.Background>`,
    //     or `{StaticResource X}`) → converted/resolved through the same DP
    //     path (a converted literal or a deferred extension).
    // The property-element itself is KEPT OUT of the ordinary children
    // recursion (it is not a visual child). The owner name in `<Owner.Property>`
    // matches the PARENT's local type name — it is a self-referential
    // "this-element's Property" notation (WPF-faithful).
    //
    // S452 SCOPE BOUND (recorded NO-GAP, not silent): the property-element
    // SETS the named DP. Whether an object-valued DP (e.g. a Content DP) ALSO
    // enters the S121 visual children is ContentControl/control-material work
    // (11c/11x); a property-element is NOT auto-attached as a render child at
    // S452. This keeps S452 the clean seam S453/S454 ride (a Resources dict = an
    // owned object value; a Style = an owned object value) without pre-empting
    // ContentControl semantics.
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;

        // A bare `<ResourceDictionary>` as a normal child is an authoring error
        // (it has no visual meaning); it may only appear under `.Resources` /
        // `.MergedDictionaries`. HANDLED by build_resource_dictionary / the
        // property-element branch where legal.
        if (childLocal == "ResourceDictionary")
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string("ResourceDictionary"),
                "a <ResourceDictionary> may only appear inside <Owner.Resources> or "
                "<ResourceDictionary.MergedDictionaries>");
        }

        if (is_property_element(childLocal))
        {
            const auto [ownerName, propName] = split_property_element(childLocal);

            // --- S453 (dep:S452) — RESOURCE-DICTIONARY AUTHORING (the S366
            // NO-GAP hand-off RESOLVED). A `<X.Resources>` property-element
            // builds an OWNED ResourceDictionary and routes it into the S360
            // side-table (`set_element_resources`) — the resources dict IS the
            // S360 three-scope store, NOT a plain DP. Accepted-decision 3:
            // `<Owner.Resources>` routes into the side-table, never a DP Set.
            if (propName == "Resources")
            {
                UIElement* ownerUI = dynamic_cast<UIElement*>(obj.get());
                if (ownerUI == nullptr)
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string("Resources"),
                        "resources can only be authored on a UIElement (property-element 'Resources')");
                }
                // The `.Resources` may hold a single bare `<ResourceDictionary>`
                // (its children authored inside that dictionary element) or an
                // inline dictionary (children authored directly under `.Resources`).
                std::unique_ptr<ResourceDictionary> ownedDict;
                if (child.children.size() == 1 &&
                    (child.children[0].local_name.empty() ? child.children[0].tagName
                                                          : child.children[0].local_name) ==
                        "ResourceDictionary")
                {
                    ownedDict = build_resource_dictionary(child.children[0], obj.get(), depth);
                }
                else
                {
                    ownedDict = build_resource_dictionary(child, obj.get(), depth);
                }
                detail::set_element_resources(ownerUI, std::move(ownedDict));
                continue; // NOT a visual child
            }

            // --- 11j-7 (dep:S454) — ELEMENT-LEVEL `<Owner.Triggers>`. -------
            // The corpus authors `<Window.Triggers>` / `<UserControl.Triggers>`
            // as element-level trigger sets (S454 authored ONLY `<Style.Triggers>`).
            // The `<Owner.Triggers>` children (PropertyTrigger / DataTrigger with
            // their child <Setter>s) are parsed into the SAME live S362 trigger
            // model a Style carries and attached to the element (the owned per-
            // element trigger set; triggers are behavior, not a DP — mirroring
            // Style's storage). Authoring is fully real + parseable; element-level
            // EVALUATION (re-evaluate on DP match) is the recorded continuation to
            // the control-material/content step (S454 styles already evaluate).
            if (propName == "Triggers")
            {
                DependencyObject* target = obj.get();
                std::vector<Trigger> trigs;
                for (const ParsedElement& trig : child.children)
                {
                    const std::string_view tl = trig.local_name.empty() ? trig.tagName
                                                                        : trig.local_name;
                    if (tl == "PropertyTrigger")
                    {
                        std::string prop;
                        std::string value;
                        for (const ParsedAttribute& a : trig.attributes)
                        {
                            if (a.directive == XmlDirectiveType::None && a.key == "Property")
                            {
                                prop = a.value;
                            }
                            else if (a.directive == XmlDirectiveType::None && a.key == "Value")
                            {
                                value = a.value;
                            }
                        }
                        // S803: resolve the trigger's Property against the OWNER
                        // element's type (the `<Owner.Triggers>` authoring target).
                        const std::string_view ownerType =
                            element.local_name.empty() ? element.tagName : element.local_name;
                        const DependencyProperty* tdp = lookup_dp_for_attr(prop, ownerType);
                        if (tdp == nullptr)
                        {
                            throw VamlReaderException(
                                VamlReaderError::UnknownProperty, prop,
                                "unknown PropertyTrigger target property '" + prop + "'");
                        }
                        PropertyTrigger pt;
                        pt.property = tdp->property_id();
                        pt.value = convertLiteral(*tdp, value);
                        for (const ParsedElement& ts : trig.children)
                        {
                            if ((ts.local_name.empty() ? ts.tagName : ts.local_name) == "Setter")
                            {
                                Setter s;
                                parse_setter(ts, std::string(ownerType), s);
                                pt.setters.push_back(std::move(s));
                            }
                        }
                        trigs.push_back(Trigger::MakeProperty(std::move(pt)));
                    }
                    else if (tl == "DataTrigger")
                    {
                        std::string binding;
                        std::string value;
                        for (const ParsedAttribute& a : trig.attributes)
                        {
                            if (a.directive == XmlDirectiveType::None && a.key == "Binding")
                            {
                                binding = a.value;
                            }
                            else if (a.directive == XmlDirectiveType::None && a.key == "Value")
                            {
                                value = a.value;
                            }
                        }
                        if (binding.empty())
                        {
                            throw VamlReaderException(
                                VamlReaderError::UnknownProperty, "Binding",
                                "a <DataTrigger> must name a 'Binding' path");
                        }
                        DataTrigger dt;
                        dt.path = PropertyPath::parse(binding);
                        dt.value = Value::String(value);
                        const std::string_view ownerType =
                            element.local_name.empty() ? element.tagName : element.local_name;
                        for (const ParsedElement& ts : trig.children)
                        {
                            if ((ts.local_name.empty() ? ts.tagName : ts.local_name) == "Setter")
                            {
                                Setter s;
                                parse_setter(ts, std::string(ownerType), s);
                                dt.setters.push_back(std::move(s));
                            }
                        }
                        trigs.push_back(Trigger::MakeData(std::move(dt)));
                    }
                    // 11k-5 — `EventTrigger` element-level authoring. WPF-FAITHFUL:
                    // Actions-based container, NOT Setter-based (Property/Data
                    // triggers carry Setters; EventTrigger carries TriggerActions).
                    // At 11k-5 ONLY the container (RoutedEvent required + optional
                    // SourceName) is parsed into the S362 model. The Actions payload
                    // (BeginStoryboard → Storyboard/DoubleAnimation) + its
                    // TriggerAction::Invoke evaluation are the recorded NO-GAP
                    // continuations owned by the 11e/11f/11g tokens (roadmap), resolved
                    // at S510. Fails loudly (never silent) if RoutedEvent is missing.
                    else if (tl == "EventTrigger")
                    {
                        std::string routedEvent;
                        std::string sourceName;
                        for (const ParsedAttribute& a : trig.attributes)
                        {
                            if (a.directive == XmlDirectiveType::None && a.key == "RoutedEvent")
                            {
                                routedEvent = a.value;
                            }
                            else if (a.directive == XmlDirectiveType::None && a.key == "SourceName")
                            {
                                sourceName = a.value;
                            }
                        }
                        if (routedEvent.empty())
                        {
                            throw VamlReaderException(
                                VamlReaderError::UnknownProperty, "RoutedEvent",
                                "an <EventTrigger> must name a 'RoutedEvent'");
                        }
                        EventTrigger et;
                        et.eventName = vaml::intern(routedEvent);
                        et.sourceName = sourceName.empty() ? std::string_view{}
                                                           : vaml::intern(sourceName);
                        // An <EventTrigger> carries an Actions collection whose concrete
                        // TriggerAction content is authored by the 11f/11g tokens; it is
                        // NOT Setter children. Any child authored here is a forward action
                        // (accepted, held by the owning token) rather than a Setter.
                        trigs.push_back(Trigger::MakeEvent(et));
                    }
                    else
                    {
                        throw VamlReaderException(
                            VamlReaderError::UnknownProperty, std::string(tl),
                            "unknown element-level trigger child '" + std::string(tl) + "'");
                    }
                }
                elementTriggers_.emplace_back(target, std::move(trigs));
                continue; // NOT a visual child
            }

            // --- S502/S503 (dep:S501) — `i:Interaction.Behaviors` (the Microsoft.
            // Xaml.Behaviors interactive surface). The WPF `<Owner.Interaction.
            // Behaviors>` property-element (owner `Interaction`, prop `Behaviors` —
            // the `i:Interaction.Behaviors` attached list) authors the behaviors
            // attached to THIS element. Only the fully-authored behavior family is
            // consumed here (an EventTrigger + its InvokeCommandAction children);
            // anything else fails loud (never silent). A non-UIElement owner has no
            // i:Interaction.Behaviors (fail loud).
            if (ownerName == "Interaction" && propName == "Behaviors")
            {
                UIElement* behaviorHost = dynamic_cast<UIElement*>(obj.get());
                if (behaviorHost == nullptr)
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string("Interaction.Behaviors"),
                        "i:Interaction.Behaviors can only be authored on a UIElement");
                }
                build_behaviors(behaviorHost, child, depth);
                continue; // NOT a visual child
            }

            // --- S500/S503 — `<ListBox.ItemTemplate>` / `<ListView.ItemTemplate>`
            // (the S500 DataTemplate authored from .vaml). The single authored
            // child (e.g. `<TextBlock/>`) becomes the DataTemplate's content ROOT;
            // the template is set as the ListBox's ItemTemplate + the ListBox
            // renders N per-item ContentPresenters (S500 render_items). The
            // DataTemplate is reader-owned (owned_templates_) since the ListBox
            // holds only the non-owning observer pointer.
            if (propName == "ItemTemplate")
            {
                ListBox* list = dynamic_cast<ListBox*>(obj.get());
                if (list == nullptr)
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(propName),
                        "an ItemTemplate can only be authored on a <ListBox>/<ListView>");
                }
                if (child.children.size() != 1)
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(propName),
                        "an ItemTemplate requires exactly ONE authored content child");
                }
                std::unique_ptr<DependencyObject> authored = build(child.children[0], depth + 1);
                UIElement* authoredUI = dynamic_cast<UIElement*>(authored.get());
                if (authoredUI == nullptr)
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(propName),
                        "an ItemTemplate content root must be a UIElement");
                }
                // Transfer ownership of the authored content subtree into the
                // DataTemplate's template root (the DataTemplate OWNS it).
                auto templ = std::make_unique<DataTemplate>();
                templ->set_template_root(
                    std::unique_ptr<UIElement>(static_cast<UIElement*>(authored.release())));
                DataTemplate* templRaw = templ.get();
                owned_templates_.push_back(std::move(templ));
                list->set_item_template_object(templRaw);
                (void)list->render_items(); // N per-item ContentPresenters
                continue; // NOT a visual child
            }

            // --- 11j-9 (dep:S131) — `<Grid.RowDefinitions>` / `<Grid.ColumnDefinitions>`
            // markup authoring. S131's Grid track vectors exist in code
            // (set_row_definitions/set_column_definitions); the MARKUP has no DP
            // (RowDefinitions is real member state, not a DP — a bogus object DP
            // would shadow the track container). This arm wires the property-element
            // surface onto the code-level API: the authored `<RowDefinition Width=..>`
            // / `<ColumnDefinition Width=..>` children's Width/Height attributes are
            // parsed into GridLengths (Auto / numeric Pixel / "N*" Star) + handed to
            // grid->set_row_definitions / set_column_definitions.
            if (propName == "RowDefinitions" || propName == "ColumnDefinitions")
            {
                Grid* grid = dynamic_cast<Grid*>(obj.get());
                if (grid == nullptr)
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(propName),
                        "RowDefinitions/ColumnDefinitions can only be authored on a <Grid>");
                }
                const bool isColumns = (propName == "ColumnDefinitions");
                std::vector<ColumnDefinition> cols;
                std::vector<RowDefinition> rows;
                for (const ParsedElement& def : child.children)
                {
                    const std::string_view dl = def.local_name.empty() ? def.tagName
                                                                       : def.local_name;
                    const bool isColumnDef = (dl == "ColumnDefinition");
                    const bool isRowDef = (dl == "RowDefinition");
                    if (isColumns ? !isColumnDef : !isRowDef)
                    {
                        throw VamlReaderException(
                            VamlReaderError::UnknownProperty, std::string(dl),
                            std::string(isColumns ? "ColumnDefinitions" : "RowDefinitions") +
                                " may only contain <" +
                                std::string(isColumns ? "ColumnDefinition" : "RowDefinition") +
                                "> children (got '" + std::string(dl) + "')");
                    }
                    // Read the Width (column) / Height (row) attribute into a
                    // GridLength: "Auto"/"auto" -> Auto; a numeric -> Pixel;
                    // "N*" / "*" -> Star; malformed -> structured error.
                    const std::string_view lenAttr = isColumns ? "Width" : "Height";
                    std::string_view len;
                    for (const ParsedAttribute& a : def.attributes)
                    {
                        if (a.directive == XmlDirectiveType::None && a.key == lenAttr)
                        {
                            len = a.value;
                            break;
                        }
                    }
                    if (len.empty())
                    {
                        // No explicit length -> an Auto track (GridLength default).
                        len = "Auto";
                    }
                    GridLength gl = parse_grid_length(len);
                    if (isColumns)
                    {
                        ColumnDefinition cd;
                        cd.width = gl;
                        cols.push_back(cd);
                    }
                    else
                    {
                        RowDefinition rd;
                        rd.height = gl;
                        rows.push_back(rd);
                    }
                }
                if (isColumns)
                {
                    grid->set_column_definitions(std::move(cols));
                }
                else
                {
                    grid->set_row_definitions(std::move(rows));
                }
                continue; // NOT a visual child
            }

            // The OWNER name in a property-element must match the parent's type
            // name (it is "this.Element's Property"). We don't enforce a match
            // here beyond the dotted form: the property name is set on THIS
            // parent regardless (the S043 DP path resolves `propName` against
            // the parent). The owner portion is validated for a well-formed
            // dotted name by is_property_element.
            (void)ownerName;

            // Resolve the named property's global definition. An unknown dotted
            // property -> the S091 UnknownProperty reader error naming the key.
            // S801 composite: the registered NAME is what the DP was authored
            // under — for an attached/property-element DP that is the FULL
            // dotted string (e.g. "Grid.Row" owner "Grid", "RichTextBox.Text"
            // owner "RichTextBox"); for a plain instance DP it is a BARE name
            // (e.g. "Padding" owner "Control", the test "S452Content" owner
            // "S452_Owner"). `ownerName` above is the authoring ELEMENT's type,
            // NOT the registration owner, so it must not be prepended. Resolve
            // the propName: a dotted propName carries its own owner (composite
            // try); a bare propName walks the parent element's declared owner-
            // chain.
            const std::string_view typeName = element.local_name.empty() ? element.tagName
                                                                         : element.local_name;
            const DependencyProperty* dp = lookup_dp_for_attr(propName, typeName);
            if (dp == nullptr)
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, std::string(propName),
                    "unknown property '" + std::string(propName) + "' (property-element)");
            }

            // Content: EXACTLY ONE value. That value is either
            //   (a) an OBJECT child element — built (recursively), retained,
            //       and set as the parent's DP via Value::UntypedPtr; or
            //   (b) inline text/extension/literal — converted via convertLiteral
            //       (or deferred as an extension), set through the DP path.
            if (child.children.size() == 1)
            {
                // (a) object value: build the child, retain it, set as UntypedPtr.
                //
                // S823 — RENDERTRANSFORM OBJECT VALUE. When the DP is the
                // WPF-faithful Transform-typed RenderTransform (owner "UIElement"),
                // the object child is a TRANSFORM LEAF (<RotateTransform>/
                // <ScaleTransform>/<TranslateTransform>/<MatrixTransform>), authored
                // by the reader-local build_transform (NOT the element factory —
                // the transform types are not factory built-ins). It is set as
                // Value::Transform(shared_ptr<Transform>) — the object the DP
                // holds — matching WPF `RenderTransform` (UIElement.cs:1335-1340).
                if (dp->metadata().boundType() == ValueType::Transform)
                {
                    std::shared_ptr<vaml::Transform> t =
                        build_transform(child.children[0]);
                    (void)obj->Set(dp->property_id(), Value::Transform(std::move(t)));
                }
                else
                {
                    std::unique_ptr<DependencyObject> owned = build(child.children[0], depth + 1);
                    DependencyObject* raw = owned.get();
                    raw->set_parent(obj.get()); // S039 parent-link (the object is reader-retained)
                    retained_.push_back(std::move(owned));
                    // 11j-8 (dep:S036): the object-typed WPF `Tag` is mapped to a
                    // String-typed DP here (option A — the scalar literal path is the
                    // corpus's PRIMARY use, and VAML's typed Value cannot hold an
                    // arbitrary object in a single bound-typed slot). An OBJECT
                    // `<X.Tag><SomeObject/></X.Tag>` is therefore built + RETAINED
                    // (+ parent-linked) so it is represented in the load result, but
                    // NOT set as the scalar DP value (an UntypedPtr would mismatch
                    // the String-typed Tag and throw). WPF-faithful: the object slot
                    // accepts a scalar (string) OR an object; VAML represents the
                    // scalar on the DP and the object as reader-retained state.
                    if (propName != "Tag")
                    {
                        (void)obj->Set(dp->property_id(), Value::UntypedPtr(raw));
                    }
                }
            }
            else if (!child.content.empty())
            {
                // (b) inline literal (after trimming whitespace): convert to the
                // DP's bound type and set.
                std::string lit = child.content;
                // Trim leading/trailing whitespace (multi-line authored literals).
                const std::size_t b = lit.find_first_not_of(" \t\r\n");
                if (b != std::string::npos)
                {
                    const std::size_t e = lit.find_last_not_of(" \t\r\n");
                    lit = lit.substr(b, e - b + 1);
                }
                else
                {
                    lit.clear();
                }
                if (!lit.empty())
                {
                    const Value value = convertLiteral(*dp, lit);
                    (void)obj->Set(dp->property_id(), value);
                }
                // An extension authored as element content (e.g. a multiline
                // {StaticResource}) is recorded as a deferred extension on the
                // PARENT (the property-element's owner) exactly like an attribute
                // extension — so S361 BindResources resolves it.
                const std::string_view contentView = child.content;
                if (!contentView.empty() && contentView.front() == '{' && contentView.back() == '}')
                {
                    deferred_extensions_.push_back(DeferredExtension{
                        obj.get(), propName, vaml::intern(contentView),
                        element.local_name.empty() ? element.tagName : element.local_name});
                }
            }
            // An empty property-element `<Owner.Property/>` is the degenerate
            // zero case (skip — nothing to set).
            continue; // NOT a visual child — keep it out of the recursion below.
        }

        // --- Ordinary visual child (S440 transfer into the S121 tree). ------
        std::unique_ptr<DependencyObject> childObj = build(child, depth + 1);
        childObj->set_parent(obj.get()); // S039/S041 parent-link + inheritance-scope seed
        retained_.push_back(std::move(childObj));
    }

    // S643a — flush the literal-color brushes recorded on THIS element's
    // BrushId DPs. Runs after the children loop so an authored <X.Resources>
    // (attached above via set_element_resources) is merged, never clobbered.
    flush_pending_brushes();

    // Step 4 — the caller owns the root; children live in `retained_` until
    // the S440 finalize_visual_tree() hand-off (see that method).
    return obj;
}

VAML_CORE_EXPORT
std::unique_ptr<ResourceDictionary> VamlReader::build_resource_dictionary(
    const ParsedElement& resourceDict, DependencyObject* parent, std::size_t depth)
{
    // S453 — builds an OWNED ResourceDictionary from a parsed dictionary element.
    //
    // Each DIRECT authored child is a resource captured BY ITS x:Key (the S361
    // hand-off RESOLVED): the child is built (via build(), so a <Style> /
    // <SolidColorBrush> / nested whatever) and `set(key, owned object)` — an
    // S360 Object resource owned by the dictionary. The x:Key whose capture was
    // DEFERRED at S092 (`attr.directive == Key`) now becomes REAL for resource-
    // dictionary children: authored resources reach the S360 store.
    //
    // Children are the S360 merge semantics:
    //   - a plain resource child (x:Key) -> set(key, owned object);
    //   - a `<ResourceDictionary.MergedDictionaries>` property-element -> each
    //     nested `<ResourceDictionary>` child is built + `merge_with(child)`
    //     (self-wins + sibling-last-wins, the existing S360 semantics).
    //
    // A child with NO x:Key (and not a MergedDictionaries container) is an
    // authoring error — resources must be keyed — -> structured VamlReader
    // exception. A duplicate x:Key in one dictionary -> ResourceAlreadyRegistered
    // (the S360 dedupe-throws-unchanged contract).

    auto dict = std::make_unique<ResourceDictionary>();

    for (const ParsedElement& child : resourceDict.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;

        // --- MergedDictionaries property-element -------------------------
        if (childLocal == "ResourceDictionary.MergedDictionaries" ||
            childLocal == "MergedDictionaries")
        {
            for (const ParsedElement& mergedChild : child.children)
            {
                const std::string_view mcLocal = mergedChild.local_name.empty()
                                                     ? mergedChild.tagName
                                                     : mergedChild.local_name;
                if (mcLocal != "ResourceDictionary")
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(mcLocal),
                        "MergedDictionaries contains a non-<ResourceDictionary> child");
                }
                // Build the merged child dictionary + merge (self-wins /
                // sibling-last-wins — the existing S360 merge semantics).
                auto mergedDict = build_resource_dictionary(mergedChild, parent, depth);
                dict->merge_with(*mergedDict);
                // Keep the merged dictionary alive: it must outlive the parent.
                // The S360 merge is a BORROWED child (non-owning). We retain the
                // owned merged dictionary here (reader-owned, per-Load cleared).
                owned_merged_.push_back(std::move(mergedDict));
            }
            continue;
        }

        // --- A plain authored resource: x:Key -> set(key, owned object). ----
        // Find the x:Key directive on the child.
        std::string_view key;
        bool haveKey = false;
        for (const ParsedAttribute& a : child.attributes)
        {
            if (a.directive == XmlDirectiveType::Key)
            {
                key = a.value;
                haveKey = true;
                break;
            }
        }

        // 11k-3 — AUTHORABLE VALUE-TYPE RESOURCE ELEMENT. A child whose local
        // name is a value type (<Color>/<FontFamily>/<Double>/<Thickness>/
        // <GridLength>) is authored FROM ITS INLINE CONTENT into a typed Value
        // (WPF-faithful — the element's TypeConverter runs at parse time) and
        // stored as a PLAIN resource. Plain (not Object) is REQUIRED: S361
        // apply_markup applies a Plain entry directly to a DP via Set, whereas
        // an Object value resource is rejected on a value DP (TargetNotApplied).
        // This is the promotion of the existing value *parsers* (S089
        // parse_color/parse_thickness, S440 Double converter, 11j-3
        // parse_grid_length) to authorable *element* types for the
        // Themes.Colors/Theme.FontFamily/Themes.Layouts/AddPhysicianWindow
        // patterns. <Geometry> is deliberately ABSENT (WPF Geometry is abstract,
        // not authorable as a bare element — OUT-OF-SCOPE(11k-4), recorded in the
        // spine docs, NOT a silent omission).
        const std::string_view valueTypeName = value_type_element(childLocal);
        if (!valueTypeName.empty())
        {
            if (!haveKey)
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, std::string(childLocal),
                    "an authored value-type resource ('" + std::string(childLocal) +
                        "') must carry an x:Key");
            }
            // Trim leading/trailing whitespace of the inline content.
            std::string lit = child.content;
            const std::size_t b = lit.find_first_not_of(" \t\r\n");
            if (b != std::string::npos)
            {
                const std::size_t e = lit.find_last_not_of(" \t\r\n");
                lit = lit.substr(b, e - b + 1);
            }
            else
            {
                lit.clear();
            }
            Value value = convert_value_type_element(childLocal, lit);
            try
            {
                dict->set(vaml::intern(key), ResourceValue(std::move(value)));
            }
            catch (const ResourceAlreadyRegistered&)
            {
                throw ResourceAlreadyRegistered("resource key already registered");
            }
            continue;
        }

        std::unique_ptr<DependencyObject> resource = build(child, depth + 1);
        DependencyObject* raw = resource.get();
        if (parent != nullptr)
        {
            raw->set_parent(parent); // the owned resource is parent-linked to the owner
        }

        // S454 — IMPLICIT STYLE: a `<Style>` with NO x:Key is an implicit style
        // for its TargetType, registered under the S363 lookup key
        // "Style:{TargetType}" (what find_implicit_style / apply_implicit_style
        // resolve). An explicitly-keyed `<Style x:Key>` is captured under its
        // x:Key. Any OTHER resource without an x:Key is an authoring error.
        std::string captureKey;
        if (haveKey)
        {
            captureKey.assign(key);
        }
        else if (Style* st = dynamic_cast<Style*>(resource.get()))
        {
            if (st->target_type().empty())
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, std::string(childLocal),
                    "an implicit <Style> (no x:Key) must declare a TargetType "
                    "(implicit-style key resolution 'Style:{TargetType}')");
            }
            captureKey = "Style:" + st->target_type();
        }
        else
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(childLocal),
                "an authored resource in a ResourceDictionary must carry an x:Key "
                "(resource '" + std::string(childLocal) + "' has none)");
        }

        dict->set(vaml::intern(captureKey), std::move(resource));
        (void)raw;
    }

    // S454 — record this built dictionary as a search target for Style BasedOn
    // resolution (find_style_by_key walks these to wire a derived Style's base).
    built_dicts_.push_back(dict.get());

    return dict;
}

// ---------------------------------------------------------------------------
// S823 — TRANSFORM AUTHORING (the S643b Brush-object closure mirror). The
// RenderTransform DP is WPF-faithful OBJECT-typed: it holds a `Transform`
// (UIElement.cs:1335-1340), and the authored per-element Transform leaves
// (RotateTransform/ScaleTransform/TranslateTransform/MatrixTransform) compose
// the resolved Matrix2D the renderer folds. The transform types are NOT
// FrameworkElement/UIElement (they derive Transform : GeneralTransform :
// Freezable : DependencyObject), so they are NOT engine built-ins — this
// reader-local builder authors them inside the RenderTransform property-element
// value. ADR-018 zero locks.
// ---------------------------------------------------------------------------

VAML_CORE_EXPORT
std::shared_ptr<vaml::Transform> VamlReader::build_transform(const ParsedElement& element)
{
    const std::string_view el = element.local_name.empty() ? element.tagName
                                                           : element.local_name;

    // A small per-leaf parser for the authored attribute.
    auto dbl = [&](const std::string_view key, float dflt) -> float
    {
        for (const ParsedAttribute& a : element.attributes)
        {
            if (a.directive == XmlDirectiveType::None && a.key == key)
            {
                return static_cast<float>(convert_double_literal(a.value).get<double>());
            }
        }
        return dflt;
    };

    if (el == "TranslateTransform")
    {
        auto t = std::make_shared<TranslateTransform>(dbl("X", 0.0f), dbl("Y", 0.0f));
        return t;
    }
    if (el == "ScaleTransform")
    {
        auto s = std::make_shared<ScaleTransform>(
            dbl("ScaleX", 1.0f), dbl("ScaleY", 1.0f),
            dbl("CenterX", 0.0f), dbl("CenterY", 0.0f));
        return s;
    }
    if (el == "RotateTransform")
    {
        auto r = std::make_shared<RotateTransform>();
        r->set_angle(dbl("Angle", 0.0f));
        r->set_center(dbl("CenterX", 0.0f), dbl("CenterY", 0.0f));
        return r;
    }
    if (el == "MatrixTransform")
    {
        // MatrixTransform holds a raw affine: authored as inline content
        // "M11,M12,M21,M22,Dx,Dy" (WPF MatrixConverter comma-separated affine).
        Matrix2D m;
        std::size_t pos = 0;
        std::string_view vals6 = element.content; // "M11,M12,M21,M22,Dx,Dy"
        float out[6] = {};
        int n = 0;
        for (; n < 6; ++n)
        {
            if (pos >= vals6.size())
                break;
            const std::size_t c = vals6.find(',', pos);
            const std::size_t end = (c == std::string_view::npos) ? vals6.size() : c;
            if (end == pos)
                break;
            out[n] = static_cast<float>(
                convert_double_literal(vals6.substr(pos, end - pos)).get<double>());
            pos = end + 1;
        }
        if (n == 6)
        {
            m.m11 = out[0]; m.m12 = out[1];
            m.m21 = out[2]; m.m22 = out[3];
            m.dx  = out[4]; m.dy  = out[5];
        }
        // A bare <MatrixTransform/> (no content) stays identity.
        return std::make_shared<MatrixTransform>(m);
    }

    throw VamlReaderException(
        VamlReaderError::UnknownProperty, std::string(el),
        "not an authorable transform leaf: '" + std::string(el) + "' (expected "
        "<RotateTransform>/<ScaleTransform>/<TranslateTransform>/<MatrixTransform>)");
}

VAML_CORE_EXPORT
void VamlReader::build_gradient_stop(GradientStopHost& stop, const ParsedElement& element)
{
    // Consumes the authored `<GradientStop Color= Offset=/>` attributes into the
    // stop's Color/Offset DPs (the S043 attached-aware Set path). GradientStop
    // has NO child elements (a stop is a scalar pair, not a container); a child
    // is an authoring error — fail loud, never silently ignored.
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue; // x:Key directives on a stop are ignored (a stop is owned)
        }
        if (attr.isExtension)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(attr.key),
                "a <GradientStop> attribute cannot be a markup extension ('" +
                    std::string(attr.key) + "')");
        }
        const std::string_view typeName = element.local_name.empty() ? element.tagName
                                                                     : element.local_name;
        const DependencyProperty* dp = lookup_dp_for_attr(attr.key, typeName);
        if (dp == nullptr)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(attr.key),
                "unknown <GradientStop> attribute '" + std::string(attr.key) + "'");
        }
        const Value value = convertLiteral(*dp, attr.value);
        (void)stop.Set(dp->property_id(), value);
    }
    if (!element.children.empty())
    {
        throw VamlReaderException(
            VamlReaderError::UnknownProperty, std::string(element.local_name.empty() ? element.tagName
                                                                                      : element.local_name),
            "a <GradientStop> may not contain child elements");
    }
}

VAML_CORE_EXPORT
void VamlReader::build_linear_gradient(LinearGradientBrush& brush, const ParsedElement& element)
{
    // Consumes the authored `<LinearGradientBrush/>` content into its data model:
    //   StartPoint="x,y" / EndPoint="x,y"  (attribute values, "x,y" Double pairs)
    //   <LinearGradientBrush.GradientStops>  (a property-element whose authored
    //       <GradientStop Color= Offset=/> children are folded into the ordered
    //       stop vector — WPF's GradientStopCollection analogue).
    // The brush is a RESOURCE (never a visual child); its stops are pure data.

    // --- Attributes: StartPoint / EndPoint (Double "x,y" pairs). ----------
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue; // x:Key handled by the dict capture
        }
        if (attr.isExtension)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(attr.key),
                "a <LinearGradientBrush> attribute cannot be a markup extension ('" +
                    std::string(attr.key) + "')");
        }
        if (attr.key == "StartPoint")
        {
            // "x,y" -> two Double literals (the S440 Double converter via the
            // registered GradientStop.Point DPs we reuse by name).
            const std::string_view v = attr.value;
            const std::size_t comma = v.find(',');
            if (comma == std::string_view::npos)
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, std::string("StartPoint"),
                    "StartPoint must be a 'x,y' Double pair");
            }
            const Value x = convert_double_literal(
                v.substr(0, comma));
            const Value y = convert_double_literal(
                v.substr(comma + 1));
            brush.set_start_point(x.get<double>(), y.get<double>());
        }
        else if (attr.key == "EndPoint")
        {
            const std::string_view v = attr.value;
            const std::size_t comma = v.find(',');
            if (comma == std::string_view::npos)
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, std::string("EndPoint"),
                    "EndPoint must be a 'x,y' Double pair");
            }
            const Value x = convert_double_literal(
                v.substr(0, comma));
            const Value y = convert_double_literal(
                v.substr(comma + 1));
            brush.set_end_point(x.get<double>(), y.get<double>());
        }
    }

    // --- Children: GradientStops (WPF [ContentProperty("GradientStops")]).
    // S603 (root A4): WPF `GradientBrush` declares `[ContentProperty("GradientStops")]`
    // (GradientBrush.cs:24), so BOTH authoring forms are legal WPF:
    //   (a) a BARE `<GradientStop>` child directly under the brush — folded into
    //       the stops list (the content-property form, the WPF-primary shape),
    //   (b) the `<LinearGradientBrush.GradientStops>` property-element whose own
    //       children are the GradientStops.
    // Both converge on the SAME ordered stop vector.
    auto fold_stop = [&](const ParsedElement& stopEl)
    {
        const std::string_view stopLocal = stopEl.local_name.empty() ? stopEl.tagName
                                                                     : stopEl.local_name;
        if (stopLocal != "GradientStop")
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(stopLocal),
                "a <LinearGradientBrush> GradientStops may only contain "
                "<GradientStop> children (got '" + std::string(stopLocal) + "')");
        }
        GradientStopHost stopHost;
        build_gradient_stop(stopHost, stopEl);
        brush.add_stop(GradientStop{ stopHost.color(), stopHost.offset() });
    };

    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;
        if (is_property_element(childLocal))
        {
            // Property-element form: <LinearGradientBrush.GradientStops>.
            if (split_property_element(childLocal).second != "GradientStops")
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, std::string(childLocal),
                    "a <LinearGradientBrush> may only contain "
                    "<LinearGradientBrush.GradientStops> or bare <GradientStop> "
                    "children (got '" + std::string(childLocal) + "')");
            }
            for (const ParsedElement& stopEl : child.children)
            {
                fold_stop(stopEl);
            }
        }
        else
        {
            // Bare <GradientStop> content-property form (WPF GradientStops
            // ContentProperty — the audit's "got 'GradientStop'" rejection).
            fold_stop(child);
        }
    }
}

// ---------------------------------------------------------------------------
// 11k-4 — VECTOR-DRAWING AUTHORING helpers.
//
// WPFLESS-CONVENTION: a `<X>.<Prop>` property-element whose content is an
// OBJECT child element is built + RETAINED + wired into the parent's OWNED
// shared_ptr (the drawing/geometry graph). Unlike the generic property-element
// arm (which sets an UntypedPtr DP value), these DPs are NOT global-registered
// scalar DPs — they are OWNED object slots (WPF's Drawing/DrawingImage/Drawing
// are object-typed, not scalar). So the 11k-4 builders read the authored child
// elements directly and wire the shared_ptr graph, mirroring how build_linear_
// gradient consumes its property-element children.
// ---------------------------------------------------------------------------

VAML_CORE_EXPORT
DependencyObject* VamlReader::build_retained_child(const ParsedElement& el,
                                                   DependencyObject* parent,
                                                   std::size_t depth)
{
    std::unique_ptr<DependencyObject> owned = build(el, depth + 1);
    DependencyObject* raw = owned.get();
    if (parent != nullptr)
    {
        raw->set_parent(parent);
    }
    retained_.push_back(std::move(owned));
    return raw;
}

VAML_CORE_EXPORT
std::vector<DependencyObject*> VamlReader::build_property_children(
    const ParsedElement& propEl, DependencyObject* parent, std::size_t depth)
{
    std::vector<DependencyObject*> out;
    for (const ParsedElement& ch : propEl.children)
    {
        out.push_back(build_retained_child(ch, parent, depth));
    }
    return out;
}

VAML_CORE_EXPORT
void VamlReader::build_path_geometry(PathGeometry& geom, const ParsedElement& element)
{
    // Attributes: Figures (path data) + FillRule (Int32). `Figures` is parsed +
    // fail-loud (never silent) by set_figures.
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue; // x:Key handled by the dict capture
        }
        if (attr.isExtension)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(attr.key),
                "a <PathGeometry> attribute cannot be a markup extension ('" +
                    std::string(attr.key) + "')");
        }
        if (attr.key == "Figures")
        {
            (void)geom.set_figures(std::string(attr.value));
        }
        else if (attr.key == "FillRule")
        {
            // S803 composite: FillRule is registered under "PathGeometry" (the
            // authored element type) — resolve via the standard owner-chain.
            const DependencyProperty* dp = lookup_dp_for_attr("FillRule", "PathGeometry");
            const Value v = convertLiteral(*dp, attr.value);
            (void)geom.set_fill_rule(v.type() == ValueType::Int32 ? v.get<std::int32_t>() : 0);
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_geometry_group(GeometryGroup& group, const ParsedElement& element, std::size_t depth)
{
    // A <GeometryGroup> owns authored child geometry leaves (its `.Children`).
    // Each child element is a Geometry leaf (PathGeometry/GeometryGroup/..).
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;
        if (is_property_element(childLocal))
        {
            // <GeometryGroup.Children> property-element (optional; children may
            // also be authored directly under the group).
            if (split_property_element(childLocal).second == "Children")
            {
                for (const ParsedElement& gchild : child.children)
                {
                    DependencyObject* raw = build_retained_child(gchild, &group, depth);
                    if (auto* g = dynamic_cast<Geometry*>(raw))
                    {
                        // Retain a shared_ptr over the READER-OWNED object; the
                        // group keeps a borrowed (non-owning over our own
                        // retention) reference via shared ownership is not
                        // possible without double-ownership — so we hold the raw
                        // through a shared_ptr pointing at the same object; the
                        // reader's retained_ keeps it alive. The group's
                        // shared_ptr is for the vulkan rasterizer's consumption.
                        group.add_geometry(std::shared_ptr<Geometry>(g, [](Geometry*) {}));
                    }
                }
                continue;
            }
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(childLocal),
                "a <GeometryGroup> may only contain <GeometryGroup.Children> or "
                "geometry children (got '" + std::string(childLocal) + "')");
        }
        DependencyObject* raw = build_retained_child(child, &group, depth);
        if (auto* g = dynamic_cast<Geometry*>(raw))
        {
            group.add_geometry(std::shared_ptr<Geometry>(g, [](Geometry*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_rectangle_geometry(RectangleGeometry& geom, const ParsedElement& element)
{
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.isExtension)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(attr.key),
                "a <RectangleGeometry> attribute cannot be a markup extension ('" +
                    std::string(attr.key) + "')");
        }
        if (attr.key == "Rect")
        {
            (void)geom.set_rect(std::string(attr.value));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_ellipse_geometry(EllipseGeometry& geom, const ParsedElement& element)
{
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.isExtension)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(attr.key),
                "a <EllipseGeometry> attribute cannot be a markup extension ('" +
                    std::string(attr.key) + "')");
        }
        if (attr.key == "RadiusX")
        {
            const Value v = convert_double_literal(attr.value);
            (void)geom.set_radius_x(v.get<double>());
        }
        else if (attr.key == "RadiusY")
        {
            const Value v = convert_double_literal(attr.value);
            (void)geom.set_radius_y(v.get<double>());
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_geometry_drawing(GeometryDrawing& drawing, const ParsedElement& element, std::size_t depth)
{
    // Attributes: Brush/Pen (BrushId) + PenThickness (Double) + optionally
    // Geometry (as an attribute is not typical; the owned Geometry is the
    // <GeometryDrawing.Geometry> property-element).
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.isExtension)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(attr.key),
                "a <GeometryDrawing> attribute cannot be a markup extension ('" +
                    std::string(attr.key) + "')");
        }
        if (attr.key == "Brush")
        {
            // S643a (dep:S643) — a GeometryDrawing Brush stays on the NUMERIC
            // brush-id path (the corpus's {StaticResource} form is a deferred
            // extension, resolved by S361). A literal COLOR string (`#RRGGBB`)
            // on GeometryDrawing.Brush is NOT routed here: GeometryDrawing is
            // NOT a UIElement, so convertBrushIdLiteral's register-onto-target
            // seam (the render-time find_for_element walk) has no resolution
            // consumer — wiring a color there would register dead, unresolvable
            // code (verified against WPF: GeometryDrawing.Brush is a Brush
            // OBJECT passed straight to DrawGeometry, not an id; VAML's scalar
            // BrushId + representative_color()-returns-black has no render seam
            // yet). The resolvable hex-color surface is the UIElement BrushId-DP
            // path (convertBrushIdLiteral -> resolve_foreground_color), delivered
            // by S643a. The GeometryDrawing brush-COLOR surface needs a render
            // consumer (a real target element + DrawGeometry for it) — recorded
            // NO-GAP, OWNED by the S400/S401 per-control material surface, NOT
            // a silent backfill here. Numeric brush attrs are unchanged.
            std::int32_t bid = 0;
            if (parse_int32(attr.value, bid))
            {
                (void)drawing.set_brush(bid);
            }
        }
        else if (attr.key == "Pen")
        {
            std::int32_t pid = 0;
            if (parse_int32(attr.value, pid))
            {
                (void)drawing.set_pen(pid);
            }
        }
        else if (attr.key == "PenThickness")
        {
            // S803 composite: PenThickness is registered under "GeometryDrawing".
            const DependencyProperty* dp = lookup_dp_for_attr("PenThickness", "GeometryDrawing");
            const Value v = convertLiteral(*dp, attr.value);
            (void)drawing.set_pen_thickness(v.get<double>());
        }
    }
    // <GeometryDrawing.Geometry>/<GeometryDrawing.Pen>/<GeometryDrawing.Brush>
    // property-elements. S603 (root A4): WPF `GeometryDrawing` (Drawing.cs +
    // Generated/GeometryDrawing.cs) has NO `[ContentProperty]`; its settable
    // children are the THREE owned property-elements `.Geometry`, `.Pen`, `.Brush`
    // (DependencyProperties). The audit-failed "may only contain .Geometry (got
    // 'GeometryDrawing.Pen')" rejection is the defect — the parser now accepts
    // all three. VAML's GeometryDrawing stores Pen/Brush as SCALAR BrushIds
    // (set_pen/set_brush), so a `.Pen`/`.Brush` property-element carries the id
    // as its INLINE CONTENT (e.g. `<GeometryDrawing.Pen>5</...>`), mirroring
    // the attribute form's parse_int32; `.Geometry` carries an owned Geometry child.
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;
        if (is_property_element(childLocal))
        {
            const auto [ownerName, propName] = split_property_element(childLocal);
            if (propName == "Pen" || propName == "Brush")
            {
                // Scalar id property-element: the authored id rides the element's
                // inline CONTENT (vaml's scalar BrushId/pen-id model). A
                // non-numeric content is an authoring error (fail loud).
                std::int32_t id = 0;
                if (!parse_int32(child.content, id))
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(propName),
                        "<GeometryDrawing." + std::string(propName) +
                            "> must carry a numeric id as its inline content");
                }
                if (propName == "Pen")
                {
                    (void)drawing.set_pen(id);
                }
                else
                {
                    (void)drawing.set_brush(id);
                }
                continue;
            }
            if (propName != "Geometry")
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, std::string(childLocal),
                    "a <GeometryDrawing> may only contain <GeometryDrawing.Geometry>, "
                    "<GeometryDrawing.Pen>, or <GeometryDrawing.Brush> "
                    "property-elements (got '" + std::string(childLocal) + "')");
            }
            auto kids = build_property_children(child, &drawing, depth);
            if (!kids.empty())
            {
                if (auto* g = dynamic_cast<Geometry*>(kids.front()))
                {
                    drawing.set_geometry(std::shared_ptr<Geometry>(g, [](Geometry*) {}));
                }
                else
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(propName),
                        "<GeometryDrawing.Geometry> must contain a <Geometry> leaf");
                }
            }
            continue;
        }
        // A bare geometry child may also be authored directly.
        DependencyObject* raw = build_retained_child(child, &drawing, depth);
        if (auto* g = dynamic_cast<Geometry*>(raw))
        {
            drawing.set_geometry(std::shared_ptr<Geometry>(g, [](Geometry*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_drawing_group(DrawingGroup& group, const ParsedElement& element, std::size_t depth)
{
    // Attributes: Transform (Matrix2D) optional.
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.key == "Transform")
        {
            // Minimal: a transform literal is accepted via the Matrix2D value
            // path (S208). Full authored transform markup is a later touch.
            (void)group.set_transform(vaml::Matrix2D::identity());
        }
    }
    // Children: authored Drawing leaves (and optionally a <DrawingGroup.Children>
    // property-element).
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;
        if (is_property_element(childLocal) &&
            split_property_element(childLocal).second == "Children")
        {
            for (const ParsedElement& gchild : child.children)
            {
                DependencyObject* raw = build_retained_child(gchild, &group, depth);
                if (auto* d = dynamic_cast<Drawing*>(raw))
                {
                    group.add_drawing(std::shared_ptr<Drawing>(d, [](Drawing*) {}));
                }
            }
            continue;
        }
        DependencyObject* raw = build_retained_child(child, &group, depth);
        if (auto* d = dynamic_cast<Drawing*>(raw))
        {
            group.add_drawing(std::shared_ptr<Drawing>(d, [](Drawing*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_drawing_brush(DrawingBrush& brush, const ParsedElement& element, std::size_t depth)
{
    // <DrawingBrush.Drawing> property-element (or a direct Drawing child) -> the
    // owned authored Drawing.
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;
        if (is_property_element(childLocal) &&
            split_property_element(childLocal).second == "Drawing")
        {
            auto kids = build_property_children(child, &brush, depth);
            if (!kids.empty())
            {
                if (auto* d = dynamic_cast<Drawing*>(kids.front()))
                {
                    brush.set_drawing(std::shared_ptr<Drawing>(d, [](Drawing*) {}));
                }
                else
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string("Drawing"),
                        "<DrawingBrush.Drawing> must contain a <Drawing> leaf");
                }
            }
            continue;
        }
        // A bare Drawing child authored directly under the brush.
        DependencyObject* raw = build_retained_child(child, &brush, depth);
        if (auto* d = dynamic_cast<Drawing*>(raw))
        {
            brush.set_drawing(std::shared_ptr<Drawing>(d, [](Drawing*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_drawing_image(DrawingImage& image, const ParsedElement& element, std::size_t depth)
{
    // <DrawingImage.Drawing> property-element (or a direct Drawing child).
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;
        if (is_property_element(childLocal) &&
            split_property_element(childLocal).second == "Drawing")
        {
            auto kids = build_property_children(child, &image, depth);
            if (!kids.empty())
            {
                if (auto* d = dynamic_cast<Drawing*>(kids.front()))
                {
                    image.set_drawing(std::shared_ptr<Drawing>(d, [](Drawing*) {}));
                }
            }
            continue;
        }
        DependencyObject* raw = build_retained_child(child, &image, depth);
        if (auto* d = dynamic_cast<Drawing*>(raw))
        {
            image.set_drawing(std::shared_ptr<Drawing>(d, [](Drawing*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_image_brush(ImageBrush& brush, const ParsedElement& element)
{
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.isExtension)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, std::string(attr.key),
                "an <ImageBrush> attribute cannot be a markup extension ('" +
                    std::string(attr.key) + "')");
        }
        if (attr.key == "ImageSource")
        {
            (void)brush.set_image_source(std::string(attr.value));
        }
    }
}

// ---------------------------------------------------------------------------
// 11n-5 — 3D-ROOT authoring builders (the 11k-4 owned-shared_ptr graph precedent)
// ---------------------------------------------------------------------------

namespace {

// Parses N space/comma-separated floats; throws MalformedValue on a short/
// malformed stream. Used by the 3D position/index/triangle authoring paths.
std::vector<float> parse_floats(const std::string_view s, const char* what)
{
    std::vector<float> out;
    std::size_t pos = 0;
    while (pos < s.size())
    {
        while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == ',' ||
                                  s[pos] == '\r' || s[pos] == '\n'))
        {
            ++pos;
        }
        if (pos >= s.size())
        {
            break;
        }
        const char* start = s.data() + pos;
        char* end = nullptr;
        const double v = std::strtod(start, &end);
        if (end == start)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty,
                std::string(what),
                "malformed numeric stream '" + std::string(s) + "'");
        }
        out.push_back(static_cast<float>(v));
        pos += static_cast<std::size_t>(end - start);
    }
    return out;
}

vaml::Point3D parse_point3d(const std::string_view s, const char* what)
{
    const std::vector<float> f = parse_floats(s, what);
    if (f.size() < 3)
    {
        throw VamlReaderException(
            VamlReaderError::UnknownProperty, std::string(what),
            "a Point3D requires 'x y z' (got '" + std::string(s) + "')");
    }
    return { f[0], f[1], f[2] };
}

vaml::Vector3D parse_vector3d(const std::string_view s, const char* what)
{
    const vaml::Point3D p = parse_point3d(s, what);
    return { p.x, p.y, p.z };
}

double parse_double(const std::string_view s, const char* what)
{
    if (s.empty())
    {
        throw VamlReaderException(
            VamlReaderError::UnknownProperty, std::string(what),
            "expected a numeric value (got empty)");
    }
    const std::string tmp(s);
    char* end = nullptr;
    const double v = std::strtod(tmp.c_str(), &end);
    if (end == tmp.c_str())
    {
        throw VamlReaderException(
            VamlReaderError::UnknownProperty, std::string(what),
            "malformed numeric value '" + tmp + "'");
    }
    return v;
}

} // namespace

VAML_CORE_EXPORT
void VamlReader::build_mesh_geometry3d(MeshGeometry3D& mesh, const ParsedElement& element, std::size_t depth)
{
    (void)depth;
    // Attributes: Positions ("x,y,z x,y,z ...") + TriangleIndices ("0 1 2 ...")
    // + Transform (a "m11,m12,..." Matrix3D literal).
    std::string positions;
    std::string indices;
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.key == "Positions")
        {
            positions = attr.value;
        }
        else if (attr.key == "TriangleIndices")
        {
            indices = attr.value;
        }
        else if (attr.key == "Transform")
        {
            (void)mesh.set_transform(vaml::Matrix3D::identity());
        }
    }
    if (!positions.empty())
    {
        std::vector<vaml::Point3D> pts;
        const std::vector<float> f = parse_floats(positions, "Positions");
        const std::size_t n = f.size() / 3;
        for (std::size_t i = 0; i < n; ++i)
        {
            pts.push_back({ f[i * 3], f[i * 3 + 1], f[i * 3 + 2] });
        }
        mesh.set_positions(pts);
    }
    if (!indices.empty())
    {
        std::vector<std::int32_t> idx;
        const std::vector<float> f = parse_floats(indices, "TriangleIndices");
        for (const float v : f)
        {
            idx.push_back(static_cast<std::int32_t>(v));
        }
        mesh.set_triangle_indices(idx);
    }
}

VAML_CORE_EXPORT
void VamlReader::build_model_visual3d(ModelVisual3D& visual, const ParsedElement& element, std::size_t depth)
{
    // Children: a <ModelVisual3D.Content> property-element (a Model3D leaf) or
    // a bare Model3D child -> the owned content.
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal =
            child.local_name.empty() ? child.tagName : child.local_name;
        if (is_property_element(childLocal) &&
            split_property_element(childLocal).second == "Content")
        {
            auto kids = build_property_children(child, &visual, depth + 1);
            if (!kids.empty())
            {
                if (auto* m = dynamic_cast<Model3D*>(kids.front()))
                {
                    visual.set_content(std::shared_ptr<Model3D>(m, [](Model3D*) {}));
                }
            }
            continue;
        }
        DependencyObject* raw = build_retained_child(child, &visual, depth + 1);
        if (auto* m = dynamic_cast<Model3D*>(raw))
        {
            visual.set_content(std::shared_ptr<Model3D>(m, [](Model3D*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_diffuse_material(DiffuseMaterial& material, const ParsedElement& element)
{
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.key == "Color")
        {
            (void)material.set_color(vaml::parse_color(attr.value));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_geometry_model3d(GeometryModel3D& model, const ParsedElement& element, std::size_t depth)
{
    // Children: <GeometryModel3D.Geometry> (a MeshGeometry3D) + a
    // <GeometryModel3D.Material> (a DiffuseMaterial); or a bare geometry child.
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal =
            child.local_name.empty() ? child.tagName : child.local_name;
        if (is_property_element(childLocal))
        {
            const auto [ownerName, propName] = split_property_element(childLocal);
            if (propName == "Geometry")
            {
                auto kids = build_property_children(child, &model, depth + 1);
                if (!kids.empty())
                {
                    if (auto* g = dynamic_cast<Geometry3D*>(kids.front()))
                    {
                        model.set_geometry(std::shared_ptr<Geometry3D>(g, [](Geometry3D*) {}));
                    }
                }
            }
            else if (propName == "Material")
            {
                auto kids = build_property_children(child, &model, depth + 1);
                if (!kids.empty())
                {
                    if (auto* m = dynamic_cast<Material*>(kids.front()))
                    {
                        model.set_material(std::shared_ptr<Material>(m, [](Material*) {}));
                    }
                }
            }
            continue;
        }
        DependencyObject* raw = build_retained_child(child, &model, depth + 1);
        if (auto* g = dynamic_cast<Geometry3D*>(raw))
        {
            model.set_geometry(std::shared_ptr<Geometry3D>(g, [](Geometry3D*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_model3d_group(Model3DGroup& group, const ParsedElement& element, std::size_t depth)
{
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal =
            child.local_name.empty() ? child.tagName : child.local_name;
        if (is_property_element(childLocal) &&
            split_property_element(childLocal).second == "Children")
        {
            for (const ParsedElement& gchild : child.children)
            {
                DependencyObject* raw = build_retained_child(gchild, &group, depth + 1);
                if (auto* m = dynamic_cast<Model3D*>(raw))
                {
                    group.add_model(std::shared_ptr<Model3D>(m, [](Model3D*) {}));
                }
            }
            continue;
        }
        DependencyObject* raw = build_retained_child(child, &group, depth + 1);
        if (auto* m = dynamic_cast<Model3D*>(raw))
        {
            group.add_model(std::shared_ptr<Model3D>(m, [](Model3D*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_perspective_camera(PerspectiveCamera& camera, const ParsedElement& element)
{
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.key == "Position")       { (void)camera.set_position(parse_point3d(attr.value, "Position")); }
        else if (attr.key == "LookDirection") { (void)camera.set_target(parse_point3d(attr.value, "LookDirection")); }
        else if (attr.key == "Target")    { (void)camera.set_target(parse_point3d(attr.value, "Target")); }
        else if (attr.key == "UpDirection"){ (void)camera.set_up(parse_vector3d(attr.value, "UpDirection")); }
        else if (attr.key == "FieldOfView"){ (void)camera.set_field_of_view(parse_double(attr.value, "FieldOfView")); }
        else if (attr.key == "NearPlaneDistance") { (void)camera.set_near_plane(parse_double(attr.value, "NearPlaneDistance")); }
        else if (attr.key == "FarPlaneDistance")  { (void)camera.set_far_plane(parse_double(attr.value, "FarPlaneDistance")); }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_orthographic_camera(OrthographicCamera& camera, const ParsedElement& element)
{
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue;
        }
        if (attr.key == "Position")       { (void)camera.set_position(parse_point3d(attr.value, "Position")); }
        else if (attr.key == "LookDirection") { (void)camera.set_target(parse_point3d(attr.value, "LookDirection")); }
        else if (attr.key == "Target")    { (void)camera.set_target(parse_point3d(attr.value, "Target")); }
        else if (attr.key == "UpDirection"){ (void)camera.set_up(parse_vector3d(attr.value, "UpDirection")); }
        else if (attr.key == "Width")     { (void)camera.set_width(parse_double(attr.value, "Width")); }
        else if (attr.key == "NearPlaneDistance") { (void)camera.set_near_plane(parse_double(attr.value, "NearPlaneDistance")); }
        else if (attr.key == "FarPlaneDistance")  { (void)camera.set_far_plane(parse_double(attr.value, "FarPlaneDistance")); }
    }
}

VAML_CORE_EXPORT
void VamlReader::build_viewport3d(Viewport3D& viewport, const ParsedElement& element, std::size_t depth)
{
    // Children: authored Visual3D leaves (ModelVisual3D) -> the 3D child list;
    // a <Viewport3D.Camera> property-element -> the owned Camera.
    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal =
            child.local_name.empty() ? child.tagName : child.local_name;
        if (is_property_element(childLocal))
        {
            const auto [ownerName, propName] = split_property_element(childLocal);
            if (propName == "Camera")
            {
                auto kids = build_property_children(child, &viewport, depth + 1);
                if (!kids.empty())
                {
                    if (auto* cam = dynamic_cast<Camera*>(kids.front()))
                    {
                        (void)viewport.set_camera(
                            std::shared_ptr<Camera>(cam, [](Camera*) {}));
                    }
                }
            }
            continue;
        }
        DependencyObject* raw = build_retained_child(child, &viewport, depth + 1);
        if (auto* v = dynamic_cast<Visual3D*>(raw))
        {
            viewport.add_visual3d_child(std::shared_ptr<Visual3D>(v, [](Visual3D*) {}));
        }
    }
}

VAML_CORE_EXPORT
void VamlReader::parse_setter(const ParsedElement& el, std::string owner, Setter& out)
{
    // Reads a `<Setter Property="P" Value="V"/>` (or the trigger-child variant)
    // into `out`.
    std::string prop;
    std::string value;
    for (const ParsedAttribute& a : el.attributes)
    {
        if (a.directive != XmlDirectiveType::None)
        {
            continue; // x:Key etc. are not setter fields
        }
        if (a.key == "Property")
        {
            prop = a.value;
        }
        else if (a.key == "Value")
        {
            value = a.value;
        }
    }
    if (prop.empty())
    {
        throw VamlReaderException(
            VamlReaderError::UnknownProperty, owner,
            "a <Setter> must name a 'Property' (in " + owner + ")");
    }

    const DependencyProperty* dp = lookup_dp_for_attr(prop, owner);
    if (dp == nullptr)
    {
        throw VamlReaderException(
            VamlReaderError::UnknownProperty, prop,
            "unknown setter target property '" + prop + "' (in " + owner + ")");
    }

    // A {StaticResource K} / {DynamicResource K} Value -> the reference SetterValue.
    const ResourceMarkup rm = parse_resource_markup(value);
    if (rm.recognized)
    {
        if (rm.kind == ResourceReferenceKind::Static)
        {
            out = Setter{dp->property_id(), SetterValue::StaticResource(rm.key)};
            return;
        }
        if (rm.kind == ResourceReferenceKind::Dynamic)
        {
            out = Setter{dp->property_id(), SetterValue::DynamicResource(rm.key)};
            return;
        }
    }
    // A {TemplateBinding T} Value -> the control-DP read SetterValue (S365).
    const std::string_view sv = value;
    const std::string_view tbMark = "{TemplateBinding ";
    if (sv.size() > tbMark.size() + 1 && sv.substr(0, tbMark.size()) == tbMark &&
        sv.back() == '}')
    {
        const std::string_view inner =
            sv.substr(tbMark.size(), sv.size() - tbMark.size() - 1);
        out = Setter{dp->property_id(), SetterValue::TemplateBinding(inner)};
        return;
    }

    // S643a (WPF paint-DP compliance): a Style setter targeting a BrushId DP.
    // WPF holds a Brush OBJECT in the setter (registered on the applied
    // element); VAML's BrushId mapping is registered at APPLY time (there is no
    // element here to register on). So a NUMERIC literal stays a brush id, and a
    // COLOR literal is deferred as Value::Color — apply_value_to (StyleApplier)
    // registers it on the target element via register_element_brush and sets the
    // resulting BrushId.
    if (dp->metadata().boundType() == ValueType::BrushId)
    {
        std::int32_t bid = 0;
        if (parse_int32(value, bid))
        {
            out = Setter{dp->property_id(), SetterValue::Literal(Value::BrushId(bid))};
            return;
        }
        const Color deferred = parse_color(value); // throws MalformedValue on a bad literal
        out = Setter{dp->property_id(), SetterValue::Literal(Value::Color(deferred))};
        return;
    }

    // S643b-1 (D1): a Style setter targeting a Brush OBJECT DP (Background/
    // Foreground/BorderBrush/Fill/Stroke). WPF holds a Brush OBJECT in the
    // setter (registered/built on the applied element); VAML's object is built
    // at APPLY time (there is no element to hold it here). So a COLOR literal is
    // deferred as Value::Color — apply_value_to (StyleApplier, the S643b object
    // branch) builds the SolidColorBrush OBJECT on the target element. A numeric
    // literal is NOT WPF-faithful on a Brush object -> fails loud (MalformedValue).
    if (dp->metadata().boundType() == ValueType::Brush)
    {
        const Color deferred = parse_color(value); // throws MalformedValue on a bad literal
        out = Setter{dp->property_id(), SetterValue::Literal(Value::Color(deferred))};
        return;
    }

    // A plain literal (converted to the property's bound type).
    out = Setter{dp->property_id(), SetterValue::Literal(convertLiteral(*dp, value))};
}

VAML_CORE_EXPORT
void VamlReader::build_behaviors(UIElement* owner, const ParsedElement& element,
                                 std::size_t /*depth*/)
{
    // S502/S503 — the `i:Interaction.Behaviors` interactive surface. Each
    // authored behavior child is built + attached to `owner`'s BehaviorCollection.
    // The fully-authored behavior family: an `<EventTrigger EventName>` (the
    // interactivity one — DISTINCT from the System.Windows Style.Triggers one,
    // D3) that owns `<InvokeCommandAction Command=... CommandParameter=...>`
    // actions. Anything else fails loud (never silent).
    BehaviorCollection* col = get_element_behaviors(*owner);

    for (const ParsedElement& bhv : element.children)
    {
        const std::string_view bl = bhv.local_name.empty() ? bhv.tagName : bhv.local_name;
        if (bl == "EventTrigger")
        {
            // The interactivity EventTrigger behavior (this is the `i:` surface).
            std::string eventName;
            for (const ParsedAttribute& a : bhv.attributes)
            {
                if (a.directive == XmlDirectiveType::None && a.key == "EventName")
                {
                    eventName = a.value;
                }
            }
            if (eventName.empty())
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, "EventName",
                    "an interactivity <EventTrigger> must name an 'EventName'");
            }
            auto trigger = std::make_unique<InteractivityEventTrigger>();
            trigger->set_event_name(eventName);

            // The action children (`<InvokeCommandAction Command=...>`).
            for (const ParsedElement& act : bhv.children)
            {
                const std::string_view al =
                    act.local_name.empty() ? act.tagName : act.local_name;
                if (al != "InvokeCommandAction")
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(al),
                        "an interactivity <EventTrigger> may only contain "
                        "<InvokeCommandAction> children (got '" + std::string(al) + "')");
                }
                std::string commandName;
                std::string param;
                for (const ParsedAttribute& a : act.attributes)
                {
                    if (a.directive != XmlDirectiveType::None)
                    {
                        continue;
                    }
                    if (a.key == "Command" || a.key == "CommandParameter")
                    {
                        // Command may be a bare name or `{Command Name}` markup.
                        std::string val(a.value);
                        const std::string_view mark = "{Command ";
                        if (val.size() > mark.size() && val.substr(0, mark.size()) == mark &&
                            val.back() == '}')
                        {
                            val = val.substr(mark.size(), val.size() - mark.size() - 1);
                        }
                        if (a.key == "Command")
                        {
                            commandName = std::move(val);
                        }
                        else
                        {
                            param = std::move(val);
                        }
                    }
                }
                if (commandName.empty())
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, "Command",
                        "an <InvokeCommandAction> must name a 'Command'");
                }
                auto action = std::make_unique<InvokeCommandAction>();
                // Resolve the command by name against the S253 command registry.
                ICommand* cmd = commandName.empty() ? nullptr : ResolveCommand(commandName);
                if (cmd == nullptr)
                {
                    throw VamlReaderException(
                        VamlReaderError::MalformedBindingMarkup, commandName,
                        "no registered command '" + commandName +
                            "' for an <InvokeCommandAction> (register via register_command)");
                }
                action->set_command(cmd);
                if (!param.empty())
                {
                    // The CommandParameter is authored as a String literal here (the
                    // generic attr literal; a typed parameter is a later refinement).
                    action->set_command_parameter(Value::String(param));
                }
                (void)trigger->add_action(std::move(action));
            }
            (void)col->add(std::move(trigger));
            continue;
        }

        throw VamlReaderException(
            VamlReaderError::UnknownProperty, std::string(bl),
            "unknown i:Interaction.Behaviors behavior child '" + std::string(bl) +
                "' (expected an <EventTrigger>)");
    }
}

VAML_CORE_EXPORT
void VamlReader::build_style(Style& style, const ParsedElement& element)
{
    // S454 — STYLE AUTHORING. Consumes ONLY the authored `<Style>` content into
    // the live S362 data model (TargetType, BasedOn, Setters, Triggers); a
    // Style has NO visual children (it is a resource), so this replaces the
    // generic build() attr/child handling for Style.
    std::string targetType; // S803: the Style's TargetType — the owner-chain
                            // root for every Setter/Trigger Property resolution
    for (const ParsedAttribute& attr : element.attributes)
    {
        if (attr.directive != XmlDirectiveType::None)
        {
            continue; // x:Key is read by the dictionary capture, not here
        }
        if (attr.key == "TargetType")
        {
            targetType = std::string(attr.value);
            style.set_target_type(targetType);
        }
        else if (attr.key == "BasedOn")
        {
            // `BasedOn="{StaticResource base}"` — record the WIRE for the end-of-
            // Load based_on resolution (the base Style is a dict resource).
            const ResourceMarkup rm = parse_resource_markup(attr.value);
            if (rm.recognized && rm.kind == ResourceReferenceKind::Static)
            {
                deferred_based_on_.emplace_back(&style, std::string(rm.key));
            }
            else
            {
                throw VamlReaderException(
                    VamlReaderError::UnknownProperty, "BasedOn",
                    "Style BasedOn must be a {StaticResource <key>}");
            }
        }
        // Any other Style attribute (e.g. a future one) is ignored reservedly.
    }

    for (const ParsedElement& child : element.children)
    {
        const std::string_view childLocal = child.local_name.empty() ? child.tagName
                                                                     : child.local_name;
        if (childLocal == "Setter")
        {
            Setter s;
            parse_setter(child, targetType, s);
            style.add_setter(std::move(s));
            continue;
        }
        if (childLocal == "Style.Triggers" || childLocal == "Triggers")
        {
            // Each trigger child: <PropertyTrigger Property Value> or
            // <DataTrigger Binding Value>, optionally with child <Setter>s.
            for (const ParsedElement& trig : child.children)
            {
                const std::string_view tl = trig.local_name.empty() ? trig.tagName
                                                                    : trig.local_name;
                if (tl == "PropertyTrigger")
                {
                    std::string prop;
                    std::string value;
                    for (const ParsedAttribute& a : trig.attributes)
                    {
                        if (a.directive == XmlDirectiveType::None && a.key == "Property")
                        {
                            prop = a.value;
                        }
                        else if (a.directive == XmlDirectiveType::None && a.key == "Value")
                        {
                            value = a.value;
                        }
                    }
                    const DependencyProperty* dp = lookup_dp_for_attr(prop, targetType);
                    if (dp == nullptr)
                    {
                        throw VamlReaderException(
                            VamlReaderError::UnknownProperty, prop,
                            "unknown PropertyTrigger target property '" + prop + "'");
                    }
                    PropertyTrigger pt;
                    pt.property = dp->property_id();
                    pt.value = convertLiteral(*dp, value);
                    // child <Setter>s (triggering setters).
                    for (const ParsedElement& ts : trig.children)
                    {
                        if ((ts.local_name.empty() ? ts.tagName : ts.local_name) == "Setter")
                        {
                            Setter s;
                            parse_setter(ts, targetType, s);
                            pt.setters.push_back(std::move(s));
                        }
                    }
                    style.add_trigger(Trigger::MakeProperty(std::move(pt)));
                }
                else if (tl == "DataTrigger")
                {
                    std::string binding;
                    std::string value;
                    for (const ParsedAttribute& a : trig.attributes)
                    {
                        if (a.directive == XmlDirectiveType::None && a.key == "Binding")
                        {
                            binding = a.value;
                        }
                        else if (a.directive == XmlDirectiveType::None && a.key == "Value")
                        {
                            value = a.value;
                        }
                    }
                    if (binding.empty())
                    {
                        throw VamlReaderException(
                            VamlReaderError::UnknownProperty, "Binding",
                            "a <DataTrigger> must name a 'Binding' path");
                    }
                    DataTrigger dt;
                    dt.path = PropertyPath::parse(binding);
                    // The DataTrigger's authored match Value: a plain literal
                    // String compared (by the S363 applier, S240 data-read
                    // equality) against the bound path's resolved value. A
                    // resource-REFERENCE DataTrigger match value is recorded
                    // forward (NO-GAP — the S363 engine evaluates literal-match
                    // data triggers today; reference-valued trigger values are
                    // a later resource/trigger refinement, not silent).
                    dt.value = Value::String(value);
                    for (const ParsedElement& ts : trig.children)
                    {
                        if ((ts.local_name.empty() ? ts.tagName : ts.local_name) == "Setter")
                        {
                            Setter s;
                            parse_setter(ts, targetType, s);
                            dt.setters.push_back(std::move(s));
                        }
                    }
                    style.add_trigger(Trigger::MakeData(std::move(dt)));
                }
                // 11k-5 — `<Style.Triggers><EventTrigger>` element-level-style authoring.
                // WPF-FAITHFUL: Actions-based container, NOT Setter-based. Only the
                // container (RoutedEvent required + optional SourceName) is parsed into
                // the S362 model at 11k-5; the Actions payload (BeginStoryboard →
                // Storyboard/DoubleAnimation) + TriggerAction::Invoke evaluation are the
                // recorded NO-GAP continuations owned by the 11f/11g tokens (roadmap),
                // resolved at S510. Fails loudly if RoutedEvent is missing.
                else if (tl == "EventTrigger")
                {
                    std::string routedEvent;
                    std::string sourceName;
                    for (const ParsedAttribute& a : trig.attributes)
                    {
                        if (a.directive == XmlDirectiveType::None && a.key == "RoutedEvent")
                        {
                            routedEvent = a.value;
                        }
                        else if (a.directive == XmlDirectiveType::None && a.key == "SourceName")
                        {
                            sourceName = a.value;
                        }
                    }
                    if (routedEvent.empty())
                    {
                        throw VamlReaderException(
                            VamlReaderError::UnknownProperty, "RoutedEvent",
                            "an <EventTrigger> must name a 'RoutedEvent'");
                    }
                    EventTrigger et;
                    et.eventName = vaml::intern(routedEvent);
                    et.sourceName = sourceName.empty() ? std::string_view{}
                                                       : vaml::intern(sourceName);
                    style.add_trigger(Trigger::MakeEvent(et));
                }
                // Unknown trigger child -> structured authoring error.
                else
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(tl),
                        "unknown Style trigger child '" + std::string(tl) + "'");
                }
            }
            continue;
        }
        // A non-trigger/non-setter child of a Style is an authoring error.
        throw VamlReaderException(
            VamlReaderError::UnknownProperty, std::string(childLocal),
            "a <Style> may only contain <Setter> and <Style.Triggers> (got '" +
                std::string(childLocal) + "')");
    }
}

namespace {
// S454 — finds a Style* by key across a set of dictionaries (self + merged),
// used by resolve_deferred_based_on to wire a derived Style's base.
vaml::Style* find_style_by_key(const std::vector<vaml::ResourceDictionary*>& dicts,
                               const std::string& key) noexcept
{
    for (vaml::ResourceDictionary* d : dicts)
    {
        if (d == nullptr)
        {
            continue;
        }
        const vaml::ResourceValue* v = d->try_get(key);
        if (v == nullptr)
        {
            continue;
        }
        if (v->kind() != vaml::ResourceValue::Kind::Object)
        {
            continue;
        }
        // The authored Style is owned by the dictionary (per-Load); we wire a
        // NON-OWNING based_on pointer to it. The reader controls both lifetimes
        // (the dict lives in the S360 side-table / owned_merged_ for the Load),
        // so the const_cast is safe + documented: we are granting Style* access
        // to the SAME object the dict owns, for base-wiring within one Load.
        vaml::Style* s = const_cast<vaml::Style*>(
            dynamic_cast<const vaml::Style*>(v->object()));
        if (s != nullptr)
        {
            return s;
        }
    }
    return nullptr;
}
} // namespace

VAML_CORE_EXPORT
void VamlReader::resolve_deferred_based_on()
{
    for (auto& [derived, key] : deferred_based_on_)
    {
        vaml::Style* base = find_style_by_key(built_dicts_, key);
        if (base == nullptr)
        {
            throw VamlReaderException(
                VamlReaderError::UnknownProperty, key,
                "Style BasedOn '{StaticResource " + key +
                    "}' did not resolve to an authored Style");
        }
        derived->set_based_on(base);
    }
}

VAML_CORE_EXPORT
VAML_CORE_EXPORT
void VamlReader::report_unknown_property(std::string key, std::string what)
{
    // 11d-DEBUG — strict default throws (unchanged, fail-loud); collect mode
    // records + returns so the build continues scanning the whole document.
    if (!collectIssues_)
    {
        throw VamlReaderException(VamlReaderError::UnknownProperty,
                                  std::move(key), std::move(what));
    }
    issues_.push_back(ScanIssue{VamlReaderError::UnknownProperty, std::move(what)});
}

VAML_CORE_EXPORT
std::unique_ptr<DependencyObject> VamlReader::Load(const ParsedElement& root)
{
    ensure_startup_registrations();

    // Fresh read: each Load call must not leak children / S092 records from a
    // prior call (each object owned exactly once, per D1; every S092 registry
    // is per-Load and cleared here).
    retained_.clear();
    visual_finalized_ = false; // S440: a fresh Load re-arms the finalize hand-off
    names_.clear();
    root_class_.clear();
    deferred_extensions_.clear();
    deferred_event_handlers_.clear();
    live_bindings_.clear();          // S252: per-Load live binding scope (RAII detach)
    dynamicResourceLinks_.clear();   // S361: per-Load dynamic-resource scope
    owned_merged_.clear();           // S453: per-Load merged-resource scope
    owned_templates_.clear();        // S503: per-Load authored DataTemplate scope
    pending_brushes_.clear();        // S643a: per-Load literal-brush pending scope
    // S643b-2: the auto-id counter is the PROCESS-LIFETIME allocator
    // (next_auto_brush_id) — NOT reset per Load (ids never reused across trees).
    built_dicts_.clear();            // S454: per-Load authored-dict index
    deferred_based_on_.clear();      // S454: per-Load Style BasedOn wires
    issues_.clear();                 // 11d-DEBUG: per-Load scan-issue scope

    // S144: reserve the per-Load vectors from the parsed tree's known size
    // (no reallocation churn while building).
    retained_.reserve(count_non_root_descendants(root));
    deferred_extensions_.reserve(root.attributes.size() + count_non_root_descendants(root));
    deferred_event_handlers_.reserve(root.attributes.size() + count_non_root_descendants(root));

    std::unique_ptr<DependencyObject> built = build(root, 0);

    // S454 — resolve every deferred Style BasedOn ({StaticResource base}) now
    // that all authored Style resources exist (across built_dicts_).
    resolve_deferred_based_on();

    return built;
}

// ------------------------------------------------------------------ S092 Strand A
VAML_CORE_EXPORT
DependencyObject* VamlReader::named(std::string_view name) const noexcept
{
    const auto it = std::find_if(
        names_.begin(), names_.end(),
        [&](const std::pair<std::string_view, DependencyObject*>& entry) {
            return entry.first == name;
        });
    return it == names_.end() ? nullptr : it->second;
}

VAML_CORE_EXPORT
std::size_t VamlReader::name_count() const noexcept
{
    return names_.size();
}

VAML_CORE_EXPORT
const std::vector<std::pair<std::string_view, DependencyObject*>>&
VamlReader::names() const noexcept
{
    return names_;
}

VAML_CORE_EXPORT
const std::string& VamlReader::root_class() const noexcept
{
    return root_class_;
}

// ------------------------------------------------------------------ S440 Hand-off
// The S120/S121 visual-tree hand-off (closes the roadmap-recorded NO-GAP:
// "children transfer into the UIElement visual tree at S120/S121"). See header.
VAML_CORE_EXPORT
std::size_t VamlReader::finalize_visual_tree()
{
    if (visual_finalized_)
    {
        return 0; // idempotent
    }

    std::size_t transferred = 0;

    // We need the built ROOT to walk parents: finalize must be invoked on the
    // reader AFTER Load (which owns the root). The reader does not retain the
    // root pointer, so REBUILD the parent->children adjacency from the parent
    // links: every retained child's parent() is its container. We transfer by
    // matching retained children to their parent (the parent link already
    // decoded by the S039/S041 seed during build), then append them to the
    // parent's S121 list in DOCUMENT order.
    //
    // Ownership: the child is owned by `retained_`; add_child takes ownership,
    // so we RELEASE from retained_ into the parent (no double own). Because we
    // iterate retained_ and erase while transferring, group children by parent
    // first (stable document order per parent), then transfer each. A child
    // whose parent is NOT a UIElement (or a non-UIElement child, or a
    // UIElement child under a non-UIElement parent) cannot enter an S121 list:
    // it STAYS owned here and is reported via the diagnostics channel.
    //
    // (Parent links were set during build via set_parent — S039/S041; every
    // retained child has a parent. The owner of the tree is the caller's root.)

    // Group index: parent raw repeat visited count is not reliable (a parent
    // may be a retained child too). Instead we process in two sub-steps:
    //   1) Nested parents first (children before their own parents) so when we
    //      attach a child to a parent that is ALSO a retained child+container,
    //      that parent is already attached to ITS parent (still owned here).
    //   2) Within finalize we only ATTACH a child to the parent; we do NOT
    //      detach the parent link (attach_child re-links), and we erase each
    //      transferred child from retained_ as we go.
    //
    // To satisfy document order + nested-parent-first correctly, we process the
    // retained list in REVERSE-by-construction is wrong; instead: repeatedly
    // walk retained_ transferring any child whose parent slot is not itself in
    // retained_ (i.e., a LEAF-most container is attached after its own subtree
    // is done). Simpler + correct: do up to N passes (N = retained size); on
    // each pass, for every child still in retained_, if the child's parent is
    // NOT still in retained_ (the parent is the caller's root, or was already
    // transferred), then finalize this child (set its parent = its target).
    //
    // Because add_child checks child->parent() == nullptr and throws, we must
    // CLEAR the S039 parent seed before attach, then let attach_child set the
    // correct parent. (The seed parent is the same object anyway.)

    // pass loop
    for (;;)
    {
        bool progress = false;
        for (std::size_t i = 0; i < retained_.size(); )
        {
            DependencyObject* child = retained_[i].get();
            UIElement* childUI = dynamic_cast<UIElement*>(child);
            DependencyObject* parent = child->parent();
            UIElement* parentUI = dynamic_cast<UIElement*>(parent);

            // Determine if the parent is still owned by retained_ (not yet
            // transferred): scan for an entry whose raw == parent.
            bool parentStillOwned = false;
            for (std::size_t j = 0; j < retained_.size(); ++j)
            {
                if (retained_[j].get() == parent)
                {
                    parentStillOwned = true;
                    break;
                }
            }

            if (childUI != nullptr && parentUI != nullptr && !parentStillOwned)
            {
                // Parent is the caller's root or already transferred: finalize.
                // add_child requires parent()==nullptr: detach the seed parent
                // (S039) first, then attach (which re-links to parentUI).
                childUI->set_parent(nullptr);
                std::unique_ptr<UIElement> adopt(
                    static_cast<UIElement*>(retained_[i].release()));
                // 11j-1 (GAP CLOSE) + 11k-11 (S649 RE-BIND GENERALIZED): a
                // CONTENTCONTROL-FAMILY single-content CONTAINER's direct child
                // is its single CONTENT — route it through set_content (the real
                // content slot, which ALSO add_childs it into the S121 list so it
                // renders via the generic classifier). 11k-1 scoped this to
                // UserControl; 11k-11 GENERALIZES it (the S649 control-material
                // RE-BIND) to EVERY single-content container: Window (S440),
                // UserControl (11j-1), Border (S481), Viewbox (11k-2), TabItem
                // (S490), GroupBox/Expander (S485), ToolTip/Popup (S492).
                if (UserControl* uc = dynamic_cast<UserControl*>(parentUI))
                {
                    uc->set_content(std::move(adopt));
                }
                else if (Window* w = dynamic_cast<Window*>(parentUI))
                {
                    w->set_content(std::move(adopt));
                }
                else if (Border* bo = dynamic_cast<Border*>(parentUI))
                {
                    bo->set_content(std::move(adopt));
                }
                else if (Viewbox* vb = dynamic_cast<Viewbox*>(parentUI))
                {
                    vb->set_content(std::move(adopt));
                }
                else if (TabItem* ti = dynamic_cast<TabItem*>(parentUI))
                {
                    ti->set_content(std::move(adopt));
                }
                else if (GroupBox* gb = dynamic_cast<GroupBox*>(parentUI))
                {
                    gb->set_content(std::move(adopt));
                }
                else if (Expander* ex = dynamic_cast<Expander*>(parentUI))
                {
                    ex->set_content(std::move(adopt));
                }
                else if (ToolTip* tt = dynamic_cast<ToolTip*>(parentUI))
                {
                    tt->set_content(std::move(adopt));
                }
                else if (Popup* pp = dynamic_cast<Popup*>(parentUI))
                {
                    pp->set_content(std::move(adopt));
                }
                else
                {
                    parentUI->add_child(std::move(adopt));
                }
                retained_.erase(retained_.begin() + static_cast<std::ptrdiff_t>(i));
                ++transferred;
                progress = true;
                // do not advance i (element removed)
                continue;
            }

            // Non-transferable now: either child isn't a UIElement, parent not a
            // UIElement, or the parent still needs its own attach first.
            ++i;
        }

        if (!progress)
        {
            break;
        }
    }

    // Any child STILL in retained_ is NOT transferable into an S121 list (a
    // non-UIElement child, or a UIElement under a non-UIElement parent). These
    // stay owned here. This is never silent: the method returns the transfer
    // count so the caller can assert every child reached the visual tree, and
    // a dedicated S440 test asserts the untransferable set is exactly reported
    // by the remaining retained_ size. (No non-UIElement built-ins exist today,
    // so in practice transferred == the child count whenever the root is a
    // UIElement; the count is the contract the app-shell relies on.)

    visual_finalized_ = true;
    return transferred;
}

// ------------------------------------------------------------------ S092 Strand B
VAML_CORE_EXPORT
const std::vector<DeferredExtension>&
VamlReader::deferred_extensions() const noexcept
{
    return deferred_extensions_;
}

// ------------------------------------------------------------------ S252 — markup {Binding}
VAML_CORE_EXPORT
std::size_t VamlReader::BindExtensions()
{
    std::size_t bound = 0;

    for (const DeferredExtension& ext : deferred_extensions_)
    {
        // Parse the S2-tag source ("{Binding Title}" / "{Binding Title, Mode=TwoWay}"
        // / "{Command DoIt}" / "{StaticResource X}").
        const BindingMarkup markup = parse_markup_binding(ext.source);

        // kind None (StaticResource / x:Null / a bare-naming extension) -> NOT this
        // layer's extension; left deferred (S361). Not an error, not counted.
        if (markup.kind == MarkupExtensionKind::None)
        {
            continue;
        }

        // kind Command -> S253 resolves it (a command registry). Left deferred,
        // not an error, not counted (recorded NO-GAP at S252 -> S253).
        if (markup.kind == MarkupExtensionKind::Command)
        {
            continue;
        }

        // kind Static / Type -> S461 resolves them (the static/type registries).
        // Left deferred, not an error, not counted (the S461 extension surface).
        if (markup.kind == MarkupExtensionKind::Static || markup.kind == MarkupExtensionKind::Type)
        {
            continue;
        }

        // kind Binding. A malformed {Binding ...} source is a Class A AUTHORING
        // error — reported loudly, never silently left deferred. NOTE: an EMPTY
        // path is NOT malformed — Sprint 11af re-baselined `{Binding}` (no path)
        // as a VALID Direct SELF-BINDING to the whole data context (WPF
        // PathParser.cs:83-89); `BindingExpression::create` parses the empty
        // path into a Direct path, and its first transfer is a non-throwing
        // Class B outcome (a wrong-typed target maps to TargetRejected). Only
        // `malformed` (a real inner-syntax error) throws here.
        if (markup.malformed)
        {
            throw VamlReaderException(
                VamlReaderError::MalformedBindingMarkup, std::string(ext.key),
                "malformed {Binding} markup on property '" + std::string(ext.key) +
                    "': source '" + std::string(ext.source) + "'");
        }

        // Build the binding spec against the data context (the app-constructed
        // VM). The target is the object the extension was authored on
        // (ext.target); an unregistered target property is a Class B runtime
        // outcome (SetTargetFailed on the push), not a reader error here.
        BindingExpressionSpec spec;
        spec.source     = dataContext_;
        spec.sourcePath = std::string(markup.path); // Binding path
        spec.target     = const_cast<DependencyObject*>(ext.target);
        // S803: the binding target resolves on the composite (name, owner) pair
        // (WPF has no name-only DP lookup). Resolve the attribute key against the
        // authored element's OWNER-CHAIN (ResolveForElement) and carry the DP's
        // CANONICAL name + declaring owner. When the key is authored DOTTED
        // (`TextBox.Text="{Binding Text, Mode=TwoWay}"`), the raw ext.key
        // ("TextBox.Text") is NOT the DP's name ("Text") — using it would key the
        // S244 write-back subscription on the impossible composite
        // ("TextBox.Text", "TextBox"), which never fires and drops the two-way
        // write-back. Resolving the DP normalizes targetProp to the canonical
        // registered name so the forward push AND the S244 write-back subscribe
        // on the real composite (name, owner). When unresolvable the transfer
        // maps to TargetRejected defensively (never a reader throw); targetProp
        // keeps the raw key so any write-back arm is inert (no real DP fires it).
        if (const vaml::DependencyProperty* targetDp =
                lookup_dp_for_attr(ext.key, ext.elementTypeName))
        {
            spec.targetProp  = vaml::codec::diagnostic_name(targetDp->property_id());
            spec.targetOwner = std::string(vaml::codec::owner_name(targetDp->owner_type_id()));
        }
        spec.policy     = vaml::view_binding_policy_default();   // Fallback (S250_1)
        // WPF-faithful: {Binding} without Mode= is OneWay (the S819(b) engine
        // default); Mode= overrides. When there is NO `Mode=` clause we leave
        // modeExplicit=FALSE so the ENGINE resolves the final mode from the
        // target DP's metadata — a target whose metadata sets
        // `PropertyFlags::BindsTwoWayByDefault` DEFAULTS to TwoWay (the S045
        // "carried-through, no runtime behavior" NO-GAP resolved), everything
        // else to OneWay. An explicit `Mode=` always wins (modeExplicit=true).
        spec.modeExplicit = markup.hasMode;
        spec.mode = markup.hasMode
                        ? (markup.mode == "TwoWay"   ? BindingMode::TwoWay
                           : markup.mode == "OneTime" ? BindingMode::OneTime
                                                       : BindingMode::OneWay)
                        : BindingMode::OneWay;
        spec.sourceType = "ObservableObject"; // the VM data context type (diagnostic metadata)

        // S501 — the {Converter=} clause. When authored, resolve the converter
        // key through the reader-owned converter REGISTRY and wire it into the
        // S242 converter seam. An UNRESOLVED key is a Class A AUTHORING error
        // (never silent) — the converter must be registered before bind time.
        if (markup.hasConverter)
        {
            const std::shared_ptr<const IValueConverter> conv = ResolveConverter(markup.converter);
            if (!conv)
            {
                throw VamlReaderException(
                    VamlReaderError::MalformedBindingMarkup, std::string(ext.key),
                    "{Binding ...} Converter= to UNRESOLVED converter '" +
                        std::string(markup.converter) + "' on property '" +
                        std::string(ext.key) + "'");
            }
            spec.converter     = vaml::ToBindingConverter(conv); // IValueConverter -> BindingConverter
            spec.converterName = std::string(markup.converter);  // diagnostic metadata (S242)
        }

        auto expr = BindingExpression::create(spec);
        if (expr)
        {
            // Apply the FIRST transfer so the bound value lands on the target now
            // (the S242 first-push — the S2 tag resolved).
            (void)expr->TransferSourceToTarget();
            live_bindings_.push_back(std::move(expr));
            ++bound;
        }
    }

    return bound;
}

// ------------------------------------------------------------------ S361 — markup {StaticResource}/{DynamicResource}
VAML_CORE_EXPORT
std::size_t VamlReader::BindResources()
{
    ResourceResolver resolver;
    std::size_t applied = 0;
    for (const DeferredExtension& ext : deferred_extensions_)
    {
        // Parse the S2-tag source ("{StaticResource X}" / "{DynamicResource X}").
        const ResourceMarkup m = parse_resource_markup(ext.source);
        if (!m.recognized || m.malformed)
        {
            // Not a resource reference (a {Binding} / {Command} / x:Null / bare
            // extension) — NOT this layer's row. Left deferred to its own layer.
            continue;
        }
        // The resource markup is authored on a UIElement target (only a
        // UIElement has the tree-scope Resources walk + a DP to set). A non-UI
        // target is a no-op (recorded NO-GAP — resources resolve on UI elements).
        auto* ui = dynamic_cast<UIElement*>(const_cast<DependencyObject*>(ext.target));
        if (ui == nullptr)
        {
            continue;
        }
        // The resolver applies a Static (once, missing -> the SHARED decision-3
        // ResourceLookupException(MissingKey) — fail loud) or records + applies
        // a Dynamic link (applies now + records into dynamicResourceLinks_;
        // transiently-missing HOLDS, never throws).
        applied += resolver.apply_markup(*ui, ext.key, ext.source, dynamicResourceLinks_);
    }
    return applied;
}

VAML_CORE_EXPORT
std::size_t VamlReader::ReapplyDynamicResources()
{
    ResourceResolver resolver;
    return resolver.reapply_dynamic_resources(dynamicResourceLinks_);
}

// ------------------------------------------------------------------ S253 — {Command}
VAML_CORE_EXPORT
void VamlReader::register_command(std::string_view name, ICommand* command) noexcept
{
    // Idempotent: a repeated name keeps the FIRST registration (the app owns
    // the command; the reader stores a non-owning pointer). No throw.
    if (command == nullptr || name.empty())
        return;
    const auto it = std::find_if(commands_.begin(), commands_.end(),
                                 [&](const std::pair<std::string, ICommand*>& c) {
                                     return c.first == name;
                                 });
    if (it == commands_.end())
    {
        commands_.emplace_back(std::string(name), command);
    }
}

VAML_CORE_EXPORT
ICommand* VamlReader::ResolveCommand(std::string_view name)
{
    const auto it = std::find_if(commands_.begin(), commands_.end(),
                                 [&](const std::pair<std::string, ICommand*>& c) {
                                     return c.first == name;
                                 });
    return it == commands_.end() ? nullptr : it->second;
}

VAML_CORE_EXPORT
bool VamlReader::ExecuteCommand(std::string_view name, const Value& parameter)
{
    // S464 — resolve the app-registered command by name and EXECUTE it with the
    // parameter. When the parameter is Null, pass a Null parameter (the command
    // treats it as its default — S246). A CanExecute()==false command resolves
    // but does not execute (WPF-faithful, never a silent no-op: the caller can
    // query CanExecute separately / via a bound IsEnabled). An unregistered
    // name returns false (never throws).
    ICommand* cmd = ResolveCommand(name);
    if (cmd == nullptr)
    {
        return false;
    }
    if (!cmd->CanExecute(parameter))
    {
        return false; // resolve ok but cannot execute with this parameter
    }
    cmd->Execute(parameter);
    return true;
}

// ------------------------------------------------------------------ S461 — {x:Static}/{x:Type}
VAML_CORE_EXPORT
void VamlReader::register_static_value(std::string token, Value value)
{
    if (token.empty())
    {
        return;
    }
    // Idempotent: a repeated token keeps the FIRST registration (the app owns
    // the static value; the reader stores a copy). No throw.
    const auto it = std::find_if(static_values_.begin(), static_values_.end(),
                                 [&](const std::pair<std::string, Value>& s) {
                                     return s.first == token;
                                 });
    if (it == static_values_.end())
    {
        static_values_.emplace_back(std::move(token), std::move(value));
    }
}

VAML_CORE_EXPORT
Value VamlReader::ResolveStatic(std::string_view token) const noexcept
{
    // WPF-faithful token resolution: `{x:Static local:Constants.AppName}` names
    // the LAST `:`-split segment ("Constants.AppName"). The reader resolves by
    // that tail token (the app registered it without the namespace prefix).
    std::string_view t = token;
    const std::size_t colon = token.rfind(':');
    if (colon != std::string_view::npos)
    {
        t = token.substr(colon + 1);
    }
    const auto it = std::find_if(static_values_.begin(), static_values_.end(),
                                 [&](const std::pair<std::string, Value>& s) {
                                     return s.first == t;
                                 });
    return it == static_values_.end() ? Value::Null() : it->second;
}

VAML_CORE_EXPORT
void VamlReader::register_converter(std::string key,
                                    std::shared_ptr<const IValueConverter> converter)
{
    // S501 — app-owned converter registry (first-wins, like register_static_value).
    // NULL/empty ignored; a repeated key keeps the first registration.
    if (key.empty() || !converter)
    {
        return;
    }
    const auto it = std::find_if(converters_.begin(), converters_.end(),
                                 [&](const std::pair<std::string,
                                                     std::shared_ptr<const IValueConverter>>& c) {
                                     return c.first == key;
                                 });
    if (it == converters_.end())
    {
        converters_.emplace_back(std::move(key), std::move(converter));
    }
}

VAML_CORE_EXPORT
std::shared_ptr<const IValueConverter>
VamlReader::ResolveConverter(std::string_view key) const noexcept
{
    const auto it = std::find_if(converters_.begin(), converters_.end(),
                                 [&](const std::pair<std::string,
                                                     std::shared_ptr<const IValueConverter>>& c) {
                                     return c.first == key;
                                 });
    return it == converters_.end() ? nullptr : it->second;
}

VAML_CORE_EXPORT
void VamlReader::register_type_value(std::string name, std::string typeName)
{
    if (name.empty())
    {
        return;
    }
    const auto it = std::find_if(type_values_.begin(), type_values_.end(),
                                 [&](const std::pair<std::string, std::string>& t) {
                                     return t.first == name;
                                 });
    if (it == type_values_.end())
    {
        type_values_.emplace_back(std::move(name), std::move(typeName));
    }
}

VAML_CORE_EXPORT
Value VamlReader::ResolveType(std::string_view name) const noexcept
{
    const auto it = std::find_if(type_values_.begin(), type_values_.end(),
                                 [&](const std::pair<std::string, std::string>& t) {
                                     return t.first == name;
                                 });
    return it == type_values_.end() ? Value::Null() : Value::String(it->second);
}

VAML_CORE_EXPORT
std::size_t VamlReader::ResolveStaticTypeExtensions()
{
    std::size_t resolved = 0;
    for (const DeferredExtension& ext : deferred_extensions_)
    {
        const BindingMarkup markup = parse_markup_binding(ext.source);
        if (markup.kind != MarkupExtensionKind::Static && markup.kind != MarkupExtensionKind::Type)
        {
            continue; // not this layer's row
        }
        if (markup.malformed || markup.path.empty())
        {
            throw VamlReaderException(
                VamlReaderError::MalformedBindingMarkup, std::string(ext.key),
                "malformed {x:Static}/{x:Type} markup on property '" +
                    std::string(ext.key) + "': source '" + std::string(ext.source) + "'");
        }

        // Resolve the value (a static value / a type object) from the registries.
        const Value value = (markup.kind == MarkupExtensionKind::Static)
                                ? ResolveStatic(markup.path)
                                : ResolveType(markup.path);
        if (value.isNull())
        {
            throw VamlReaderException(
                VamlReaderError::MalformedBindingMarkup, std::string(ext.key),
                std::string(markup.kind == MarkupExtensionKind::Static ? "{x:Static }" : "{x:Type }") +
                    " to unresolved " +
                    std::string(markup.kind == MarkupExtensionKind::Static ? "static" : "type") +
                    " '" + std::string(markup.path) + "' on property '" +
                    std::string(ext.key) + "'");
        }

        // Push the resolved value onto the authored target's DP (the extension key).
        auto* target = const_cast<DependencyObject*>(ext.target);
        if (target != nullptr)
        {
            try
            {
                // S803 composite: resolve the target DP on the authored element's
                // owner-chain, then Set the canonical (name, owner) id.
                const DependencyProperty* dp =
                    lookup_dp_for_attr(ext.key, ext.elementTypeName);
                if (dp == nullptr)
                {
                    throw VamlReaderException(
                        VamlReaderError::UnknownProperty, std::string(ext.key),
                        "unknown property '" + std::string(ext.key) + "' (x:Static/x:Type target)");
                }
                (void)target->Set(dp->property_id(), value);
            }
            catch (...)
            {
                // Wrong-tag target DP — report via the binding-diagnostics channel
                // (never silent), skip.
                BindingDiagnostic diag;
                diag.targetProp = std::string(ext.key);
                diag.reasonCode = BindingReasonCode::SetTargetFailed;
                diag.sourcePath = std::string(markup.path);
                diag.direction  = BindingDirection::OneWay;
                diag.detail     = "resolve_static_type: target property '" +
                                  std::string(ext.key) + "' rejected the resolved value";
                vaml::binding_diagnostics().emit(diag);
                continue;
            }
        }
        ++resolved;
    }
    return resolved;
}

// ------------------------------------------------------------------ S092 Strand C
VAML_CORE_EXPORT
void VamlReader::register_event(std::string_view eventName)
{
    if (std::find(event_names_.begin(), event_names_.end(), eventName) ==
        event_names_.end())
    {
        event_names_.emplace_back(eventName);
    }
}

VAML_CORE_EXPORT
const std::vector<DeferredEventHandler>&
VamlReader::deferred_event_handlers() const noexcept
{
    return deferred_event_handlers_;
}

// ------------------------------------------------------------------ S322 — markup event wiring
VAML_CORE_EXPORT
void VamlReader::bind_class_handler(std::string_view handlerName,
                                    RoutedEventHandler handler)
{
    if (handlerName.empty() || !handler)
    {
        return;
    }
    // Idempotent: first registration wins (app-owned config, like register_command).
    const auto it = std::find_if(class_handlers_.begin(), class_handlers_.end(),
                                 [&](const std::pair<std::string, RoutedEventHandler>& h) {
                                     return h.first == handlerName;
                                 });
    if (it == class_handlers_.end())
    {
        class_handlers_.emplace_back(std::string(handlerName), std::move(handler));
    }
}

VAML_CORE_EXPORT
std::size_t VamlReader::BindEvents()
{
    std::size_t wired = 0;

    for (const DeferredEventHandler& rec : deferred_event_handlers_)
    {
        // 1) Map the authored event name -> a registered RoutedEvent. An
        //    UNREGISTERED event name is NOT wired and is reported through the
        //    S250_1 binding-diagnostics channel (one channel, two consumers) —
        //    never silent. The event must be registered (register_event plus a
        //    matching RoutedEvent static). S463 (dep:S462): resolves by the
        //    EVENT TAIL (so the raised-attached `Owner.Event` form
        //    `StackPanel.Button.Click` maps "Click") against the known bubbling
        //    set — the authored-set events Loaded/Closing/TextChanged are added
        //    to the Click/KeyDown/KeyUp table.
        const std::string_view tail = event_tail(rec.eventName);

        // S1583 (dep:S1578_7) — resolve against the REAL routed-event registry
        // via the PURE, non-minting `find` (NEVER `registered`, which mints on
        // a miss). Ensure the fixed built-in catalog exists first so a
        // Loaded/Click/TextChanged authored key resolves without the resolver
        // itself minting. `find` recognizes EVERY registered event (not just the
        // old six-name hardcode), so a registered control event (SelectionChanged,
        // Checked, Opened, ...) now attaches instead of being skipped.
        vaml::ensure_known_routed_events();
        const RoutedEvent* event = vaml::RoutedEvent::find(tail);
        if (event == nullptr)
        {
            // S1583 — a DECLARED event key (build() routed it here because it was
            // declared via register_event) that is NOT a registered RoutedEvent
            // now FAILS CLOSED (UnknownEvent), replacing the old silent skip +
            // diagnostic. The registry is the single authority for event identity;
            // an authored event absent from it is a real authoring error.
            throw VamlReaderException(
                VamlReaderError::UnknownEvent, std::string(rec.eventName),
                "unknown routed event '" + std::string(rec.eventName) +
                    "' (declared but no RoutedEvent is registered under that name)");
        }

        // 2) Resolve the handler by (class, handlerName) from the S322 class
        //    owner registry. A handlerName with NO registered handler is a
        //    Class A authoring error — fail LOUD (structured VamlReaderException
        //    naming the class + handler), never silent.
        const auto hit = std::find_if(class_handlers_.begin(), class_handlers_.end(),
                                      [&](const std::pair<std::string, RoutedEventHandler>& h) {
                                          return h.first == rec.handlerName;
                                      });
        if (hit == class_handlers_.end())
        {
            throw VamlReaderException(
                VamlReaderError::NoEventHandler, std::string(rec.handlerName),
                "no registered handler '" + std::string(rec.handlerName) +
                    "' for '" + (root_class_.empty() ? std::string("<root>") : root_class_) +
                    "' on event '" + std::string(rec.eventName) + "'");
        }

        // 3) Attach the live routed handler on the element the markup was
        //    authored on (the S092 record's target) — the S321 surface. The
        //    handler stays live for this Load (per-Load scope); the class-owner
        //    registration persists.
        auto* element = dynamic_cast<UIElement*>(const_cast<DependencyObject*>(rec.target));
        if (element == nullptr)
        {
            // The event was authored on a non-UIElement object — cannot hold a
            // routed handler. Report via the diagnostics channel (never silent).
            BindingDiagnostic diag;
            diag.targetProp = std::string(rec.eventName);
            diag.reasonCode = BindingReasonCode::SetTargetFailed;
            diag.sourcePath = std::string(rec.handlerName);
            diag.direction  = BindingDirection::OneWay;
            diag.detail     = "bind_event: target is not a UIElement; cannot wire event '" +
                              std::string(rec.eventName) + "'";
            vaml::binding_diagnostics().emit(diag);
            continue;
        }

        (void)element->add_routed_handler(*event, hit->second);
        ++wired;
    }

    return wired;
}

VAML_CORE_EXPORT
std::unique_ptr<DependencyObject> VamlReader::Load(std::string_view text)
{
    return Load(parse_vaml(text));
}

} // namespace vaml
