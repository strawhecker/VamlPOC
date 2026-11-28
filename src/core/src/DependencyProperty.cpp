// S039 — DependencyProperty out-of-line definitions: the Register landing
// site + global companion table + the read path. This is the authored,
// resolved S036-re-scope global static registry surface (recorded NOT silent).
// S801 re-keys the companion GlobalTable + read path onto the COMPOSITE
// (name, owner) pair (WPF `FromNameKey(name, ownerType)` ground truth; S033/S039
// name-only drift resolved at its source).
//
// S146 (refactor gate): the pimpl (class Impl) is COLLAPSED — DependencyProperty
// holds its definitional data as plain by-value members. S1578_6 (D1b-6) reduced
// those members to NUMBERS ONLY (`PropertyMetadata metadata_` + `PropertyId id_`):
// the name string and the separate numeric owner member are DELETED (they are
// projections of `id_`; text exists only at the cold `describe()` edge). The
// companion GlobalTable below keeps the S143 content-keyed store, re-keyed onto
// the numeric id (S1574).

#include "vaml/core/DependencyProperty.h"

#include "vaml/core/DependencyObject.h"  // S810_2: InvalidPropertyValueException (DefaultValueInvalid)
#include "vaml/core/PropertyRegistry.h"
#include "vaml/core/detail/IdTable.h"   // S1574: the NUMERIC-id GlobalTable
#include "vaml/core/detail/NameTable.h" // S143 (B4): retained for the S801 unique-name bridge

#include <sstream>
#include <optional>
#include <string>
#include <utility>
#include <vector> // S803: owner-chain resolution (std::vector<owner> chain)

namespace vaml {

// S810_2 helper: render the offending default Value to a readable one-line
// diagnostic for InvalidPropertyValueException::value(). Mirrors the primitive
// rendering in DependencyObject.cpp (registration-time defaults are primitives
// in practice); anything else falls back to the tag name.
namespace {
std::string render_default_for_diagnostic(const Value& v)
{
    switch (v.type())
    {
        case ValueType::Bool:    return v.get<bool>() ? "true" : "false";
        case ValueType::Int32:   return std::to_string(v.get<std::int32_t>());
        case ValueType::Int64:   return std::to_string(v.get<std::int64_t>());
        case ValueType::Float:   { std::ostringstream os; os << v.get<float>(); return os.str(); }
        case ValueType::Double:  { std::ostringstream os; os << v.get<double>(); return os.str(); }
        case ValueType::String:  return "\"" + v.get<std::string>() + "\"";
        default:                 return "<" + std::to_string(static_cast<int>(v.type())) + ">";
    }
}
} // namespace

VAML_CORE_EXPORT
DependencyProperty::DependencyProperty(PropertyMetadata metadata, PropertyId id)
    : metadata_(std::move(metadata))
    , id_(id)
{
    // S1578_6 (D1b-6) — NUMBERS ONLY. The node stores the numeric identity and
    // nothing else: no name string, no separate owner member. `owner_type_id()`
    // is `id_.owner()` and the name axis is `id_.obj()`, so the one stored field
    // is the sole identity authority (no duplicate to drift). The caller
    // (Register) resolved `id_` from the PropertyKey — the single cold
    // `cold_of(name, owner)` step in the whole registration path.
}

VAML_CORE_EXPORT
DependencyProperty::DependencyProperty(DependencyProperty&&) noexcept = default;

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::operator=(DependencyProperty&&) noexcept = default;

VAML_CORE_EXPORT
DependencyProperty::~DependencyProperty() = default;

// The companion static table: PropertyId -> the full DependencyProperty
// definition. Lives for the process lifetime alongside PropertyRegistry::global().
// Function-local static => no static-init-order fiasco.
//
// S143 (B4) re-keyed this table off std::unordered_map onto the S141-pattern
// content-keyed probe store; S801 re-keyed that store onto the (name, owner)
// composite; **S1574 re-keys it onto the NUMERIC `PropertyId`** (detail::IdTable:
// a sorted-u32 binary search). The hot read path
// (`DependencyObject::resolve_global` -> effective-value resolution) therefore
// touches no string and materializes no key. The COLD string pair survives only
// in TryGet(name, owner), which routes through PropertyRegistry::global()'s
// content-keyed index to obtain the id — never a mint, never a scan here.
namespace {

struct GlobalTable
{
    vaml::detail::IdTable<std::unique_ptr<DependencyProperty>> byId;

    static GlobalTable& instance()
    {
        static GlobalTable table;
        return table;
    }

    // S801 GUARDED UNIQUE-NAME BRIDGE (MINIMAL REAL, retired by S803 — NOT
    // touched by S1574; only the store BENEATH it is re-keyed). Returns the DP
    // whose name == `name` when EXACTLY ONE id in the table carries that name;
    // sets *matches to the count of matches. Nullptr on zero OR ambiguous
    // (more than one) — never a silent pick. The name is recovered through the
    // COLD diagnostic seam (this is a cold reader/parse fallback, never the hot
    // store path).
    DependencyProperty* find_unique_name(std::string_view name, std::size_t* matches)
    {
        DependencyProperty*              found = nullptr;
        std::size_t                      count = 0;
        const std::vector<std::uint32_t> ids = byId.ids();
        for (const std::uint32_t raw : ids)
        {
            const PropertyId id = raw_as_id(raw);
            if (PropertyId::diagnostic_name(id) == name)
            {
                ++count;
                std::unique_ptr<DependencyProperty>* node = byId.find(id);
                found = (node != nullptr) ? node->get() : nullptr;
            }
        }
        *matches = count;
        return (count == 1) ? found : nullptr;
    }

    static PropertyId raw_as_id(std::uint32_t raw)
    {
        return PropertyId::make(
            ObjectID{static_cast<std::uint16_t>(raw & 0xFFFFu)},
            OwnerID{static_cast<std::uint16_t>(raw >> 16)});
    }
};

} // namespace

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::Register(
    std::string_view name, ValueType type, std::string_view ownerTypeId, PropertyMetadata metadata)
{
    // Type coherence: never register a key/metadata pair that disagree on the
    // bound value type (NO-LAZY guard). This is the WPF
    // `DefaultValuePropertyTypeMismatch` analogue (ValidateDefaultValueCommon,
    // DependencyProperty.cs:376-434 throws ArgumentException on a wrong-typed
    // default) — a key type != metadata bound type (== defaultValue().type())
    // refuses the registration.
    if (type != metadata.boundType())
    {
        throw ValueTypeMismatch("DependencyProperty::Register: key type does not match metadata's bound value type");
    }

    // S810_2 — REGISTRATION-TIME DEFAULT VALIDATION (the WPF
    // `ValidateDefaultValueCommon` / `DefaultValueInvalid` analogue). WPF
    // validates the DEFAULT against the `ValidateValueCallback` at registration:
    // `DependencyProperty.cs:376-434` throws ArgumentException(DefaultValueInvalid)
    // when `validateValueCallback(defaultValue)` returns false. VAML's metadata
    // `ValidateFunc` (PropertyMetadata.h) is the same callback, so Register runs
    // it against the default HERE — BEFORE any registry / companion-table
    // side-effect — and a false result throws atomically (no entry installed, no
    // partial state), exactly as the existing type-coherence check above.
    //
    // The thrown `InvalidPropertyValueException` (S810_1, std::invalid_argument
    // -> WPF ArgumentException lineage) names the property in canonical
    // `owner.name` form + the offending default, mirroring the WPF disposition.
    if (!metadata.validate(metadata.defaultValue()))
    {
        throw InvalidPropertyValueException(
            "DependencyProperty::Register: default value for property " +
                std::string(ownerTypeId) + "." + std::string(name) +
                " failed its ValidateFunc at registration (DefaultValueInvalid)",
            std::string(ownerTypeId) + "." + std::string(name),
            render_default_for_diagnostic(metadata.defaultValue()));
    }

    const std::string ownedName(name);
    const std::string ownedOwner(ownerTypeId);

    // Dedupe on the (name, ownerTypeId) PAIR globally (WPF-style). register_key
    // throws PropertyAlreadyRegistered only on a SAME-PAIR collision and leaves
    // the registry (and thus our companion table) unchanged. A same-name/
    // different-owner pair is DISTINCT.
    PropertyRegistry& registry = PropertyRegistry::global();
    PropertyKey key(ownedName, type, ownedOwner, metadata.flags());
    const PropertyId id = key.id();
    const OwnerID ownerId = key.owner_type_id();
    (void)registry.register_key(std::move(key));

    // S1578_6 (D1b-6) — THE DECLARER INVARIANT (a hard error, never silent).
    // The object model stores NO separate owner member: `owner_type_id()` IS
    // `id_.owner()`. That is only correct for a DECLARER registration — the pair
    // whose `cold_of` minted/assigned the id. An ALIAS pair resolves to its
    // declarer's id (owner != this pair's owner), so it can never become a
    // DependencyProperty node. `register_key` above already throws
    // PropertyAlreadyRegistered for such a (name, owner) pair; this guard makes
    // the invariant explicit and fails LOUD rather than mis-reporting an owner.
    if (id.owner() != ownerId)
    {
        throw PropertyAlreadyRegistered(
            "DependencyProperty::Register: the (name, owner) pair resolves to another "
            "declarer's id (an alias pair is not a declarer)");
    }

    // Insert the full (metadata) definition into the companion table under the
    // NUMERIC id (S1574). If the id is somehow already present here (cannot
    // happen given registry dedupe above), keep the EXISTING registration
    // (store unchanged).
    GlobalTable& table = GlobalTable::instance();
    auto node = std::unique_ptr<DependencyProperty>(
        new DependencyProperty(std::move(metadata), id));
    std::unique_ptr<DependencyProperty>* stored = table.byId.insert(id, std::move(node));
    if (stored == nullptr)
    {
        // S1577 (delta C2/D2) — HARD ERROR, not silent keep-existing: an id
        // already present in the companion table means two (name, owner) pairs
        // resolved to one id (an assignment defect the S1573 injectivity proof
        // makes impossible) OR the pair is already registered. Surfacing it beats
        // silently returning a foreign registration.
        throw PropertyAlreadyRegistered(
            "DependencyProperty::Register: id collision on the companion table "
            "(duplicate (name, owner) pair or assigned-id defect)");
    }
    return **stored;
}

VAML_CORE_EXPORT
OwnerID DependencyProperty::owner_type_id() const noexcept
{
    // S1578_6: the OWNER axis IS the numeric identity — `id_.owner()`. No
    // separate stored member survives (single authority; nothing to drift).
    return id_.owner();
}

VAML_CORE_EXPORT
std::string DependencyProperty::owner_type_name() const
{
    // S1578_6: a COLD projection of the numeric owner (diagnostics only).
    return std::string(owner_name_of(id_.owner()));
}

VAML_CORE_EXPORT
std::string DependencyProperty::cold_name() const
{
    // S1578_6 (D1b-6) — the private cold `id -> name` recovery. The
    // registration/alias seams need the pair's NAME to build a PropertyKey, and
    // they ask this seam instead of the object storing it. Manifest ids resolve
    // their assigned name; a minted (dynamic) id resolves its minted name.
    return PropertyId::diagnostic_name(id_);
}

VAML_CORE_EXPORT
std::string DependencyProperty::describe() const
{
    // S1578_6 — THE EXPLICIT EDGE (the only text-emitting path on the object
    // model): the canonical dotted `Owner.Name` form, produced cold from the
    // numeric id. Serializer / golden / error / introspection only — never
    // stored, never on a hot path.
    return PropertyId::diagnostic_owner(id_) + "." + PropertyId::diagnostic_name(id_);
}

VAML_CORE_EXPORT
const DependencyProperty* DependencyProperty::TryGet(std::string_view name,
                                                     std::string_view owner) noexcept
{
    // S1574 COLD string path: the pair's id comes from the registry's
    // content-keyed index (which owns the canonical keys) — a LOOKUP, never a
    // mint, never a scan of this table. The numeric table then answers.
    // S1578_1: the owner is resolved string->OwnerID via the NON-throwing
    // find_owner_id so an unknown owner reads as "no such DP" (nullptr), keeping
    // TryGet's nullptr-not-throw contract.
    const std::optional<OwnerID> ownerId = find_owner_id(owner);
    if (!ownerId)
    {
        return nullptr;
    }
    const PropertyKey* key = PropertyRegistry::global().try_find(name, *ownerId);
    if (key == nullptr)
    {
        return nullptr;
    }
    return TryGet(key->id());
}

VAML_CORE_EXPORT
const DependencyProperty* DependencyProperty::FromId(PropertyId id) noexcept
{
    // S1578_5 (D1b-5) — THE object-model resolution entry: one binary search over
    // the id-sorted table. Numeric ids are the identity (S1574); a name never
    // reaches this path, so `FromId` is the whole of the object model's lookup
    // surface (there is no `FromName` — see the header's SCOPE PIN).
    std::unique_ptr<DependencyProperty>* found = GlobalTable::instance().byId.find(id);
    if (found == nullptr || *found == nullptr)
    {
        return nullptr;
    }
    return found->get();
}

VAML_CORE_EXPORT
const DependencyProperty* DependencyProperty::TryGet(PropertyId id) noexcept
{
    // S1574 HOT path (S1578_5: forwarding alias of FromId — one implementation).
    return DependencyProperty::FromId(id);
}


// ---- S803 OWNER-CHAIN table (single authority; shared by the S2 reader, the
// ---- S7 compiler/validators, and the release VBamlReader). --------------
// The DECLARED OWNER-CHAIN for an ELEMENT TYPE-NAME: the ordered declaring-
// owner-name list (most-derived first) a BARE property name on that element is
// resolved against. Mirrors WPF's XAML type-inheritance DP resolution (a DP's
// owner is its declaring type, so `Padding=5` on a Button hits owner "Control",
// `Text=...` on a TextBlock hits owner "TextBlock"). The CONCRETE owner (the
// S803 re-keyed control-specific DPs under, WPF-faithful — e.g. ("Value","Slider"),
// ("Row","Grid"), ("FillRule","PathGeometry")) is FIRST; then the DECLARED
// base-owner labels the shared DPs are REGISTERED under ("Control"/
// "FrameworkElement"/"UIElement"/"Selector"/...). Unknown/missing types still
// resolve the universal base owners, so a test-authored or base-typed owner
// label keeps working.
namespace {

void push_concrete_owner(std::string_view typeName, std::vector<std::string_view>& out)
{
    if (typeName == "TextBlock")            { out.push_back("TextBlock"); return; }
    if (typeName == "Button")               { out.push_back("Button"); return; }
    if (typeName == "RepeatButton")         { out.push_back("RepeatButton"); return; }
    if (typeName == "Grid")                 { out.push_back("Grid"); return; }
    // S1501 — the panel family's concrete owners (one WPF *.cs file each).
    // `Panel` is abstract and owns Background/IsItemsHost/ZIndex (Panel.cs:132,
    // :206, :900); UniformGrid owns FirstColumn/Columns/Rows (UniformGrid.cs:63,
    // :93, :123); VirtualizingStackPanel owns its own Orientation
    // (VirtualizingStackPanel.cs:1789-1796); SelectiveScrollingGrid owns
    // SelectiveScrollingOrientation.
    if (typeName == "Panel")                { out.push_back("Panel"); return; }
    if (typeName == "UniformGrid")          { out.push_back("UniformGrid"); return; }
    if (typeName == "VirtualizingPanel")    { out.push_back("VirtualizingPanel"); return; }
    if (typeName == "VirtualizingStackPanel") { out.push_back("VirtualizingStackPanel"); return; }
    if (typeName == "SelectiveScrollingGrid") { out.push_back("SelectiveScrollingGrid"); return; }
    if (typeName == "Canvas")               { out.push_back("Canvas"); return; }
    if (typeName == "StackPanel")           { out.push_back("StackPanel"); return; }
    if (typeName == "WrapPanel")            { out.push_back("WrapPanel"); return; }
    if (typeName == "DockPanel")            { out.push_back("DockPanel"); return; }
    if (typeName == "RadioButton")          { out.push_back("RadioButton"); return; }
    if (typeName == "ComboBox")             { out.push_back("ComboBox"); return; }
    if (typeName == "ListBox" ||
        typeName == "ListView")             { out.push_back("ListBox"); return; }
    if (typeName == "TextBox")              { out.push_back("TextBox"); return; }
    if (typeName == "Icon")                 { out.push_back("Icon"); return; }
    if (typeName == "Slider")               { out.push_back("Slider"); return; }
    if (typeName == "CheckBox")             { out.push_back("CheckBox"); return; }
    if (typeName == "TreeView")             { out.push_back("TreeView"); return; }
    if (typeName == "TreeViewItem")         { out.push_back("TreeViewItem"); return; }
    if (typeName == "CalendarDayButton")    { out.push_back("CalendarDayButton"); return; }
    if (typeName == "CalendarButton")       { out.push_back("CalendarButton"); return; }
    if (typeName == "CalendarItem")         { out.push_back("CalendarItem"); return; }
    if (typeName == "Calendar")             { out.push_back("Calendar"); return; }
    if (typeName == "DatePickerTextBox")    { out.push_back("DatePickerTextBox"); return; }
    if (typeName == "DatePicker")           { out.push_back("DatePicker"); return; }
    if (typeName == "InkCanvas")            { out.push_back("InkCanvas"); return; }
    if (typeName == "InkPresenter")         { out.push_back("InkPresenter"); return; }
    if (typeName == "MediaElement")         { out.push_back("MediaElement"); return; }
    if (typeName == "Page")                 { out.push_back("Page"); return; }
    if (typeName == "Frame")                { out.push_back("Frame"); return; }
    if (typeName == "DocumentViewerBase")   { out.push_back("DocumentViewerBase"); return; }
    if (typeName == "SinglePageViewer")     { out.push_back("SinglePageViewer"); return; }
    if (typeName == "Label")                { out.push_back("Label"); return; }
    if (typeName == "Border")               { out.push_back("Border"); return; }
    if (typeName == "Rectangle")            { out.push_back("Rectangle"); return; }
    if (typeName == "Ellipse")              { out.push_back("Ellipse"); return; }
    if (typeName == "Line")                 { out.push_back("Line"); return; }
    if (typeName == "Shape")                { out.push_back("Shape"); return; }
    if (typeName == "Path")                 { out.push_back("Path"); return; }
    if (typeName == "Polygon")              { out.push_back("Polygon"); return; }
    if (typeName == "Polyline")             { out.push_back("Polyline"); return; }
    if (typeName == "Track")                { out.push_back("Track"); return; }
    if (typeName == "TickBar")              { out.push_back("TickBar"); return; }
    if (typeName == "Image")                { out.push_back("Image"); return; }
    if (typeName == "ProgressBar")          { out.push_back("ProgressBar"); return; }
    if (typeName == "PasswordBox")          { out.push_back("PasswordBox"); return; }
    if (typeName == "GroupBox")             { out.push_back("GroupBox"); return; }
    if (typeName == "Expander")             { out.push_back("Expander"); return; }
    if (typeName == "Separator")            { out.push_back("Separator"); return; }
    if (typeName == "StatusBar")            { out.push_back("StatusBar"); return; }
    if (typeName == "ScrollBar")            { out.push_back("ScrollBar"); return; }
    if (typeName == "Viewbox")              { out.push_back("Viewbox"); return; }
    if (typeName == "ToolBar")              { out.push_back("ToolBar"); return; }
    if (typeName == "ToolBarTray")          { out.push_back("ToolBarTray"); return; }
    if (typeName == "TabItem")              { out.push_back("TabItem"); return; }
    if (typeName == "TabControl")           { out.push_back("TabControl"); return; }
    if (typeName == "MenuItem")             { out.push_back("MenuItem"); return; }
    if (typeName == "Menu")                 { out.push_back("Menu"); return; }
    if (typeName == "ContextMenu")          { out.push_back("ContextMenu"); return; }
    if (typeName == "ToolTip")              { out.push_back("ToolTip"); return; }
    if (typeName == "Popup")                { out.push_back("Popup"); return; }
    if (typeName == "GridSplitter")         { out.push_back("GridSplitter"); return; }
    if (typeName == "DataGrid")             { out.push_back("DataGrid"); return; }
    if (typeName == "RichTextBox")          { out.push_back("RichTextBox"); return; }
    if (typeName == "Window")               { out.push_back("Window"); return; }
    if (typeName == "UserControl")          { out.push_back("UserControl"); return; }
    if (typeName == "Application")          { out.push_back("Application"); return; }
    // Geometry/drawing/brush/vendor resource owners (authored element-type
    // names) so bare keys on these (FillRule, PenThickness, Offset, Points...)
    // resolve through the standard owner-chain lookup.
    if (typeName == "PathGeometry")         { out.push_back("PathGeometry"); return; }
    if (typeName == "GeometryGroup")        { out.push_back("GeometryGroup"); return; }
    if (typeName == "RectangleGeometry")    { out.push_back("RectangleGeometry"); return; }
    if (typeName == "EllipseGeometry")      { out.push_back("EllipseGeometry"); return; }
    if (typeName == "LineGeometry")         { out.push_back("LineGeometry"); return; }
    if (typeName == "GeometryDrawing")      { out.push_back("GeometryDrawing"); return; }
    if (typeName == "DrawingGroup")         { out.push_back("DrawingGroup"); return; }
    if (typeName == "DrawingBrush")         { out.push_back("DrawingBrush"); return; }
    if (typeName == "DrawingImage")         { out.push_back("DrawingImage"); return; }
    if (typeName == "ImageBrush")           { out.push_back("ImageBrush"); return; }
    if (typeName == "LinearGradientBrush")  { out.push_back("LinearGradientBrush"); return; }
    if (typeName == "GradientStop")         { out.push_back("GradientStop"); return; }
    // SolidColorBrush owns the Color DP (Brush.cpp:24) — bare `Color=` on an
    // authored <SolidColorBrush> (or <LinearGradientBrush.GradientStops> child
    // contexts) must resolve through this owner (the S803 composite re-key).
    if (typeName == "SolidColorBrush")      { out.push_back("SolidColorBrush"); return; }
    if (typeName == "Viewport3D")           { out.push_back("Viewport3D"); return; }
    if (typeName == "ModelVisual3D")        { out.push_back("ModelVisual3D"); return; }
    if (typeName == "MeshGeometry3D")       { out.push_back("MeshGeometry3D"); return; }
    if (typeName == "GeometryModel3D")      { out.push_back("GeometryModel3D"); return; }
    if (typeName == "Model3DGroup")         { out.push_back("Model3DGroup"); return; }
    if (typeName == "DiffuseMaterial")      { out.push_back("DiffuseMaterial"); return; }
    if (typeName == "PerspectiveCamera")    { out.push_back("PerspectiveCamera"); return; }
    if (typeName == "OrthographicCamera")   { out.push_back("OrthographicCamera"); return; }
}

void collect_owner_chain(std::string_view typeName, std::vector<std::string_view>& out)
{
    out.reserve(12);
    push_concrete_owner(typeName, out);
    // S1502 — the REAL type-inheritance (honor-system owner-string) step for the
    // Button family, source-exact to WPF. The chain MUST list the most-derived
    // base first so a bare `Name=` resolves to the true WPF base owner, never a
    // lazy concrete-owner duplicate:
    //   Button     : Button.cs:17        -> ButtonBase -> ContentControl -> Control
    //   RepeatButton: RepeatButton.cs:17 -> ButtonBase -> ContentControl -> Control
    //   ToggleButton: ToggleButton.cs:18 -> ButtonBase -> ContentControl -> Control
    //   CheckBox   : CheckBox.cs:24      -> ToggleButton -> ButtonBase -> ContentControl -> Control
    //   RadioButton: RadioButton.cs:20   -> ToggleButton -> ButtonBase -> ContentControl -> Control
    //   MenuItem   : MenuItem.cs         -> ButtonBase (HeaderedItemsControl, NOT ContentControl)
    // (WPF source: ButtonBase : ContentControl : Control : FrameworkElement;
    //  ToggleButton : ButtonBase; CheckBox/RadioButton : ToggleButton.)
    if (typeName == "CheckBox" || typeName == "RadioButton" || typeName == "ToggleButton")
    {
        out.push_back("ToggleButton"); // IsChecked / IsThreeState / Checked / Unchecked / Indeterminate
    }
    if (typeName == "Button" || typeName == "RepeatButton" ||
        typeName == "CheckBox" || typeName == "RadioButton" ||
        typeName == "ToggleButton" || typeName == "MenuItem")
    {
        out.push_back("ButtonBase"); // Command / CommandParameter / CommandTarget / IsPressed / ClickMode / Click
    }
    if (typeName == "Button" || typeName == "RepeatButton" ||
        typeName == "CheckBox" || typeName == "RadioButton" || typeName == "ToggleButton")
    {
        out.push_back("ContentControl"); // Content / HasContent / ContentTemplate / ContentStringFormat
    }
    if (typeName == "ListBox" || typeName == "ListView" || typeName == "ComboBox" ||
        typeName == "TabControl" || typeName == "DataGrid")
    {
        out.push_back("Selector"); // Selector-declared SelectedIndex / SelectedItem / SelectedValue / SelectedValuePath
        out.push_back("ItemsControl"); // ItemsControl-declared Items / ItemsSource / ItemTemplate / HasItems / ItemsPanel ...
    }
    // S803 (verified shared-owner reuse): ScrollBar / ToolBar / ToolBarTray
    // REUSE the single StackPanel-owned "Orientation" DP (their accessors Set/
    // Get the emitted ::vaml::ids::StackPanel::Orientation — no per-type registration).
    // A bare `Orientation=` authored on any of these must resolve through the
    // shared owner "StackPanel" in the chain-walk (mirrors the ButtonBase/
    // Selector shared-surface pattern above).
    if (typeName == "ScrollBar" || typeName == "ToolBar" || typeName == "ToolBarTray")
    {
        out.push_back("StackPanel"); // shared re-pointed Orientation owner
    }
    // S1501 — the REAL type-inheritance step for the panel family. WPF's chain is
    // StackPanel -> Panel -> FrameworkElement -> UIElement -> DependencyObject
    // (Stack.cs:49, Panel.cs:22); a panel therefore resolves
    // ("Background","Panel") — a DP owned by BOTH Panel (Panel.cs:132) and
    // Control — at the PANEL level, never the Control level. The composite
    // (name, owner) identity keeps both properties distinct; the chain is what
    // makes a bare `Background=` on a StackPanel hit the Panel-owned pair.
    if (typeName == "SelectiveScrollingGrid")
    {
        out.push_back("Grid"); // SelectiveScrollingGrid : Grid (SelectiveScrollingGrid.cs:14)
    }
    if (typeName == "StackPanel" || typeName == "Grid" || typeName == "Canvas" ||
        typeName == "DockPanel" || typeName == "WrapPanel" ||
        typeName == "UniformGrid" || typeName == "VirtualizingPanel" ||
        typeName == "VirtualizingStackPanel" || typeName == "SelectiveScrollingGrid")
    {
        out.push_back("Panel");
    }
    // S1504-C — Range family RE-BASE (Slider.cs:31 `Slider : RangeBase`,
    // ProgressBar.cs:29 `ProgressBar : RangeBase`, ScrollBar.cs:95
    // `ScrollBar : RangeBase`). A bare `Value=`/`Minimum=`/`Maximum=` authored
    // on any of them resolves through the shared RangeBase owner (the WPF
    // `Slider : RangeBase` chain) — never a per-control duplicate.
    if (typeName == "Slider" || typeName == "ProgressBar" || typeName == "ScrollBar")
    {
        out.push_back("RangeBase");
    }
    // Universal base-owner labels last (shared Control/FrameworkElement/
    // UIElement DPs resolve on every UI element regardless of the authored
    // type-owner label).
    out.push_back("Control");
    out.push_back("FrameworkElement");
    out.push_back("UIElement");
    out.push_back("DependencyObject");
}

} // namespace

VAML_CORE_EXPORT
const DependencyProperty* DependencyProperty::ResolveForElement(
    std::string_view name, std::string_view elementTypeName) noexcept
{
    // S803 — dotted keys carry their OWN owner explicitly (the `Owner.Property`
    // authored form): split the last dot and TryGet(tail, owner) directly — NO
    // chain walk (the element type is irrelevant; the owner is stated). This
    // makes the single authority resolve BOTH forms exactly as WPF's XAML
    // object/attached-property resolution does, so reader + tool callers (which
    // hand in either a bare attribute key or a dotted one) share one resolver.
    const std::size_t dot = name.rfind('.');
    if (dot != std::string_view::npos)
    {
        const std::string_view owner = name.substr(0, dot);
        const std::string_view tail  = name.substr(dot + 1);
        // Exact (name, owner) pair FIRST — a DP registered under exactly this
        // owner (an attached property, or a fixture owner like `S095_Owner`)
        // resolves here with NO chain walk.
        if (const DependencyProperty* dp = TryGet(tail, owner))
        {
            return dp;
        }
        // WPF `DependencyProperty.FromName(name, ownerType)` searches the NAMED
        // owner type THEN its base types. A dotted authored key
        // `RadioButton.IsChecked` therefore resolves the ToggleButton-declared
        // IsChecked (the true base owner) via the owner type's inheritance chain
        // — the honest single-authority base-owner registration, never a lazy
        // concrete-owner duplicate. The chain lists owner-derived first.
        std::vector<std::string_view> ownerChain;
        collect_owner_chain(owner, ownerChain);
        for (const std::string_view chainOwner : ownerChain)
        {
            if (chainOwner == owner)
            {
                continue; // exact pair already tried above
            }
            if (const DependencyProperty* dp = TryGet(tail, chainOwner))
            {
                return dp;
            }
        }
        return nullptr;
    }
    // Bare key: walk the element type's DECLARED OWNER-CHAIN (most-derived
    // first) calling TryGet(name, owner) at each level.
    std::vector<std::string_view> chain;
    collect_owner_chain(elementTypeName, chain);
    for (const std::string_view owner : chain)
    {
        if (const DependencyProperty* dp = TryGet(name, owner))
        {
            return dp;
        }
    }
    // S803 GUARDED UNIQUE-NAME BRIDGE (the documented, S803-resolved fallback;
    // see NameTable::find_unique_name). When the chain-walk finds no owner, a
    // synthetic DP authored BARE (e.g. `S361Tint` on a plain UIElement) still
    // resolves IF the name is owned by EXACTLY ONE (name, owner) pair — never a
    // silent pick among ambiguous names. This is what makes the reader's bare
    // non-dotted attribute form resolve test-fixture global DPs and any real
    // single-owner DP without an explicit owner, while keeping composite
    // identity strict (a same-name/different-owner pair stays ambiguous here).
    std::size_t bridgeMatches = 0;
    if (auto* unique =
            GlobalTable::instance().find_unique_name(name, &bridgeMatches))
    {
        return unique;
    }
    return nullptr;
}VAML_CORE_EXPORT
const DependencyProperty& DependencyProperty::Get(std::string_view name,
                                                  std::string_view owner)
{
    const DependencyProperty* dp = TryGet(name, owner);
    if (dp == nullptr)
    {
        throw PropertyNotFound("DependencyProperty::Get: no property registered for this (name, owner) pair");
    }
    return *dp;
}

VAML_CORE_EXPORT
PropertyId DependencyProperty::property_id() const noexcept
{
    // S1574: the numeric identity, resolved ONCE at construction through the
    // cold seam (assigned by the manifest, or minted for an unregistered pair).
    return id_;
}

VAML_CORE_EXPORT
ObjectID DependencyProperty::name_id() const noexcept
{
    // S1578_6 (D1b-6): the NAME axis, numerically — the per-owner slot id
    // (`_name`'s replacement). The pre-S1578_6 `std::string name_` is GONE; a
    // name is recoverable only at the cold seam (`cold_name()` / `describe()`).
    return id_.obj();
}

VAML_CORE_EXPORT
const PropertyMetadata& DependencyProperty::metadata() const noexcept
{
    return metadata_;
}

VAML_CORE_EXPORT
PropertyFlags DependencyProperty::flags() const noexcept
{
    return metadata_.flags();
}

// ===========================================================================
// S1578_2 (D1b-2) — the WPF object model over NUMERIC owners.
// ===========================================================================

VAML_CORE_EXPORT
const PropertyMetadata& DependencyProperty::GetMetadata(OwnerID forType) const
{
    // (1) exact per-owner override; (2) numeric `parent_of` BaseType walk
    // (most-derived first); (3) this declarer's metadata_ (merge base / default).
    auto it = metadataMap_.find(forType);
    if (it != metadataMap_.end())
    {
        return it->second;
    }
    const std::uint16_t parent = parent_of(forType.value());
    if (parent != PARENT_OF_ROOT)
    {
        return GetMetadata(OwnerID{parent});
    }
    return metadata_;
}

VAML_CORE_EXPORT
void DependencyProperty::OverrideMetadata(OwnerID forType, PropertyMetadata metadata)
{
    // (1) TypeMetadataAlreadyInUse — the INCOMING metadata is already sealed
    //     (WPF SetupOverrideMetadata :453-456).
    if (metadata.is_sealed())
    {
        throw TypeMetadataAlreadyInUse(
            "DependencyProperty::OverrideMetadata: the supplied metadata is already sealed "
            "(TypeMetadataAlreadyInUse)");
    }
    // (2) TypeMustBeDependencyObjectDerived — `forType` must be a known numeric
    //     owner (never the sentinel / an unknown id). Every real owner derives
    //     from DependencyObject; the sentinel + unknown ids are the sole
    //     non-DO values (WPF :458-461).
    if (forType.value() == PARENT_OF_ROOT ||
        owner_name_of(forType) == std::string_view("<unknown-owner>"))
    {
        throw TypeMustBeDependencyObjectDerived(
            "DependencyProperty::OverrideMetadata: forType is not a DependencyObject-derived owner "
            "(TypeMustBeDependencyObjectDerived)");
    }
    // (3) DefaultValueInvalid — validate the default ONLY when the override
    //     actually supplies one (WPF runs ValidateMetadataDefaultValue only when
    //     IsDefaultValueModified; :466-471). A callback-only override inherits
    //     the base default and is not re-validated here.
    if (metadata.is_default_modified() && !metadata.validate(metadata.defaultValue()))
    {
        throw InvalidPropertyValueException(
            "DependencyProperty::OverrideMetadata: override default failed its ValidateFunc "
            "(DefaultValueInvalid)",
            describe(),
            render_default_for_diagnostic(metadata.defaultValue()));
    }
    // (4) baseMetadata = GetMetadata(parent_of(forType)) — the numeric
    //     `dType.BaseType` lookup (WPF :476).
    const PropertyMetadata& baseMetadata = GetMetadata(OwnerID{parent_of(forType.value())});
    // (5) OverridingMetadataDoesNotMatchBaseMetadataType — bound value-type
    //     coherence (WPF metadata-class assignability :479-483; VAML has one
    //     metadata class, so the analogue is the bound ValueType).
    if (baseMetadata.boundType() != metadata.boundType())
    {
        throw OverridingMetadataDoesNotMatchBaseMetadataType(
            "DependencyProperty::OverrideMetadata: override metadata value type does not match the base "
            "metadata's (OverridingMetadataDoesNotMatchBaseMetadataType)");
    }
    // (6) ReadOnlyOverrideNotAllowed — a read-only property cannot be overridden
    //     through the keyless path (WPF ReadOnlyOverrideNotAllowed).
    if (has_flag(metadata_.flags(), PropertyFlags::ReadOnly))
    {
        throw ReadOnlyOverrideNotAllowed(
            "DependencyProperty::OverrideMetadata: read-only property cannot be overridden without a key "
            "(ReadOnlyOverrideNotAllowed)");
    }
    // (7) ProcessOverrideMetadata — store throw-if-present, then Merge + Seal
    //     (WPF :550). Merge/Seal mutate only the LOCAL metadata, so a throw
    //     leaves metadataMap_ UNCHANGED (atomic).
    if (metadataMap_.find(forType) != metadataMap_.end())
    {
        throw TypeMetadataAlreadyRegistered(
            "DependencyProperty::OverrideMetadata: metadata already registered for this owner "
            "(TypeMetadataAlreadyRegistered)");
    }
    metadata.Merge(baseMetadata);
    metadata.Seal();
    metadataMap_.try_emplace(forType, std::move(metadata));
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::AddOwner(OwnerID ownerType, PropertyMetadata metadata)
{
    // WPF order (DependencyProperty.cs:745-770): pair-precheck -> OverrideMetadata
    // -> register pair -> return *this. A rejected override leaves NO pair.
    //
    // S1578_6: the pair's NAME is recovered from the COLD seam (`cold_name()`)
    // because the object model no longer stores it — the alias key needs the
    // name, and registration is a cold path.
    const std::string name = cold_name();
    if (PropertyRegistry::global().try_find(name, ownerType) != nullptr)
    {
        throw PropertyAlreadyRegistered(
            "DependencyProperty::AddOwner: (name, owner) pair already registered");
    }
    OverrideMetadata(ownerType, std::move(metadata));
    const PropertyMetadata& merged = GetMetadata(ownerType);
    PropertyKey aliasKey(name, merged.boundType(), ownerType, merged.flags(), id_);
    (void)PropertyRegistry::global().register_alias(std::move(aliasKey));
    return *this;
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::AddOwner(OwnerID ownerType)
{
    // WPF AddOwner(ownerType) forwards a null metadata (:730): register the pair
    // WITHOUT an override (GetMetadata(secondary) walks up to the declarer).
    // S1578_6: name via the cold seam (never stored).
    const std::string name = cold_name();
    if (PropertyRegistry::global().try_find(name, ownerType) != nullptr)
    {
        throw PropertyAlreadyRegistered(
            "DependencyProperty::AddOwner: (name, owner) pair already registered");
    }
    PropertyKey aliasKey(name, metadata_.boundType(), ownerType, metadata_.flags(), id_);
    (void)PropertyRegistry::global().register_alias(std::move(aliasKey));
    return *this;
}

} // namespace vaml
