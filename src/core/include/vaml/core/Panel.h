#pragma once
// S1501 (dep:S1500) — Panel, the WPF-faithful abstract panel base, extracted
// from Scaffolding.h into its OWN header (one WPF *.cs file = one C++ .h/.cpp
// pair). Source of truth: PresentationFramework\System\Windows\Controls\
// Panel.cs (1056 lines). Every row below cites its source line.
//
// WHAT WPF's Panel ACTUALLY IS (and what this header therefore declares):
//   * `public abstract class Panel : FrameworkElement, IAddChild`
//     (Panel.cs:22). ABSTRACT — Panel is never an authored element, so it is
//     NOT registered as an element factory.
//   * Panel declares NO layout override at all. FrameworkElement.MeasureOverride
//     returns Size(0,0) (FrameworkElement.cs:5077-5080) and ArrangeOverride
//     returns finalSize (FrameworkElement.cs:5111-5114). The VAML base that used
//     to measure-all-children/fill-all-children here was an INVENTION and is
//     DELETED by S1501 (D2). Concrete panels override both with their own real
//     algorithms.
//   * Panel owns EXACTLY THREE dependency properties:
//       BackgroundProperty  (Brush, default null, AffectsRender |
//                            SubPropertiesDoNotAffectRender)  Panel.cs:132-138
//       IsItemsHostProperty (bool, default false, NotDataBindable) Panel.cs:206-214
//       ZIndexProperty      (attached int, default 0)            Panel.cs:900-907
//     `Background` is owned by BOTH Panel and Control, so the global identity is
//     the composite (name, ownerType) pair and resolution walks the real class
//     chain (a StackPanel has no Control ancestor, so Control.Background is
//     unreachable from it).
//   * Panel's ZIndex is realized as a LOGICAL->VISUAL INDEX LOOKUP TABLE, never
//     by reordering the children collection:
//       GetVisualChild(int index)  Panel.cs:371-381
//         `if (IsZStateDirty) RecomputeZState(); return _uiElementCollection[
//           _zLut != null ? _zLut[index] : index];`
//       RecomputeZState()          Panel.cs:983-1052
//         stable sort key `((Int64)z << 32) + i`, `lutRequired` only when z is
//         NOT monotonic in index, `_zLut = null` on the monotonic fast path.
//       Children stay INSERTION-ORDERED (Panel.cs:170-179, :627-792).
//     `VirtualizingStackPanel` mutates VISUAL order independently of item order
//     while recycling (VirtualizingStackPanel.cs:1686-1698, :8714, :8726), so a
//     children re-sort would corrupt it. VAML expresses the same seam as the
//     virtual visual-child accessor pair on UIElement (visual_child_count /
//     visual_child_at), which Panel overrides with the LUT.
//   * Panel carries VIRTUALIZATION STATE on purpose: six `VSP_*` internal bools
//     (Panel.cs:411-503) over a private byte store (BoolField, Panel.cs:831-842;
//     GetBoolField/SetBoolField Panel.cs:794-809) and
//     `EffectiveValuesInitialSize => 9` (Panel.cs:816-819).
//   * `IsItemsHost` is not decorative: it substitutes the children collection
//     (InternalChildren -> EnsureGenerator, Panel.cs:327-348), empties
//     LogicalChildren (Panel.cs:143-157) and REFUSES user children
//     (IAddChild.AddChild throws Panel_BoundPanel_NoChildren, Panel.cs:79-95).
//
// SCOPE BOUNDARY (recorded, not silent): the ItemContainerGenerator-backed
// children machinery (EnsureGenerator/GenerateChildren/OnItemsChanged*/Add-/
// Remove-/Replace-/Move-/ResetChildren/VerifyBoundState/ConnectTo-/
// DisconnectFromGenerator, Panel.cs:396-402, :509-543, :552-564, :566-596,
// :610-624, :645-707, :709-792) requires `ItemContainerGenerator` — a nested
// `private class Generator` inside a 3111-line WPF type (ItemContainerGenerator
// .cs:1311) — plus `ItemsControl`/`GroupItem`/`ItemsPresenter`. Those rows are
// tracked to the S1501-E sub-step (the IsItemsHost writer chain). This header
// declares the Panel-visible contract of that surface (is_items_host-driven
// child refusal + logical-children suppression + the generator accessor) so no
// symbol is silently absent.

#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // Brush (Panel.Background is a Brush object)
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FrameworkElement.h" // WPF: Panel : FrameworkElement (Panel.cs:22)
#include "vaml/core/UIElement.h"
#include "vaml/core/Value.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace vaml {

namespace detail {
// Idempotent registration of the THREE Panel-owned DPs (Panel.cs:132, :206,
// :900). Meyers-static guarded, mirroring register_builtin_elements().
void ensure_panel_properties_registered();
} // namespace detail

// Forward declaration of the (S1501-E) item container generator handle. Panel's
// `Generator` accessor returns it through a narrow door (D5: the WPF
// implementation type is a PRIVATE nested class, never a public top-level type).
class ItemContainerGenerator;

class VAML_CORE_EXPORT Panel : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Panel.inc"
    ~Panel() override;

    // --- Background (Panel.cs:122-138) ------------------------------------
    // Brush, default null. Metadata: AffectsRender | SubPropertiesDoNotAffectRender
    // (Panel.cs:132-138). A null Background paints nothing (WPF OnRender fills
    // only when Background != null, Panel.cs:57-69).
    [[nodiscard]] SetResult set_background(std::shared_ptr<Brush> value);
    [[nodiscard]] std::shared_ptr<Brush> background() const;
    [[nodiscard]] static const DependencyProperty& background_property();

    // --- The paint-Background RESOLUTION (composite-identity honest) -------
    // `Background` is owned by BOTH Panel (Panel.cs:132-138) and Control, so the
    // owner a given element paints from is decided by its REAL class chain: a
    // Panel-derived element resolves the Panel-owned pair when it carries a
    // LOCAL value there, otherwise the chain continues to Control.Background.
    // This is the ONE resolution authority shared by the renderer and the tests
    // (never a hard-coded owner label).
    [[nodiscard]] static const DependencyProperty& resolve_background_property(
        const DependencyObject& obj);
    [[nodiscard]] static Value resolve_background(const DependencyObject& obj);

    // --- IsItemsHost (Panel.cs:206-226) -----------------------------------
    // bool, default false, NotDataBindable + PropertyChangedCallback
    // (OnIsItemsHostChanged). Setting it makes this panel an ItemsControl's
    // items host: user children are REFUSED (Panel.cs:82-85) and LogicalChildren
    // is empty (Panel.cs:143-157).
    [[nodiscard]] SetResult set_is_items_host(bool value);
    [[nodiscard]] bool is_items_host() const;
    [[nodiscard]] static const DependencyProperty& is_items_host_property();

    // --- ZIndex (attached, Panel.cs:900-931) ------------------------------
    // int, default 0 (c_zDefaultValue, Panel.cs:848). ATTACHED: the key is owned
    // by Panel, the value is stored on any DependencyObject. A null argument is
    // a no-op/0 exactly as WPF (Panel.cs:914-919, :926-931).
    [[nodiscard]] static SetResult set_z_index(DependencyObject& obj, std::int32_t value);
    [[nodiscard]] static std::int32_t z_index(const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& z_index_property();

    // --- Children / LogicalChildren / ShouldSerializeChildren -------------
    // Panel.cs:170-198. `children_view` is the WPF `Children` (an
    // insertion-ordered, non-owning view of the S121 owned child list — ONE
    // collection, never a second one).
    [[nodiscard]] std::vector<UIElement*> children_view() const;
    [[nodiscard]] bool should_serialize_children() const;
    // Panel.cs:143-157: EMPTY when this panel is an items host or has zero
    // visual children, else the visual children.
    [[nodiscard]] std::vector<UIElement*> logical_children() const;

    // --- Orientation surface (Panel.cs:288-316) --------------------------
    // `LogicalOrientationPublic`/`HasLogicalOrientationPublic` are the public
    // accessors over the protected-internal virtuals (Panel.cs:297-300 default
    // Orientation.Vertical, :313-316 default false).
    [[nodiscard]] Orientation logical_orientation_public() const;
    [[nodiscard]] bool has_logical_orientation_public() const;

    // --- VisualChildrenCount / GetVisualChild (Panel.cs:353-381) ---------
    // Overrides the UIElement visual-child seam with the Z-INDEX LUT. The
    // children collection itself is NEVER reordered.
    [[nodiscard]] std::size_t visual_child_count() const override;
    [[nodiscard]] UIElement* visual_child_at(std::size_t index) const override;

    // --- IsDataBound (Panel.cs:552-558) ----------------------------------
    // `IsItemsHost && generator != null`. Real (readable) now; non-null only
    // once the S1501-E generator chain lands.
    [[nodiscard]] bool is_data_bound() const;

    // --- IAddChild.AddChild (Panel.cs:79-95) ------------------------------
    // Overrides the UIElement child-append to REFUSE children when this panel is
    // an items host (the WPF `throw new InvalidOperationException(
    // SRID.Panel_BoundPanel_NoChildren)`).
    void add_child(std::unique_ptr<UIElement> child) override;

protected:
    // WPF `protected Panel()` (Panel.cs:39-42).
    Panel();

    // WPF Panel.cs:240-283 — the IsItemsHost PropertyChangedCallback target.
    virtual void on_is_items_host_changed(bool oldValue, bool newValue);

    // --- S1591 / D7 — OnRender (the paint-Background record) --------------
    // WPF Panel.OnRender (Panel.cs:57-69): reads `Background`; when non-null,
    // fills the whole render bounds with a rectangle. The Vaml flat DrawItem
    // stream carries the arranged box (ink_rect == {layout_offset, RenderSize}),
    // so the fill covers that box (the codebase's existing Ellipse/Rectangle
    // OnRender convention) — the faithful "fill the render bounds" draw.
    void OnRender(DrawingContext& drawingContext) override;

    // WPF Panel.cs:297-300 / :313-316.
    [[nodiscard]] virtual Orientation logical_orientation() const;
    [[nodiscard]] virtual bool has_logical_orientation() const;

    // WPF Panel.cs:959-968 / :970-980 — the z-state dirty query + invalidator.
    void invalidate_z_state();
    [[nodiscard]] bool is_z_state_dirty() const;

    // UIElement hook (the OnVisualChildrenChanged mirror, Panel.cs:859-891):
    // any child list change dirties the z-state.
    void on_children_changed() override;

    // WPF Panel.cs:396-402 — the generator accessor (nullptr until the
    // S1501-E chain installs one).
    [[nodiscard]] ItemContainerGenerator* generator() const;

private:
    // WPF `private enum BoolField : byte` (Panel.cs:831-842). Ordinals are the
    // WPF bit values, preserved exactly.
    enum class BoolField : std::uint8_t
    {
        IsZStateDirty            = 0x01,
        IsZStateDiverse          = 0x02,
        IsVirtualizing           = 0x04, // used by VirtualizingStackPanel
        HasMeasured              = 0x08,
        IsPixelBased             = 0x10,
        InRecyclingMode          = 0x20,
        MustDisableVirtualization = 0x40,
        MeasureCaches            = 0x80,
    };

    // Panel.cs:794-809.
    [[nodiscard]] bool get_bool_field(BoolField field) const;
    void set_bool_field(BoolField field, bool value) const;

    // Panel.cs:983-1052 — the LUT rebuild.
    void recompute_z_state() const;

    // Panel.cs:848 — `private const int c_zDefaultValue = 0;`
    static constexpr std::int32_t c_z_default_value = 0;

    // Panel.cs:844-850 fields. `_uiElementCollection` is the S121 owned child
    // list on UIElement (one collection); `_itemContainerGenerator` is the
    // S1501-E handle; the rest are the z-state + the byte store. The two z-state
    // members are MUTABLE because the WPF reads (GetVisualChild ->
    // RecomputeZState, IsZStateDirty) rebuild the cache through a const read.
    ItemContainerGenerator* item_container_generator_ = nullptr;
    mutable BoolField       bool_field_store_          = BoolField{ 0 };
    mutable std::int32_t    z_consonant_               = c_z_default_value;
    // `_zLut` — null (empty) on the monotonic fast path (Panel.cs:1046).
    mutable std::vector<std::size_t> z_lut_;
};

} // namespace vaml
