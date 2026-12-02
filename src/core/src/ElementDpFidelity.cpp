// 11k-9 (dep:11k-8) — DP-FIDELITY CLOSURE IMPLEMENTATION (FULL closure).
//
// The 11k-8 audit RECORDED + VERIFIED the FULL WPF DP/property/EVENT surface
// (base-class surfaces + per-control own surfaces + Window/Border/DockPanel/
// Image/TextBlock + the 11k-4 brush surfaces) against the real WPF source
// (E:\GitRepos\wpf). THIS step MAKES the audit CODE: registers every audited
// DP/property/event that a corpus document could author, so authoring ANY
// WPF-valid property on a supported control RESOLVES (never UnknownProperty).
//
// Registry reality (the C++-ism, declared + pinned by conformance): the VAML
// property registry is NAME-UNIQUE globally (DependencyProperty::Register
// throws PropertyAlreadyRegistered on a duplicate; DependencyProperty::TryGet
// never throws). WPF resolves a DP by type-inheritance (the same DP name on a
// base/derived class is ONE property); the faithful VAML mapping is ONE
// canonical bare registration per property name + the 11j-5 Control-base
// bundle owning the shared display names once. Therefore this closure:
//   * registers the audited DPs that are NOT already in the global table
//     (guarded by TryGet — idempotent, never throws, safe to call at any
//     startup order), and
//   * SKIPS (never re-registers) the ~151 names already owned by a control or
//     the shared base bundle (Value/Text/FontSize/Padding/Orientation/...).
//   This is the WPF-FAITHFUL read of "full closure": every WPF-valid property
//   a corpus doc authors now RESOLVES, either to its existing shared
//   registration or to its newly-registered own-surface DP.
//
// Routed events: registered via RoutedEvent::registered(name, direction)
// (idempotent per the S320 registry convention). Each carries the WPF-faithful
// routing (bubbling unless the WPF source says tunneling).
//
// ADR-018: ZERO new locks (single-threaded startup). NO MINIMAL REAL — every
// DP/event here is real, permanent, resolvable code. The 11k-8 audit table is
// the acceptance checklist: EVERY row now registers + resolves.

#include "vaml/core/Brush.h"              // S643b-1: default_black_brush (the shared paint default)
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/RoutedEvent.h"
#include "vaml/core/Value.h"
// S1505 — force compilation of the text-engine root interface + its new support
// types (they were previously dead (un-included) scaffold; this TU keeps them
// build-verified). Removing a declaration here breaks the build, by design.
#include "vaml/core/ContentPosition.h"
#include "vaml/core/ITextPointer.h"
#include "vaml/core/LocalValueEnumerator.h"
#include "vaml/core/Type.h"
#include "vaml/core/SplayTreeNode.h"
#include "vaml/core/TextTreeNode.h"

#include <string>
#include <cmath>

namespace vaml {
namespace detail {

// S1582 C — the string (name, owner) guarded-registration form is DELETED; the
// sole guard is the numeric one below (idempotent by the committed PropertyId),
// which is what every closure call site already uses.
//
// S1582_6 numeric form — register by the COMMITTED id only (no string owner).
// Idempotent by NUMERIC identity (FromId, the canonical hot lookup); delegates
// to the numeric Register. The caller already holds the generated
// `ids::<Owner>::<Name>`.
inline const DependencyProperty& dp_register_guard(
    PropertyId id, ValueType type, PropertyMetadata metadata)
{
    if (const DependencyProperty* p = DependencyProperty::FromId(id))
    {
        return *p;
    }
    return DependencyProperty::Register(id, type, std::move(metadata));
}

inline void event_register(const char* name, RouteEventDirection dir)
{
    (void)RoutedEvent::registered(name, dir);
}

// Runs the FULL 11k-9 closure once (Meyers-static guard). Called from
// register_builtin_elements() (Element.cpp) so EVERY process registers the
// audited surface before any corpus load. Idempotent by the TryGet guards.
void run_dp_fidelity_closure()
{
    static bool done = false;
    if (done)
        return;
    done = true;

    // =====================================================================
    // BASE-CLASS SURFACES (the 11k-8 audit table)
    // Shared/Control-base names already owned by 11j-5 (FontSize/FontFamily/
    // Padding/HorizontalContentAlignment/VerticalContentAlignment) are SKIPPED
    // by the TryGet guard. Register the genuinely-missing base DPs.
    // =====================================================================

    // UIElement (beyond the shared Visibility/Opacity/Focusable/RenderTransform
    // already registered) — WPF-faithful base surface.
    dp_register_guard(::vaml::ids::UIElement::AllowDrop, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    // ClipToBounds is NOW a REAL UIElement-owned Bool DP registered at S834
    // (UIElement.cpp: ValueType::Bool, default false, NOT inherited,
    // PropertyFlags::AffectsArrange) — REMOVED from the fidelity table so the
    // S834 editor surface owns the single canonical registration (the exact
    // S595a IsHitTestVisible precedent above). The audited authoring
    // `ClipToBounds="true"/"false"` resolves through the Bool converter onto
    // that real DP, and FrameworkElement.GetLayoutClip (FE.cs:4874) ORs it into
    // the layout-clip gate (`NeedsClipBounds || ClipToBounds`).
    dp_register_guard(::vaml::ids::UIElement::SnapsToDevicePixels, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    // IsHitTestVisible is NOW a REAL UIElement-owned Bool DP registered at S595a
    // (UIElement.cpp, guarded + ValueType::Bool) — it is REMOVED from the fidelity
    // table so the S595a editor surface (Bool, default true, NOT inherited) owns
    // the single canonical registration (a Bool matches the AllowsTransparency/
    // Topmost precedent; the audited authoring `IsHitTestVisible="true"/"false"`
    // resolves through the Bool converter). It stays AUTHORED-resolvable (the 11k-9
    // closure intent) via that real registration.
    dp_register_guard(::vaml::ids::UIElement::IsManipulationEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::UIElement::Uid, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::UIElement::OpacityMask, ValueType::BrushId, PropertyMetadata::WithDefault(Value::BrushId(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::UIElement::CacheMode, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::UIElement::BitmapEffect, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::UIElement::BitmapEffectInput, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::UIElement::Effect, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    // S823 — RenderTransformOrigin is REMOVED from this fidelity table: the real
    // Point-typed UIElement DP (owner "UIElement", default (0,0), NOT inherited)
    // is the SINGLE canonical registration, delivered by UIElement.cpp (S823).
    // The invented String-typed placeholder row (`0.5,0.5`) is deleted; the raw
    // `"x,y"` attribute now converts via the S823 Point converter onto the real
    // Point DP, WPF-faithful (UIElement.cs:1378, default (0,0)).

    // FrameworkElement (beyond Width/Height/Margin/alignment/Tag already
    // shared) — WPF-faithful base surface.
    dp_register_guard(::vaml::ids::FrameworkElement::Name, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::FrameworkElement::DataContext, ValueType::UntypedPtr, PropertyMetadata::WithDefault(Value::UntypedPtr(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::FrameworkElement::Language, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::FrameworkElement::InputScope, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::FrameworkElement::FlowDirection, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    // UseLayoutRounding is NOW a REAL FrameworkElement-owned Bool DP registered
    // at S842a (FrameworkElement.cpp: ValueType::Bool, default false,
    // Inherits|AffectsMeasure, no Validate) — REMOVED from the fidelity table so
    // the S842a registration owns the single canonical row (the S595a/S834
    // precedent). The audited authoring `UseLayoutRounding="true"/"false"`
    // resolves through the Bool converter onto that real DP.
    dp_register_guard(::vaml::ids::FrameworkElement::OverridesDefaultStyle, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::FrameworkElement::FocusVisualStyle, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::FrameworkElement::Cursor, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::FrameworkElement::ForceCursor, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::FrameworkElement::ToolTip, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::FrameworkElement::ContextMenu, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // Control (beyond the shared 11j-5 bundle) — WPF-faithful.
    dp_register_guard(::vaml::ids::Control::BorderBrush, ValueType::Brush, PropertyMetadata::WithDefault(Value::Brush(default_black_brush()), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Control::BorderThickness, ValueType::Thickness, PropertyMetadata::WithDefault(Value::Thickness(vaml::Thickness{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Control::Background, ValueType::Brush, PropertyMetadata::WithDefault(Value::Brush(default_black_brush()), PropertyFlags::None));
    // InkCanvas also owns a Background brush (Element.cpp:3894, lazy). Register
    // here by guard so `of("Background","InkCanvas")` resolves WITHOUT
    // constructing a real InkCanvas (S803 composite; the 11k-9 audit pin + the
    // Button/ControlTemplate suites read it explicitly by owner).
    dp_register_guard(::vaml::ids::InkCanvas::Background, ValueType::Brush, PropertyMetadata::WithDefault(Value::Brush(default_black_brush()), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Control::TabIndex, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Control::IsTabStop, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    // Template (Control.TemplateProperty) is a ControlTemplate OBJECT (WPF
    // `ControlTemplate`), not a String — the honest object type is UntypedPtr
    // (the pre-Rule-4 String phantom is demolished).
    dp_register_guard(::vaml::ids::Control::Template, ValueType::UntypedPtr, PropertyMetadata::WithDefault(Value::UntypedPtr(nullptr), PropertyFlags::None));

    // ContentControl surface. Content is object-typed (UntypedPtr — the WPF
    // `object Content`); HasContent a read-only bool. ContentTemplate /
    // ContentTemplateSelector / ContentStringFormat are TEMPLATE/object DPs
    // (WPF DataTemplate / DataTemplateSelector / string) — the template ones are
    // the honest OBJECT type (UntypedPtr), NOT the pre-Rule-4 String phantom.
    dp_register_guard(::vaml::ids::ContentControl::Content, ValueType::UntypedPtr, PropertyMetadata::WithDefault(Value::UntypedPtr(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ContentControl::HasContent, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ContentControl::ContentTemplate, ValueType::UntypedPtr, PropertyMetadata::WithDefault(Value::UntypedPtr(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ContentControl::ContentTemplateSelector, ValueType::UntypedPtr, PropertyMetadata::WithDefault(Value::UntypedPtr(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ContentControl::ContentStringFormat, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // RangeBase (Value/Min/Max are per-control dotted; register the shared
    // change event + LargeChange/SmallChange ~ the value surface).
    // S1504-B: carry the WPF IsValidChange validator (finite AND non-negative)
    // so this never-lazy pin is behaviourally identical to the ctor path
    // (detail::register_rangebase_properties) regardless of which registers
    // first — the single "RangeBase" authority always rejects a negative /
    // non-finite Small/LargeChange.
    dp_register_guard(::vaml::ids::RangeBase::LargeChange, ValueType::Double, std::move(PropertyMetadata::WithDefault(Value::Double(1.0), PropertyFlags::None))
            .with_validate([](const Value& v) { const double x = v.get<double>(); return std::isfinite(x) && x >= 0.0; }));
    dp_register_guard(::vaml::ids::RangeBase::SmallChange, ValueType::Double, std::move(PropertyMetadata::WithDefault(Value::Double(0.1), PropertyFlags::None))
            .with_validate([](const Value& v) { const double x = v.get<double>(); return std::isfinite(x) && x >= 0.0; }));

    // ButtonBase (the shared ICommandSource surface — ClickEvent already shared).
    // CORRECT value types (the pre-Rule-4 phantoms typed Command/CommandTarget
    // as String; they hold the REAL vaml::ICommand* / DependencyObject* via
    // UntypedPtr — CommandParameter stays the authored String literal domain).
    dp_register_guard(::vaml::ids::ButtonBase::Command, ValueType::UntypedPtr, PropertyMetadata::WithDefault(Value::UntypedPtr(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ButtonBase::CommandParameter, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ButtonBase::CommandTarget, ValueType::UntypedPtr, PropertyMetadata::WithDefault(Value::UntypedPtr(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ButtonBase::ClickMode, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    // IsPressed (ButtonBase.cs:225) — shared, ONCE under ButtonBase.
    dp_register_guard(::vaml::ids::ButtonBase::IsPressed, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // Selector (per-control SelectedIndex/Item exist; the shared surface).
    // S1503 — SelectedIndex / SelectedItem are OWNED by Selector (WPF
    // Selector.cs:28); registered here (guarded) so the authored
    // `ComboBox.SelectedIndex` / bare `SelectedIndex=` resolve to the true base
    // owner WITHOUT constructing a selector (never-lazy pin), coexisting with
    // ensure_selector_properties_registered by (name, owner) idempotence.
    dp_register_guard(::vaml::ids::Selector::SelectedIndex, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(-1), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Selector::SelectedItem, ValueType::Object, PropertyMetadata::WithDefault(Value::Object(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Selector::IsSelectionActive, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Selector::IsSynchronizedWithCurrentItem, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Selector::SelectedValue, ValueType::Object, PropertyMetadata::WithDefault(Value::Object(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Selector::SelectedValuePath, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // ToggleButton (the shared IsChecked/IsThreeState surface, DECLARED ON
    // ToggleButton.cs and registered ONCE under the true base owner; CheckBox /
    // RadioButton resolve via the owner-chain). Correct value type: IsChecked is
    // the nullable three-state Int32 {0/1/2}; IsThreeState a bool-via-Int32.
    // Guarded (dp_register_guard) so the CheckBox/RadioButton ctors coexist.
    dp_register_guard(::vaml::ids::ToggleButton::IsChecked, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x >= 0 && x <= 2; }));
    dp_register_guard(::vaml::ids::ToggleButton::IsThreeState, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    // Register the shared event names.
    event_register("Checked",    RouteEventDirection::Bubble);
    event_register("Unchecked",  RouteEventDirection::Bubble);
    event_register("Indeterminate", RouteEventDirection::Bubble);

    // Thumb.
    dp_register_guard(::vaml::ids::Thumb::IsDragging, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    event_register("DragStarted",  RouteEventDirection::Bubble);
    event_register("DragDelta",    RouteEventDirection::Bubble);
    event_register("DragCompleted", RouteEventDirection::Bubble);

    // HeaderedContentControl / HeaderedItemsControl (Header already per-owner).
    dp_register_guard(::vaml::ids::HeaderedContentControl::HasHeader, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::HeaderedContentControl::HeaderTemplate, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::HeaderedContentControl::HeaderTemplateSelector, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::HeaderedContentControl::HeaderStringFormat, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // ItemsControl shared surface.
    // S1503 — Items / ItemsSource / ItemTemplate are OWNED by ItemsControl (WPF
    // ItemsControl.cs:46); registered here (guarded) so authored `ComboBox.Items`
    // / bare `Items=` resolve to the true base owner without constructing a
    // control (never-lazy pin).
    dp_register_guard(::vaml::ids::ItemsControl::Items, ValueType::ItemCollection, PropertyMetadata::WithDefault(Value::ItemCollection(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ItemsControl::ItemsSource, ValueType::ItemCollection, PropertyMetadata::WithDefault(Value::ItemCollection(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ItemsControl::ItemTemplate, ValueType::UntypedPtr, PropertyMetadata::WithDefault(Value::UntypedPtr(nullptr), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ItemsControl::HasItems, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ItemsControl::DisplayMemberPath, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ItemsControl::ItemTemplateSelector, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ItemsControl::ItemStringFormat, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ItemsControl::ItemsPanel, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ItemsControl::IsGrouping, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // =====================================================================
    // OWN-SURFACE DPs (per the 11k-8 audit) — the genuinely-missing set.
    // =====================================================================

    // ---- Button (ButtonBase + own: IsDefault/IsCancel/IsDefaulted) ----
    dp_register_guard(::vaml::ids::Button::IsDefault, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Button::IsCancel, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Button::IsDefaulted, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- TextBox (TextBoxBase + own; Text/AcceptsReturn already owned) ----
    // S1581-A: TextBox.TextWrapping is an AddOwner alias of TextBlock.TextWrapping
    // (WPF TextBox.cs:576); registered by PropertyAddOwnerBindings, not here.
    // [MINIMAL REAL removed] the distinct registration is RETIRED, not retained.
    dp_register_guard(::vaml::ids::TextBox::MinLines, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBox::MaxLines, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBox::CharacterCasing, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBox::MaxLength, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    // S1581-A: TextBox.TextAlignment is an AddOwner alias of Block.TextAlignment
    // (WPF TextBox.cs:743); registered by PropertyAddOwnerBindings, not here.
    // [MINIMAL REAL removed] the distinct registration is RETIRED, not retained.
    // S1581-A: TextBox.TextDecorations is an AddOwner alias of Inline.TextDecorations
    // (WPF TextBox.cs:920); registered by PropertyAddOwnerBindings, not here.
    // [MINIMAL REAL removed] the distinct registration is RETIRED, not retained.

    // ---- Slider (RangeBase + own; Value/Min/Max already dotted) ----
    // 11s — Slider.Delay / Slider.Interval are registered OWNER-QUALIFIED under
    // "Slider" (in register_slider_properties, WPF Slider.cs:295/320 AddOwner),
    // coexisting with RepeatButton.Delay / RepeatButton.Interval by the
    // composite (name, owner) key. The name-unique disambiguation that forced
    // Slider onto RepeatButton's bare Delay/Interval is ABOLISHED by 11s; a
    // corpus `<Slider Delay=...>` resolves against Slider's OWN registration.
    // Re-registered here by guard so the 11k-9 audit pin (dp_exists) sees them
    // WITHOUT constructing a Slider (never-lazy pin) — dp_register_guard is
    // idempotent by the (name, owner) pair, so it coexists with the ctor.
    dp_register_guard(::vaml::ids::Slider::Delay, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Slider::Interval, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    // The remaining Slider-only guards stay under Slider.
    dp_register_guard(::vaml::ids::Slider::IsDirectionReversed, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Slider::IsSnapToTickEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Slider::TickPlacement, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Slider::TickFrequency, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(1.0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Slider::Ticks, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Slider::IsSelectionRangeEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Slider::SelectionStart, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Slider::SelectionEnd, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Slider::IsMoveToPointEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- ScrollViewer (own; offset + visibility) ----
    dp_register_guard(::vaml::ids::ScrollViewer::HorizontalScrollBarVisibility, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ScrollViewer::VerticalScrollBarVisibility, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ScrollViewer::CanContentScroll, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ScrollViewer::IsDeferredScrollingEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ScrollViewer::PanningMode, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    // ---- Label (ContentControl b/; Content/Foreground already owned) ----
    dp_register_guard(::vaml::ids::Label::Target, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // ---- ProgressBar (RangeBase + own: IsIndeterminate/Orientation) ----
    dp_register_guard(::vaml::ids::ProgressBar::IsIndeterminate, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- ComboBox (Selector + ItemsControl + own) ----
    dp_register_guard(::vaml::ids::ComboBox::MaxDropDownHeight, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::ComboBox::IsEditable, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ComboBox::IsReadOnly, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ComboBox::ShouldPreserveUserEnteredPrefix, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ComboBox::StaysOpenOnEdit, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- ListBox (Selector + own: SelectionMode) ----
    dp_register_guard(::vaml::ids::ListBox::SelectionMode, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    // ---- ListView: View ----
    dp_register_guard(::vaml::ids::ListView::View, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // ---- ScrollBar: Orientation present; nothing more (ViewportSize owned) ----
    // (RangeBase LargeChange/SmallChange registered above under "RangeBase".)

    // ---- RepeatButton: Delay/Interval/IsPressed (11k-2, lazily in ctor) ----
    // 11s re-registers Delay/Interval HERE by guard so the 11k-9 audit pin
    // (dp_exists) sees RepeatButton's own owners WITHOUT constructing a
    // RepeatButton (never-lazy; idempotent by the (name, owner) pair with the
    // ctor's register_repeatbutton_properties, whichever runs first). They
    // coexist with the 11s-re-added Slider.Delay/Slider.Interval by the
    // composite key (WPF Slider.cs:295/320 AddOwner).
    dp_register_guard(::vaml::ids::RepeatButton::Delay, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::RepeatButton::Interval, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    // ---- Viewbox: Stretch/StretchDirection (11k-2, lazily in ctor) ----
    // 11s re-registers Viewbox.StretchDirection HERE by guard so the audit pin
    // (dp_exists) sees Viewbox's own owner WITHOUT constructing a Viewbox
    // (never-lazy; idempotent with the ctor). It coexists with the 11s-re-added
    // Image.StretchDirection by the composite key (WPF Image.cs:135 AddOwner).
    dp_register_guard(::vaml::ids::Viewbox::StretchDirection, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(2), PropertyFlags::AffectsMeasure));
    // (Image.StretchDirection itself is a 11s re-addition — guard just above.)
    dp_register_guard(::vaml::ids::Image::StretchDirection, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(2), PropertyFlags::AffectsMeasure));

    // ---- ToolBar (own: IsOverflowItem/OverflowMode missing beyond 11k-2) ----
    dp_register_guard(::vaml::ids::ToolBar::IsOverflowItem, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ToolBar::OverflowMode, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    // ---- Expander (ExpandDirection beyond IsExpanded owned) ----
    dp_register_guard(::vaml::ids::Expander::ExpandDirection, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    // IsExpanded/Expander (+ Header) are registered lazily by Element.cpp's
    // register_expander_properties() on Expander construction; re-register here
    // by guard so the 11k-9 audit pin (dp_exists) sees them WITHOUT constructing
    // an element, and to keep the closure genuinely complete (never-lazy pin).
    dp_register_guard(::vaml::ids::Expander::Header, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Expander::IsExpanded, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    // ---- GroupBox: header already owned; ContentControl surface via base ----

    // ---- ToolTip (own: HasDropShadow/StaysOpen/PlacementTarget/Rect) ----
    dp_register_guard(::vaml::ids::ToolTip::HasDropShadow, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ToolTip::StaysOpen, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::ToolTip::PlacementRectangle, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // ---- Popup (own: PopupAnimation beyond 11k-2 StaysOpen; AllowsTransparency
    //      is Popup-owned — 11s re-added under "Popup", WPF Popup.cs:794-795
    //      AddOwner, coexisting with Window.AllowsTransparency by the composite
    //      key) ----
    dp_register_guard(::vaml::ids::Popup::PopupAnimation, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    // 11s — the audit pin (dp_exists) for Popup.AllowsTransparency; re-added by
    // guard so it registers WITHOUT constructing a Popup (never-lazy pin).
    dp_register_guard(::vaml::ids::Popup::AllowsTransparency, ValueType::Bool, std::move(PropertyMetadata::WithDefault(Value::Bool(false), PropertyFlags::None))
            .with_validate([](const Value& v) { return v.type() == ValueType::Bool; }));
    // StaysOpen/Popup + IsOpen/Placement/HorizontalOffset/VerticalOffset are
    // registered lazily by Element.cpp's register_popup_properties() on Popup
    // construction; re-register StaysOpen here by guard so the 11k-9 audit pin
    // (dp_exists) sees it without constructing an element (never-lazy pin).
    dp_register_guard(::vaml::ids::Popup::StaysOpen, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None));

    // ---- Window (beyond 11j-4 set; adds Title/SizeToContent/WindowState) ----
    dp_register_guard(::vaml::ids::Window::Title, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Window::SizeToContent, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Window::WindowState, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Window::ShowInTaskbar, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Window::ShowActivated, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::Window::Top, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::Window::Left, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));

    // ---- TextBlock (own; 11s re-added TextBlock.FontSize under its REAL WPF
    //       owner "TextBlock", WPF TextBlock.cs:776 AddOwner, coexisting with
    //       Control.FontSize by the composite key; the remaining text DPs
    //       register here per the 11k-8 TextBlock row) ----
    dp_register_guard(::vaml::ids::TextBlock::FontSize, ValueType::Double, std::move(PropertyMetadata::WithDefault(Value::Double(12.0), PropertyFlags::None))
            .with_validate([](const Value& v) { return v.get<double>() >= 0.0; }));
    dp_register_guard(::vaml::ids::TextBlock::FontStyle, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBlock::FontStretch, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBlock::LineHeight, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBlock::LineStackingStrategy, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBlock::BaselineOffset, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBlock::TextEffects, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBlock::IsHyphenationEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    // TextWrapping/TextAlignment/TextTrimming are also shared TextBlock text
    // DPs — register under TextBlock so the unprefixed corpus form resolves.
    dp_register_guard(::vaml::ids::TextBlock::TextWrapping, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBlock::TextAlignment, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TextBlock::TextTrimming, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    // ---- S1580_1.b (D1) — promote TextElement/Block/Inline (FlowDocument text
    //  tree) + KeyboardNavigation + TextBoxBase to real DP owners. MINIMAL REAL;
    //  the alias/AddOwner metadata axis is S1580_3 (RESOLVED BY S1580_3). Direct
    //  DependencyProperty::Register (brand-new owner/name pairs, no prior id) so
    //  the codegen scan owns a (name, owner) witness for --audit-owners + the
    //  base-ref witness. WPF sources: TextElement.cs / Block.cs / Inline.cs /
    //  KeyboardNavigation.cs / TextBoxBase.cs. Additive coexist under the
    //  composite (name, ownerType) key.
    (void)DependencyProperty::Register(::vaml::ids::TextElement::FontSize, ValueType::Double, std::move(PropertyMetadata::WithDefault(Value::Double(12.0), PropertyFlags::None))
            .with_validate([](const Value& v) { return v.get<double>() >= 0.0; }));
    (void)DependencyProperty::Register(::vaml::ids::TextElement::Foreground, ValueType::Brush, PropertyMetadata::WithDefault(Value::Brush(default_black_brush()), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextElement::Background, ValueType::Brush, PropertyMetadata::WithDefault(Value::Brush(default_black_brush()), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextElement::FontFamily, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextElement::FontStyle, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextElement::FontStretch, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextElement::FontWeight, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    (void)DependencyProperty::Register(::vaml::ids::Block::LineHeight, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::Block::LineStackingStrategy, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::Block::Padding, ValueType::Thickness, PropertyMetadata::WithDefault(Value::Thickness(vaml::Thickness{}), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::Block::TextAlignment, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::Block::IsHyphenationEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    (void)DependencyProperty::Register(::vaml::ids::Inline::BaselineOffset, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::Inline::TextDecorations, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    (void)DependencyProperty::Register(::vaml::ids::KeyboardNavigation::AcceptsReturn, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // S1580_3 E1 — KeyboardNavigation.BringIntoViewOnFocusChange (WPF
    // KeyboardNavigation.cs:281/288, an attached DP; default true, no options).
    (void)DependencyProperty::Register(::vaml::ids::KeyboardNavigation::BringIntoViewOnFocusChange, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::AutoWordSelection, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- S1505 D2 — TextBoxBase owned DPs (WPF TextBoxBase.cs). bool DPs use
    //      the SAME ValueType::Int32 0/1 model as AutoWordSelection/AcceptsReturn
    //      above (the class-local convention). Defaults are the source defaults:
    //        IsReadOnlyCaretVisible  bool false   (TextBoxBase.cs:446)
    //        AcceptsTab              bool false   (TextBoxBase.cs:488)
    //        IsUndoEnabled           bool true    (TextBoxBase.cs:683)
    //        UndoLimit               int  -1      (TextBoxBase.cs:726, UndoLimitDefaultValue=-1; validate >= -1) ----
    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::IsReadOnlyCaretVisible, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::AcceptsTab, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::IsUndoEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::UndoLimit, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(-1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x >= -1; }));

    // ---- S1505 D2 — TextBoxBase brush/selection DPs. Brush defaults use the
    //      core-wide default_black_brush() convention (identical treatment to
    //      TextElement.Foreground/Background, Control.Background, …; the true
    //      SystemColors.Highlight(Text)Brush feed is the later renderer/culture
    //      step — ResourceDictionary.h:49,258, NOT introduced here). Defaults:
    //        SelectionBrush            Brush (GetDefaultSelectionBrush)  (TextBoxBase.cs:781)
    //        SelectionTextBrush        Brush (GetDefaultSelectionTextBrush) (TextBoxBase.cs:800)
    //        SelectionOpacity          double 0.4 (adorner default)     (TextBoxBase.cs:831)
    //        CaretBrush                Brush null                       (TextBoxBase.cs:851)
    //        IsSelectionActive         bool false, RegisterAttachedReadOnly (TextBoxBase.cs:865)
    //        IsInactiveSelectionHighlightEnabled bool false             (TextBoxBase.cs:879)
    //      PropertyChanged=UpdateCaretElement callbacks are engine behaviour (TextEditor),
    //      resolved with the caret/TextEditor facade — not modelled as metadata here.
    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::SelectionBrush, ValueType::Brush, PropertyMetadata::WithDefault(Value::Brush(default_black_brush()), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::SelectionTextBrush, ValueType::Brush, PropertyMetadata::WithDefault(Value::Brush(default_black_brush()), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::SelectionOpacity, ValueType::Double, PropertyMetadata::WithDefault(Value::Double(0.4), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::CaretBrush, ValueType::Brush, PropertyMetadata::WithDefault(Value::Brush(default_black_brush()), PropertyFlags::None));
    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::IsSelectionActive, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::ReadOnly))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    (void)DependencyProperty::Register(::vaml::ids::TextBoxBase::IsInactiveSelectionHighlightEnabled, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- Border: BorderBrush/Thickness/CornerRadius + Padding all Border-
    //      owned. 11s re-added Border.Padding under its REAL WPF owner "Border"
    //      (WPF Border.cs:142-143 Register), coexisting with Control.Padding by
    //      the composite key; re-registered here by guard for the audit pin
    //      (never-lazy; idempotent with the ctor). ----
    dp_register_guard(::vaml::ids::Border::Padding, ValueType::Thickness, PropertyMetadata::WithDefault(Value::Thickness(vaml::Thickness{}), PropertyFlags::None));

    // ---- DockPanel: LastChildFill ----
    dp_register_guard(::vaml::ids::DockPanel::LastChildFill, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- RadioButton: GroupName ----
    dp_register_guard(::vaml::ids::RadioButton::GroupName, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // ---- Image: Source/IconKey/Stretch + Width/Height; StretchDirection is
    //      Image-owned (11s — re-added under "Image", WPF Image.cs:135
    //      AddOwner, coexisting with Viewbox.StretchDirection by the composite
    //      key). Image.Stretch is Image-owned (dotted) — both resolve. ----

    // ---- 11k-4 brush surfaces (Geometry/Drawing common Transform already
    //      owned; the remaining 11k-8 brush rows) ----
    dp_register_guard(::vaml::ids::DrawingGroup::ClipGeometry, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::DrawingGroup::GuidelineSet, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // ---- DataGrid (own; existing dotted set + the remaining 11k-8 rows) ----
    dp_register_guard(::vaml::ids::DataGrid::CanUserResizeColumns, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::DataGrid::ColumnWidth, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string("Auto")), PropertyFlags::None));
    dp_register_guard(::vaml::ids::DataGrid::GridLinesVisibility, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::DataGrid::CanUserSortColumns, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::DataGrid::FrozenColumnCount, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::DataGrid::CanUserReorderColumns, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));
    dp_register_guard(::vaml::ids::DataGrid::ClipboardCopyMode, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::DataGrid::EnableRowVirtualization, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- TreeView/TreeViewItem (the 11k-8 audit rows) ----
    // S803: the flattened composite keys (SelectedItem/SelectedValue/IsExpanded
    // with owners TreeView/TreeViewItem) are OWNED + registered lazily by
    // Element.cpp's register_treeview_properties()/register_treeviewitem_properties()
    // on tree construction. Re-register the audit-pinned rows here by guard so
    // they resolve WITHOUT constructing an element and the 11k-9 dp_exists pin
    // holds (never-lazy). The routed event stays here.
    event_register("SelectedItemChanged", RouteEventDirection::Bubble);
    dp_register_guard(::vaml::ids::TreeView::ItemsSource, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TreeView::SelectedItem, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TreeView::SelectedValue, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TreeView::SelectedValuePath, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TreeViewItem::IsExpanded, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TreeViewItem::IsSelected, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::TreeViewItem::Header, ValueType::String, PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));

    // ---- MenuItem own (already owned) + the shared HeaderedItems surface ----
    // ---- DatePicker rows (the 11k-8 audit) ----
    // S803: SelectedDate is OWNED + registered lazily by Element.cpp's
    // register_datepicker_properties() as ValueType::Int64. Re-register here by
    // guard so the 11k-9 audit pin resolves WITHOUT constructing a DatePicker
    // (never-lazy). The old guard row registered it as String and collides
    // post-flatten — REMOVED. The remaining DatePicker rows below are genuinely
    // missing from Element.cpp and stay here.
    dp_register_guard(::vaml::ids::DatePicker::SelectedDate, ValueType::Int64, PropertyMetadata::WithDefault(Value::Int64(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::DatePicker::SelectedDateFormat, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::DatePicker::FirstDayOfWeek, ValueType::Int32, PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    dp_register_guard(::vaml::ids::DatePicker::IsTodayHighlighted, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- GridSplitter own (already owned: ResizeDirection/Behavior/
    //      DragIncrement/KeyboardIncrement); ShowsPreview/PreviewStyle ----
    dp_register_guard(::vaml::ids::GridSplitter::ShowsPreview, ValueType::Int32, std::move(PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None))
            .with_validate([](const Value& v) { const int x = v.get<int>(); return x == 0 || x == 1; }));

    // ---- PasswordBox (own already owned: Password/MaxLength/PasswordChar) ----
    // ---- StatusBar (own already owned: Dock) ----
    // ---- Menu (own already owned: IsMainMenu) ----

    // =====================================================================
    // ROUTED EVENTS register (the 11k-8 per-control event rows not yet).
    // =====================================================================
    event_register("ValueChanged", RouteEventDirection::Bubble);
    event_register("TextChanged",  RouteEventDirection::Bubble);
    event_register("SelectionChanged", RouteEventDirection::Bubble);
    event_register("ScrollChanged", RouteEventDirection::Bubble);
    event_register("Scroll",       RouteEventDirection::Bubble);
    event_register("Expanded",     RouteEventDirection::Bubble);
    event_register("Collapsed",    RouteEventDirection::Bubble);
    event_register("Opened",       RouteEventDirection::Bubble);
    event_register("Closed",       RouteEventDirection::Bubble);
    event_register("Loaded",       RouteEventDirection::Bubble);
    event_register("Unloaded",     RouteEventDirection::Bubble);
    event_register("GotFocus",     RouteEventDirection::Bubble);
    event_register("LostFocus",    RouteEventDirection::Bubble);
    event_register("SizeChanged",  RouteEventDirection::Bubble);
    event_register("Click",        RouteEventDirection::Bubble);
    event_register("PasswordChanged", RouteEventDirection::Bubble);
    event_register("SelectedDateChanged", RouteEventDirection::Bubble);
}

} // namespace detail

// Public entry — called from register_builtin_elements() (Element.cpp). Defined
// inside `namespace vaml` (the Element.h forward declaration is also in vaml).
void vaml_run_dp_fidelity_closure()
{
    vaml::detail::run_dp_fidelity_closure();
}

} // namespace vaml
