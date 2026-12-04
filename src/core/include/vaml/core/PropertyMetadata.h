#pragma once
// VAML PropertyMetadata — the per-registered-property metadata bundle.
// S034 (dep:S033). Consumed by the future DependencyProperty::Register (S036).
//
// Mirrors the roadmap's S034 field list exactly:
//   defaultValue            : Value        — applied when no local/inherited value resolves (S039)
//   flags                   : PropertyFlags — recomposes S032's set
//                            (inherits | readonly | bindsTwoWayByDefault)
//   changed cb              : (old, new)   — invoked on a real value change (S035)
//   coerce                  : Value(Value) — returns the coerced value (S035 "coerce applied")
//   validate                : Value(Value) -> bool — true accepted / false rejected (S035, S045)
//
// Design choices (recorded for forward steps):
//   - MUTABLE-AT-BUILD, IMMUTABLE-AFTER. Construction goes through the
//     canonical factory WithDefault(...) (required — there is NO default-
//     constructible empty metadata that could be silently mis-read), then
//     optional move-only builder hooks (with_coerce / with_validate /
//     with_changed) that return a NEW metadata by value. The original is
//     left untouched (return-by-value, &&-qualified to force move semantics).
//   - MOVE-ONLY (copy deleted). The callbacks are std::function under a pimpl;
//     a dependency property's metadata is installed into a registry/dictionary
//     once and never copied, so move-only is both correct and sufficient.
//   - PASSTHROUGH DEFAULT: an absent coerce is the identity, an absent
//     validate always accepts, an absent changed cb is a no-op. This keeps
//     S036's effective-value resolution branch-free for common (callback-less)
//     properties.
//   - TYPE-BOUND: the metadata's property value type is DEFAULT_TYPE =
//     defaultValue.type(). coerce/validate/notifyChanged are keyed to that
//     type: passing a Value whose tag != DEFAULT_TYPE throws vaml::ValueTypeMismatch
//     (the S030 contract) instead of silently operating on the wrong payload —
//     NO-LAZY guard against a callback receiving a wrong-type Value.
//
// S034 adds NO static registration surface. The global static registry
// instance + DependencyProperty::Register landing site is S036's concern
// (recorded, not silent).

#include "vaml/core/PropertyFlags.h"
#include "vaml/core/Value.h" // Value, ValueType, ValueTypeMismatch

#include <functional>
#include <stdexcept>

namespace vaml {

// S1578_2 (D1b-2) — WPF `TypeMetadataCannotChangeAfterUse` analogue
// (PropertyMetadata.cs:551-554). `Merge`/`Seal` operate on a metadata that is
// MUTABLE-AT-BUILD; once SEALED it may no longer be changed. WPF's Merge throws
// this when `Sealed`; VAML matches (throws, not a Debug.Assert — source-exact).
class VAML_CORE_EXPORT MetadataSealed : public std::logic_error
{
public:
    explicit MetadataSealed(const char* what) : std::logic_error(what) {}
};

// Forward declaration (S1504-B): the object-aware callback variants below carry
// the owning DependencyObject (the WPF CoerceValueCallback(DependencyObject,
// object) / PropertyChangedCallback(DependencyObject, args) signatures — DO.cs).
// A pointer to the incomplete type is all the std::function signature needs, so
// PropertyMetadata.h stays free of a DependencyObject.h include (which would be
// circular: DependencyObject.h already includes this header).
class DependencyObject;

class VAML_CORE_EXPORT PropertyMetadata
{
public:
    // Callback signatures (any may be absent = empty std::function).
    using CoerceFunc   = std::function<Value(const Value&)>;        // input -> coerced
    using ValidateFunc = std::function<bool(const Value&)>;         // true accepted / false rejected
    using ChangedFunc  = std::function<void(const Value&, const Value&)>; // (old, new)

    // S1504-B: OBJECT-AWARE (WPF-parity) callback variants. WPF's
    // CoerceValueCallback / PropertyChangedCallback receive the owning
    // DependencyObject `d` (DO.cs:125-134, 2037) — required for a coercion that
    // reads a SIBLING property (e.g. RangeBase.CoerceMaximum reads `d.Minimum`)
    // and a changed-callback that re-coerces (RangeBase.OnMinimumChanged calls
    // `d.CoerceValue(...)`). These are ADDITIVE: the objectless CoerceFunc /
    // ChangedFunc above stay valid (the pre-S1504 engine + its ~15 unit tests
    // keep working); coerce(d,v)/notifyChanged(d,old,new) PREFER the object-aware
    // callback when present and fall back to the objectless one otherwise.
    using ObjectCoerceFunc  = std::function<Value(DependencyObject*, const Value&)>;
    using ObjectChangedFunc = std::function<void(DependencyObject*, const Value&, const Value&)>;

    // --- Canonical factory (required; no default-constructible metadata) --
    // `defaultValue` both seeds S039's fallback AND fixes the metadata's
    // bound value type (defaultValue.type()). `flags` recomposes S032's
    // set and must agree with the PropertyKey it is registered against (it
    // is a validating carrier, never a competing source of truth).
    [[nodiscard]] static PropertyMetadata WithDefault(Value defaultValue, PropertyFlags flags);

    // --- Move-only builder hooks (&&-qualified: force move, never copy) ---
    // Each returns a NEW metadata with the given callback installed, leaving
    // `this` untouched. No-op-install semantics: passing an empty callback is
    // legal and yields the same passthrough behavior as omitting it.
    [[nodiscard]] PropertyMetadata with_coerce(CoerceFunc) &&;
    [[nodiscard]] PropertyMetadata with_validate(ValidateFunc) &&;
    [[nodiscard]] PropertyMetadata with_changed(ChangedFunc) &&;
    // S1588c — OR `flags` into this metadata's flag set at BUILD time (before
    // Seal/Merge). Used by DependencyProperty::RegisterReadOnly to mark the
    // property ReadOnly without the caller restating every flag (WPF's read-only
    // registration implies ReadOnly; VAML materializes it here). Faithful to the
    // flags being a validating carrier the registrar composes.
    [[nodiscard]] PropertyMetadata with_added_flags(PropertyFlags flags) &&;
    // S1504-B: object-aware builder hooks (WPF-parity d-carrying callbacks).
    [[nodiscard]] PropertyMetadata with_object_coerce(ObjectCoerceFunc) &&;
    [[nodiscard]] PropertyMetadata with_object_changed(ObjectChangedFunc) &&;

    // S1578_2 (D1b-2) — declare this metadata as carrying NO explicit default:
    // the type is still fixed by `defaultValue()` (the value acts as a type
    // carrier), but on `Merge` the base metadata's default is INHERITED
    // (WPF PropertyMetadata.Merge:559-561 — `if (!IsModified(DefaultValueModifiedID))
    // _defaultValue = baseMetadata.DefaultValue`). This lets a callback-only
    // override inherit the declarer's default instead of being forced to restate
    // it. Faithful to WPF's "override with no default → inherit base default".
    [[nodiscard]] PropertyMetadata without_default() &&;

    // S1578_2 (D1b-2) — WPF `InvokeMerge` / `Seal` (DependencyProperty.cs:550-597,
    // :637-643). `Merge(base)` folds the base (declarer/nearest-ancestor) metadata
    // into THIS override: default inherit-if-unmodified (WPF :559-561); the
    // PropertyChanged callbacks are COMBINED base-first-then-override (WPF
    // :564-585, multi-cast — NOT inherit-if-empty); Coerce/Validate/freeze-style
    // callbacks are inherit-if-empty (WPF :589-597); and the framework flags are
    // inherited (WPF FrameworkPropertyMetadata.Merge:343-353 — an override that
    // did not set a flag adopts the base's; modeled as a per-arm union because a
    // flag can only be ADDED, never cleared, by an override). Throws MetadataSealed
    // if THIS metadata is already sealed (WPF :551-554). `Seal()` marks it
    // immutable (idempotent). Both throw ValueTypeMismatch when tags disagree.
    void Merge(const PropertyMetadata& baseMetadata);
    void Seal();

    // --- Accessors (immutable) ------------------------------------------
    [[nodiscard]] const Value& defaultValue() const noexcept;
    [[nodiscard]] PropertyFlags flags() const noexcept;
    [[nodiscard]] ValueType boundType() const noexcept; // alias of defaultValue().type()
    [[nodiscard]] bool is_sealed() const noexcept;
    [[nodiscard]] bool is_default_modified() const noexcept;
    [[nodiscard]] bool has_coerce() const noexcept;
    [[nodiscard]] bool has_validate() const noexcept;
    [[nodiscard]] bool has_changed() const noexcept;
    [[nodiscard]] bool has_object_coerce() const noexcept;
    [[nodiscard]] bool has_object_changed() const noexcept;

    // --- Behavior (defined below; all throw ValueTypeMismatch on wrong tag) --
    // coerce(v): invokes the stored coerce if present, else returns v unchanged.
    [[nodiscard]] Value coerce(const Value& v) const;
    // validate(v): true when the stored validate accepts; true when absent.
    [[nodiscard]] bool validate(const Value& v) const;
    // notifyChanged(old, new): invokes the changed cb if present, else no-op.
    void notifyChanged(const Value& oldValue, const Value& newValue) const;

    // S1504-B object-aware overloads (WPF-parity). coerce(d, v) PREFERS the
    // object-aware callback (ObjectCoerceFunc), falling back to the objectless
    // coerce(v); notifyChanged(d, old, new) likewise prefers ObjectChangedFunc.
    [[nodiscard]] Value coerce(DependencyObject* d, const Value& v) const;
    void notifyChanged(DependencyObject* d, const Value& oldValue, const Value& newValue) const;

    // --- Move-only (private ctor used by the factories; copy deleted) --------
    PropertyMetadata(PropertyMetadata&&) noexcept;
    PropertyMetadata& operator=(PropertyMetadata&&) noexcept;
    PropertyMetadata(const PropertyMetadata&) = delete;
    PropertyMetadata& operator=(const PropertyMetadata&) = delete;
    ~PropertyMetadata();

private:
    // S146 (refactor gate): the pimpl is COLLAPSED — the callbacks + default +
    // flags are now plain by-value members (no Impl heap node, no impl_->
    // trampoline, no per-object heap hop). The ctor below is used by the
    // factories (WithDefault + the &&-builder hooks); copy is deleted so the
    // metadata stays move-only (the callbacks are std::function members).
    PropertyMetadata(Value defaultValue, PropertyFlags flags);

    void ensureTag(ValueType actual) const; // callback keyed to defaultValue_.type()

    Value            defaultValue_;
    PropertyFlags    flags_        = PropertyFlags::None;
    CoerceFunc       coerce_;
    ValidateFunc     validate_;
    ChangedFunc      changed_;
    ObjectCoerceFunc  object_coerce_;   // S1504-B (WPF d-carrying coerce)
    ObjectChangedFunc object_changed_;  // S1504-B (WPF d-carrying changed)
    bool              sealed_         = false; // S1578_2: WPF Sealed — immutable once true
    bool              defaultModified_ = true;  // S1578_2: false => inherit base default on Merge
};

} // namespace vaml
