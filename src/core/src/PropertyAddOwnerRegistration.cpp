// VAML PropertyAddOwnerRegistration - S1580_1.0 (dep:S1579): the production
// AGGREGATOR + metadata CONTENT factory that turn the committed AddOwner table
// (src/core/generated/property_id_addowner.tsv) into a live, applied binding.
//
// The codegen owns PRESENCE (PropertyAddOwnerBindings.inc); this file owns the
// CONTENT for the `supplied` rows (PropertyMetadata is move-only and built from
// C++ callbacks, so it cannot live in the emitted table).
//
// WPF ground truth (E:\GitRepos\wpf ...\DependencyProperty.cs):
//   * AddOwner(Type, PropertyMetadata) :742-772 -> OverrideMetadata :761-764.
//   * WrapPanel.Orientation   = StackPanel.OrientationProperty.AddOwner(...)
//     (WrapPanel.cs:132-138): Horizontal, AffectsMeasure, OnOrientationChanged.
//   * {Border,Page,ToolBarTray}.Background = Panel.BackgroundProperty.AddOwner(
//     ownerType, new FrameworkPropertyMetadata(null, AffectsRender,
//     SubPropertiesDoNotAffectRender)) -> identical to the declarer metadata.
#include "vaml/core/PropertyAddOwnerBindings.h"

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Value.h"
#include "vaml/core/ElementTypes.h"          // Orientation
#include "vaml/core/Element.h"               // vaml_run_dp_fidelity_closure
#include "vaml/core/Panel.h"                 // detail::ensure_panel_properties_registered
#include "vaml/core/Element.h"               // vaml_run_dp_fidelity_closure (S1580_1b declarers)
#include "vaml/core/detail/ElementDetail.h"  // ensure_stackpanel/popup/viewbox/wrappanel
#include "vaml/core/generated/OwnerIds.h"    // OwnerIDS

#include <cstdint>
#include <optional>

namespace vaml {
namespace {

// The production metadata CONTENT supplier. Consulted ONLY for `supplied` rows:
// the three Background secondaries (Border/Page/ToolBarTray) and the Orientation
// secondary (WrapPanel). Returning std::nullopt is a HARD ERROR at the call site
// (the engine throws rather than silently downgrade to AddOwner(ownerType)).
std::optional<PropertyMetadata> wrap_addowner_factory(PropertyId declarer, OwnerID secondary)
{
    // Orientation: StackPanel.OrientationProperty.AddOwner(typeof(WrapPanel),
    //   new FrameworkPropertyMetadata(Orientation.Horizontal, AffectsMeasure,
    //   OnOrientationChanged)) - WrapPanel.cs:132-138. The default is the
    //   OWNER-SCOPED Horizontal (the declarer StackPanel's is Vertical); Merge
    //   (inside OverrideMetadata) unions AffectsMeasure onto the base flags.
    if (secondary == OwnerID{static_cast<std::uint16_t>(OwnerIDS::WrapPanel)})
    {
        return PropertyMetadata::WithDefault(
            Value::Int32(static_cast<std::int32_t>(Orientation::Horizontal)),
            PropertyFlags::AffectsMeasure);
    }

    // Background secondaries (Border/Page/ToolBarTray): WPF passes
    //   new FrameworkPropertyMetadata(null, AffectsRender, SubPropertiesDoNotAffectRender),
    // identical to the Panel.Background declarer. without_default() makes Merge
    // inherit the declarer default; Merge also inherits the declarer callbacks
    // when the override supplies none - so the merged metadata equals the
    // declarer's, exactly WPF's AddOwner-with-identical-metadata result.
    // DependencyProperty.cs AddOwner:745-770.
    const DependencyProperty* dp = DependencyProperty::FromId(declarer);
    if (dp == nullptr) { return std::nullopt; }
    const PropertyMetadata& base = dp->metadata();
    return PropertyMetadata::WithDefault(base.defaultValue(), base.flags()).without_default();
}

} // namespace

ApplyReport ensure_all_element_properties_registered()
{
    static bool done = false;
    static ApplyReport report{};
    if (done) { return report; }
    done = true;

    // S1580_1.b — guarantee EVERY declarer the table references is live before we
    // apply, including the TextElement/Block/Inline/KeyboardNavigation/TextBoxBase
    // owners that the DP-fidelity closure (not the per-owner ensure_* helpers)
    // registers. done-guarded + idempotent, so this is a no-op at real startup
    // (register_builtin_elements already ran it) and authoritative when a test
    // calls ensure_all_element_properties_registered() directly.
    vaml_run_dp_fidelity_closure();

    // Register the DECLARERS the table references, root->leaf, so every row can
    // apply (declarer_not_registered == 0). Panel.Background first (Panel is the
    // base), then the derived declarers, then WrapPanel's own real DPs.
    detail::ensure_panel_properties_registered();      // Panel.Background
    detail::ensure_stackpanel_properties_registered(); // StackPanel.Orientation
    detail::ensure_popup_properties_registered();      // Popup.StaysOpen
    detail::ensure_viewbox_properties_registered();    // Viewbox.Stretch / StretchDirection
    detail::ensure_wrappanel_properties_registered();  // WrapPanel.ItemWidth / ItemHeight

    set_addowner_metadata_factory(&wrap_addowner_factory);
    report = apply_addowner_bindings(); // the GENERATED table, applied once
    return report;
}

} // namespace vaml
