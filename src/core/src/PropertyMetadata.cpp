// S034 — PropertyMetadata out-of-line definitions. The three callables are
// std::function under a pimpl (Impl) so the public header never exposes the
// ABI of std::function and the metadata stays move-only by deleting copy at
// the public boundary.
//
// S146 (refactor gate) — the pimpl is COLLAPSED: the three callables + default
// + flags are now plain by-value members of PropertyMetadata (see
// PropertyMetadata.h). No Impl heap node, no impl_-> trampoline, no per-object
// heap hop; the metadata stays move-only (copy deleted at the public boundary).

#include "vaml/core/PropertyMetadata.h"

#include <utility>

namespace vaml {

VAML_CORE_EXPORT
PropertyMetadata PropertyMetadata::WithDefault(Value defaultValue, PropertyFlags flags)
{
    return PropertyMetadata(std::move(defaultValue), flags);
}

VAML_CORE_EXPORT
PropertyMetadata PropertyMetadata::with_added_flags(PropertyFlags added) &&
{
    PropertyMetadata out(std::move(defaultValue_), flags_ | added);
    out.coerce_    = std::move(coerce_);
    out.validate_  = std::move(validate_);
    out.changed_   = std::move(changed_);
    out.object_coerce_  = std::move(object_coerce_);
    out.object_changed_ = std::move(object_changed_);
    out.sealed_          = sealed_;          // S1578_2: carry seal state
    out.defaultModified_ = defaultModified_; // S1578_2: carry default-modified state
    return out;
}

VAML_CORE_EXPORT
PropertyMetadata PropertyMetadata::with_coerce(CoerceFunc f) &&
{
    coerce_ = std::move(f);
    // Return a NEW metadata carrying ALL accumulated state (default, flags, and
    // any callbacks previously installed via an earlier builder hook).
    PropertyMetadata out(std::move(defaultValue_), flags_);
    out.coerce_    = std::move(coerce_);
    out.validate_  = std::move(validate_);
    out.changed_   = std::move(changed_);
    out.object_coerce_  = std::move(object_coerce_);
    out.object_changed_ = std::move(object_changed_);
    out.sealed_          = sealed_;          // S1578_2: carry seal state
    out.defaultModified_ = defaultModified_; // S1578_2: carry default-modified state
    return out;
}

VAML_CORE_EXPORT
PropertyMetadata PropertyMetadata::with_validate(ValidateFunc f) &&
{
    validate_ = std::move(f);
    PropertyMetadata out(std::move(defaultValue_), flags_);
    out.coerce_    = std::move(coerce_);
    out.validate_  = std::move(validate_);
    out.changed_   = std::move(changed_);
    out.object_coerce_  = std::move(object_coerce_);
    out.object_changed_ = std::move(object_changed_);
    out.sealed_          = sealed_;          // S1578_2: carry seal state
    out.defaultModified_ = defaultModified_; // S1578_2: carry default-modified state
    return out;
}

VAML_CORE_EXPORT
PropertyMetadata PropertyMetadata::with_changed(ChangedFunc f) &&
{
    changed_ = std::move(f);
    PropertyMetadata out(std::move(defaultValue_), flags_);
    out.coerce_    = std::move(coerce_);
    out.validate_  = std::move(validate_);
    out.changed_   = std::move(changed_);
    out.object_coerce_  = std::move(object_coerce_);
    out.object_changed_ = std::move(object_changed_);
    out.sealed_          = sealed_;          // S1578_2: carry seal state
    out.defaultModified_ = defaultModified_; // S1578_2: carry default-modified state
    return out;
}

VAML_CORE_EXPORT
PropertyMetadata PropertyMetadata::with_object_coerce(ObjectCoerceFunc f) &&
{
    object_coerce_ = std::move(f);
    PropertyMetadata out(std::move(defaultValue_), flags_);
    out.coerce_    = std::move(coerce_);
    out.validate_  = std::move(validate_);
    out.changed_   = std::move(changed_);
    out.object_coerce_  = std::move(object_coerce_);
    out.object_changed_ = std::move(object_changed_);
    out.sealed_          = sealed_;          // S1578_2: carry seal state
    out.defaultModified_ = defaultModified_; // S1578_2: carry default-modified state
    return out;
}

VAML_CORE_EXPORT
PropertyMetadata PropertyMetadata::with_object_changed(ObjectChangedFunc f) &&
{
    object_changed_ = std::move(f);
    PropertyMetadata out(std::move(defaultValue_), flags_);
    out.coerce_    = std::move(coerce_);
    out.validate_  = std::move(validate_);
    out.changed_   = std::move(changed_);
    out.object_coerce_  = std::move(object_coerce_);
    out.object_changed_ = std::move(object_changed_);
    out.sealed_          = sealed_;          // S1578_2: carry seal state
    out.defaultModified_ = defaultModified_; // S1578_2: carry default-modified state
    return out;
}

VAML_CORE_EXPORT
const Value& PropertyMetadata::defaultValue() const noexcept { return defaultValue_; }

VAML_CORE_EXPORT
PropertyFlags PropertyMetadata::flags() const noexcept { return flags_; }

VAML_CORE_EXPORT
ValueType PropertyMetadata::boundType() const noexcept { return defaultValue_.type(); }

VAML_CORE_EXPORT
bool PropertyMetadata::has_coerce() const noexcept { return static_cast<bool>(coerce_); }

VAML_CORE_EXPORT
bool PropertyMetadata::has_validate() const noexcept { return static_cast<bool>(validate_); }

VAML_CORE_EXPORT
bool PropertyMetadata::has_changed() const noexcept { return static_cast<bool>(changed_); }

VAML_CORE_EXPORT
bool PropertyMetadata::has_object_coerce() const noexcept { return static_cast<bool>(object_coerce_); }

VAML_CORE_EXPORT
bool PropertyMetadata::has_object_changed() const noexcept { return static_cast<bool>(object_changed_); }

// S1578_2 (D1b-2) — seal / default-modified accessors.
VAML_CORE_EXPORT
bool PropertyMetadata::is_sealed() const noexcept { return sealed_; }

VAML_CORE_EXPORT
bool PropertyMetadata::is_default_modified() const noexcept { return defaultModified_; }

VAML_CORE_EXPORT
PropertyMetadata PropertyMetadata::without_default() &&
{
    PropertyMetadata out(std::move(defaultValue_), flags_);
    out.coerce_    = std::move(coerce_);
    out.validate_  = std::move(validate_);
    out.changed_   = std::move(changed_);
    out.object_coerce_  = std::move(object_coerce_);
    out.object_changed_ = std::move(object_changed_);
    out.sealed_          = sealed_;
    out.defaultModified_ = false; // S1578_2: inherit the base default on Merge
    return out;
}

// S1578_2 (D1b-2) — WPF PropertyMetadata.Seal (PropertyMetadata.cs:637-643).
// Idempotent: sets the immutable bit (no throw — WPF's Seal does not throw on a
// re-seal; only MERGE rejects an already-sealed metadata, :551-554).
VAML_CORE_EXPORT
void PropertyMetadata::Seal()
{
    sealed_ = true;
}

// S1578_2 (D1b-2) — WPF PropertyMetadata.Merge / InvokeMerge
// (PropertyMetadata.cs:547-597) + FrameworkPropertyMetadata.Merge flag
// inheritance (FrameworkPropertyMetadata.cs:343-353), faithfully:
//   * sealed => throw MetadataSealed (WPF :551-554 — THROWS, not a Debug.Assert).
//   * default inherit-if-unmodified (WPF :559-561).
//   * PropertyChangedCallback COMBINED base-first-then-override (WPF :564-585):
//     if base has a changed cb, this override's cb runs AFTER it — the base
//     handler is NOT dropped when the override supplies its own.
//   * CoerceValue / validate (VAML-only) inherit-if-empty (WPF :589-597 "not
//     combined"): an override's own takes precedence only when it has one.
//   * framework flags inherited per-arm (WPF FrameworkPropertyMetadata.Merge
//     :343-353): a flag the override did not set is adopted from base (a flag can
//     only be ADDED by an override, never cleared — so a set-union is exact).
VAML_CORE_EXPORT
void PropertyMetadata::Merge(const PropertyMetadata& baseMetadata)
{
    if (sealed_)
    {
        throw MetadataSealed("PropertyMetadata::Merge: cannot change a metadata after it has been used (sealed)");
    }
    if (baseMetadata.boundType() != boundType())
    {
        throw ValueTypeMismatch("PropertyMetadata::Merge: base metadata value type does not match this override");
    }

    // Default: inherit the base default when this override carries none.
    if (!defaultModified_)
    {
        defaultValue_    = baseMetadata.defaultValue_;
        defaultModified_ = true;
    }

    // PropertyChangedCallback: COMBINE (base first, then this) — WPF :564-585.
    if (!changed_)
    {
        changed_ = baseMetadata.changed_;
    }
    else if (baseMetadata.changed_)
    {
        ChangedFunc baseCb = baseMetadata.changed_;
        ChangedFunc thisCb = std::move(changed_);
        changed_ = [baseCb, thisCb](const Value& o, const Value& n)
        {
            baseCb(o, n);
            thisCb(o, n);
        };
    }
    if (!object_changed_)
    {
        object_changed_ = baseMetadata.object_changed_;
    }
    else if (baseMetadata.object_changed_)
    {
        ObjectChangedFunc baseCb = baseMetadata.object_changed_;
        ObjectChangedFunc thisCb = std::move(object_changed_);
        object_changed_ = [baseCb, thisCb](DependencyObject* d, const Value& o, const Value& n)
        {
            baseCb(d, o, n);
            thisCb(d, o, n);
        };
    }

    // Coerce / validate: inherit-if-empty (WPF :589-597 "not combined").
    if (!coerce_)        { coerce_        = baseMetadata.coerce_; }
    if (!validate_)      { validate_      = baseMetadata.validate_; }
    if (!object_coerce_) { object_coerce_ = baseMetadata.object_coerce_; }

    // Framework flags: per-arm inherit (WPF FrameworkPropertyMetadata.Merge :343-353).
    // A flag can only be added by an override (never cleared) => set-union is exact.
    flags_ = flags_ | baseMetadata.flags_;
}

VAML_CORE_EXPORT
Value PropertyMetadata::coerce(const Value& v) const
{
    ensureTag(v.type());
    if (coerce_)
    {
        return coerce_(v);
    }
    return v;
}

VAML_CORE_EXPORT
bool PropertyMetadata::validate(const Value& v) const
{
    ensureTag(v.type());
    if (validate_)
    {
        return validate_(v);
    }
    return true;
}

VAML_CORE_EXPORT
void PropertyMetadata::notifyChanged(const Value& oldValue, const Value& newValue) const
{
    ensureTag(oldValue.type());
    ensureTag(newValue.type());
    if (changed_)
    {
        changed_(oldValue, newValue);
    }
}

// S1504-B — object-aware (WPF-parity) overloads. Prefer the d-carrying callback
// when present (RangeBase.CoerceMaximum reads `d.Minimum`; OnMinimumChanged calls
// `d.CoerceValue(...)`); otherwise fall back to the objectless callback (the
// pre-S1504 engine path stays byte-for-byte identical for every other property).
VAML_CORE_EXPORT
Value PropertyMetadata::coerce(DependencyObject* d, const Value& v) const
{
    ensureTag(v.type());
    if (object_coerce_)
    {
        return object_coerce_(d, v);
    }
    if (coerce_)
    {
        return coerce_(v);
    }
    return v;
}

VAML_CORE_EXPORT
void PropertyMetadata::notifyChanged(DependencyObject* d, const Value& oldValue, const Value& newValue) const
{
    ensureTag(oldValue.type());
    ensureTag(newValue.type());
    if (object_changed_)
    {
        object_changed_(d, oldValue, newValue);
        return;
    }
    if (changed_)
    {
        changed_(oldValue, newValue);
    }
}

VAML_CORE_EXPORT
PropertyMetadata::PropertyMetadata(PropertyMetadata&&) noexcept = default;

VAML_CORE_EXPORT
PropertyMetadata& PropertyMetadata::operator=(PropertyMetadata&&) noexcept = default;

VAML_CORE_EXPORT
PropertyMetadata::~PropertyMetadata() = default;

VAML_CORE_EXPORT
PropertyMetadata::PropertyMetadata(Value defaultValue, PropertyFlags flags)
    : defaultValue_(std::move(defaultValue))
    , flags_(flags)
{
}

// Self-check helper: the callback is keyed to defaultValue_.type().
VAML_CORE_EXPORT
void PropertyMetadata::ensureTag(ValueType actual) const
{
    if (actual != defaultValue_.type())
    {
        throw ValueTypeMismatch("PropertyMetadata: value tag does not match the property's bound value type");
    }
}

} // namespace vaml
