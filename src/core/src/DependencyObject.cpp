// S036 + S037 (corrected by S811) — DependencyObject out-of-line definitions.
// S036 (dep:S035): implements the S035 apply pipeline verbatim in Set():
//   coerce -> validate(on the coerced value) -> fire changed cb ONLY on a
//   real change -> store.
// S037 (dep:S036_5, corrected by S811): adds wrong-thread access THROWING — a
//   Set()/Get() from a NON-affine thread THROWS WrongThreadException (mirror
//   WPF DependencyObject.VerifyAccess, DO.cs:161/412/...). S811 RETRACTS S037's
//   original write-QUEUING (queued-not-applied + ProcessPendingChanges drain +
//   SetResult::QUEUED) and S041's fabricated change-notification pipeline
//   (per-object subscriber registry, ProcessNotificationQueue, descendant-push
//   Inherits postbox, ChangeQueue/ChangeProcessor/ChangeRecorder). There is NO
//   per-object multi-subscriber list in WPF (DO.cs:1704/1732/2039).
//
// S811 introduces the expression-as-value write-back seam (WPF Expression,
// DO.cs:705-708): a bound target DP holds one live expression; a Set() on the
// affinity thread is routed through `expr->SetValue(...)` for the two-way
// write-back BEFORE the plain store.
//
// S142 (dep:S141): the pimpl is COLLAPSED. The per-object store + all inline
// state live directly in the object's allocation as ONE block-resident unit
// (pimpl removed, not preserved; ADR-003 revised + ADR-019). The store is
// inline-started (PD slots_[kInline]) and heap-grown on demand (append-only
// overflow once count_ exceeds kInline) — no per-object heap hop, no ~100%-
// of-access `impl_->` trampoline. Single PD type (no common/root). Behavior is
// unchanged (the whole S030-S141 suite must stay green).

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DefaultValueFactory.h"

#include "ObjectPool.h"                  // S145: the thread-local object block pool

#include "vaml/core/DependencyProperty.h" // global descriptor for S039 inheritance
#include "vaml/core/DependencyPropertyKey.h" // S1588c: VerifyReadOnlyKey (keyed Set)
#include "vaml/core/PropertyCodec.h"      // S1582-4b: the ONE cold text edge (diagnostic_*)
#include "vaml/core/DependencyPropertyExpression.h" // S811: the expression-as-value interface
#include "vaml/core/Intern.h"            // S140: affinity-thread interned name keys (string_view)

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <new>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vaml {

// S810_1 helper: render a refused Value to a readable one-line diagnostic for
// InvalidPropertyValueException::value(). Renders the primitive payloads that
// the validate funcs actually inspect; anything else falls back to the tag name
// (never a crash, never a half-formed string).
namespace {
std::string render_value_for_diagnostic(const Value& v)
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

// ---------------------------------------------------------------------------
// S145 — class-scoped allocation: the object-pool funnel.
//
// Every DependencyObject / derived element is doled from (and recycled back to)
// the thread-local ObjectPool. A size that fits a slot carries the object + its
// inline S142 store with no per-object heap hop; an oversized request falls back
// to the process heap and operator delete forwards it back there via the pool's
// contains() check. Never delete during the thread's life (opt-in
// object_pool_master_destroy_all). ADR-018: zero locks — thread-local, lockless
// by construction.
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
void* DependencyObject::operator new(std::size_t size)
{
    return vaml::detail::object_pool_allocate(size);
}

VAML_CORE_EXPORT
void DependencyObject::operator delete(void* p) noexcept
{
    vaml::detail::object_pool_deallocate(p);
}

VAML_CORE_EXPORT
void DependencyObject::operator delete(void* p, std::size_t) noexcept
{
    vaml::detail::object_pool_deallocate(p);
}

// -- S142 Store: block-resident, inline-started, heap-grown on demand. --------
// The PD array is the single block-resident unit; only the overflow array is a
// separate heap allocation, and only once count_ exceeds kInline (append-only,
// never shrunk). Lookup is a linear scan (inlined in the header) by interned
// name — cache-friendly, deterministic (insertion) order.
//
// OWNERSHIP (S142 single PD): each live PD owns at most a `owned`
// PropertyMetadata* (object-scoped) and a `stableKey` PropertyKey* (stable heap
// key node); `borrowed` is a NON-OWNING pointer to a process-lifetime global. So
// destruction / overwrite must release exactly the two OWNED heap nodes, never
// the borrowed pointer. PDs are trivially copyable, so array growth/relocation
// copies raw pointers (ownership transfers only via the destructor/release).

void DependencyObject::Store::release_slot(PD& pd) noexcept
{
    delete pd.owned;
    pd.owned = nullptr;
    delete pd.stableKey;
    pd.stableKey = nullptr;
}

// S1574 — the inline slot probe: ONE vector compare over the kInline u32 keys
// (sentinel-padded with PropertyId::kInvalid in the ctor), then a bit-scan for
// the FIRST set match. Three lanes, all behaviourally identical:
//   * AVX2   : _mm256_cmpeq_epi32 + _mm256_movemask_ps + a count-trailing-zeros;
//   * SSE2   : two _mm_cmpeq_epi32 (the x86-64 baseline — MSVC x64 always has
//              it, and no /arch:AVX2 is required, so portability is preserved);
//   * scalar : a plain scan (non-x86 builds).
// The padding is what makes the wide compare legal with count_ < kInline: a slot
// beyond count_ holds kInvalid, which can never equal a live id.
#if defined(__AVX2__)
#define VAML_STORE_PROBE_AVX2 1
#include <immintrin.h>
#elif defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#define VAML_STORE_PROBE_SSE2 1
#include <emmintrin.h>
#endif

std::size_t DependencyObject::Store::inline_index(std::uint32_t key) const noexcept
{
#if defined(VAML_STORE_PROBE_AVX2)
    const __m256i keys =
        _mm256_loadu_si256(reinterpret_cast<const __m256i*>(&inlineKeys_[0]));
    const __m256i needle = _mm256_set1_epi32(static_cast<int>(key));
    const __m256i eq = _mm256_cmpeq_epi32(keys, needle);
    const unsigned mask =
        static_cast<unsigned>(_mm256_movemask_ps(_mm256_castsi256_ps(eq)));
    if (mask == 0u)
    {
        return npos;
    }
    return static_cast<std::size_t>(__builtin_ctz(mask));
#elif defined(VAML_STORE_PROBE_SSE2)
    const __m128i needle = _mm_set1_epi32(static_cast<int>(key));
    const __m128i lo =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(&inlineKeys_[0]));
    const __m128i hi =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(&inlineKeys_[4]));
    const unsigned maskLo = static_cast<unsigned>(
        _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(lo, needle))));
    const unsigned maskHi = static_cast<unsigned>(
        _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(hi, needle))));
    const unsigned mask = maskLo | (maskHi << 4);
    if (mask == 0u)
    {
        return npos;
    }
#if defined(_MSC_VER)
    unsigned long first = 0;
    _BitScanForward(&first, mask);
    return static_cast<std::size_t>(first);
#else
    return static_cast<std::size_t>(__builtin_ctz(mask));
#endif
#else
    for (std::size_t i = 0; i < kInline; ++i)
    {
        if (inlineKeys_[i] == key)
        {
            return i;
        }
    }
    return npos;
#endif
}

DependencyObject::Store::Store() noexcept
{
    // SENTINEL PADDING: every inline key starts at PropertyId::kInvalid, so the
    // wide compare over all kInline keys is correct for any count_ (see
    // inline_index). This is the wall that makes the SIMD probe legal.
    for (std::size_t i = 0; i < kInline; ++i)
    {
        inlineKeys_[i] = PropertyId::kInvalid;
        slots_[i].key = PropertyId::kInvalid;
    }
}

DependencyObject::Store::~Store()
{
    // Release every live PD's OWNED heap nodes, then the overflow POD array.
    for (std::size_t i = 0; i < count_; ++i)
    {
        PD& pd = (i < kInline) ? slots_[i] : overflow_[i - kInline];
        release_slot(pd);
    }
    std::free(overflow_);
    overflow_ = nullptr;
}

DependencyObject::Store::Store(Store&& other) noexcept
    : count_(other.count_),
      overflow_(other.overflow_),
      overflowCap_(other.overflowCap_)
{
    // Transfer the inline slots by copy (PD is trivially copyable: the pointers
    // to the OWNED heap nodes + the borrowed pointer + the interned view + the
    // Value move cleanly). Only the INLINE portion (min(count_,kInline)) lives
    // in other.slots_; the overflow entries already come along via the moved
    // overflow_ pointer — copying past kInline would over-read the inline array.
    // Ownership of the owned nodes transfers to THIS store; the source is
    // cleared so it releases nothing on destruction.
    const std::size_t inlineN = (count_ < kInline) ? count_ : kInline;
    for (std::size_t i = 0; i < inlineN; ++i)
    {
        slots_[i] = other.slots_[i];
        other.slots_[i] = PD{};
        inlineKeys_[i] = other.inlineKeys_[i];
        other.inlineKeys_[i] = PropertyId::kInvalid;
    }
    other.count_ = 0;
    other.overflow_ = nullptr;
    other.overflowCap_ = 0;
}

DependencyObject::Store& DependencyObject::Store::operator=(Store&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    // Release THIS store's existing OWNED nodes (destination is being replaced),
    // including any inline slots it already held, then the overflow array.
    for (std::size_t i = 0; i < count_; ++i)
    {
        PD& pd = (i < kInline) ? slots_[i] : overflow_[i - kInline];
        release_slot(pd);
    }
    std::free(overflow_);

    count_ = other.count_;
    overflow_ = other.overflow_;
    overflowCap_ = other.overflowCap_;
    const std::size_t inlineN = (count_ < kInline) ? count_ : kInline;
    for (std::size_t i = 0; i < inlineN; ++i)
    {
        slots_[i] = other.slots_[i];
        other.slots_[i] = PD{};
        inlineKeys_[i] = other.inlineKeys_[i];
        other.inlineKeys_[i] = PropertyId::kInvalid;
    }
    other.count_ = 0;
    other.overflow_ = nullptr;
    other.overflowCap_ = 0;
    return *this;
}

DependencyObject::PD* DependencyObject::Store::emplace(PD pd)
{
    if (count_ < kInline)
    {
        PD& slot = slots_[count_];
        // S1574: keep the contiguous SIMD probe array in lock-step with the slot.
        inlineKeys_[count_] = pd.key;
        slot = std::move(pd);
        ++count_;
        return &slot;
    }

    // Overflow path: grow the append-only array (never shrink). PDs are
    // trivially movable, so we reallocate + copy the existing overflow, then
    // append the new entry.
    //
    // BUGFIX (S500; pre-existing S142 defect surfaced by the DataTemplate
    // S500 clone crossing the kInline=8 threshold): `fresh` is allocated with
    // std::malloc, so its PD slots are RAW, UNCONSTRUCTED memory. Assigning
    // into them (fresh[i] = overflow_[i], and slot = std::move(pd)) invokes
    // PD::operator= -> Value::operator= on an UNINITIALIZED destination Value —
    // which, for a String, reads the garbage type_/length and calls
    // ~basic_string on a corrupt length field (the observed
    // `free(): invalid pointer` on "prop_6" in the full clang suite).
    // The fix: PLACEMENT-NEW construct each destination PD (and its Value) in
    // the raw buffer BEFORE assignment, so the move/copy-assignment targets a
    // fully-initialized object that releases nothing.
    const std::size_t newCap = (overflowCap_ == 0) ? 8 : overflowCap_ * 2;
    PD* fresh = static_cast<PD*>(std::malloc(newCap * sizeof(PD)));
    for (std::size_t i = 0; i < count_ - kInline; ++i)
    {
        // Construct the destination PD (raw buffer) in place, THEN copy-assign
        // the source into it (Value::operator= now has a valid, empty target).
        new (fresh + i) PD(overflow_[i]);
    }
    std::free(overflow_);
    overflow_ = fresh;
    overflowCap_ = newCap;
    // Construct the new appended slot (raw buffer), then move-assign the new
    // entry into the now-valid object.
    new (overflow_ + (count_ - kInline)) PD();
    PD& slot = overflow_[count_ - kInline];
    slot = std::move(pd);
    ++count_;
    return &slot;
}

// S037: a wrong-thread write from a non-affine thread — the OWNED property name
// (survives the registering PropertyKey) + the already COERCED+VALUE-validated
// value. Coerce/validate run at queue time; the drain replays accepted values.

VAML_CORE_EXPORT
DependencyObject::DependencyObject() = default;

VAML_CORE_EXPORT
DependencyObject::~DependencyObject()
{
    // S245: fire the destruction-lifecycle notification FIRST — before any
    // member teardown disposes the store/subs — so an observer (e.g. a binding
    // expression's "detach on element destroy" wire) can still read the
    // object's own value store during the notification. Copy-before-invoke
    // (a handler that (un)subscribes mid-fire is safe). The handler vector is
    // intentionally copied OUT of the moving-to-destruction object; the members
    // are torn down after.
    fire_destroyed();
    // Members (store_, destroyed_, expressions_, ...) are disposed here by the
    // implicit member destructors. The expressions_ map holds NON-OWNING
    // pointers to live expressions (the BindingExpression owns itself; it
    // detaches via add_destroyed/Detach) — no deletion here.
}

// S142 + S811 move: the pimpl is collapsed and the fabricated notification
// surface (subs_, inheritance_scope_, queue_) is removed by S811, so the custom
// move moves only the real members (store, affinity, parent, destroyed list,
// and the S811 expression store). The moved-from object is left in a
// valid-but-unspecified state (empty store, no parent, empty expressions),
// matching the pre-S142 moved-from semantics.
VAML_CORE_EXPORT
DependencyObject::DependencyObject(DependencyObject&& other) noexcept
    : store_(std::move(other.store_)),
      affinity_(other.affinity_),
      parent_(other.parent_),
      destroyed_(std::move(other.destroyed_)),
      next_destroyed_token_(other.next_destroyed_token_),
      expressions_(std::move(other.expressions_))
{
    other.parent_ = nullptr;
    other.destroyed_.clear();
    other.next_destroyed_token_ = 1;
    other.expressions_.clear();
}

VAML_CORE_EXPORT
DependencyObject& DependencyObject::operator=(DependencyObject&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    store_ = std::move(other.store_);
    affinity_ = other.affinity_;
    parent_ = other.parent_;
    destroyed_ = std::move(other.destroyed_);
    next_destroyed_token_ = other.next_destroyed_token_;
    expressions_ = std::move(other.expressions_);
    other.parent_ = nullptr;
    other.destroyed_.clear();
    other.next_destroyed_token_ = 1;
    other.expressions_.clear();
    return *this;
}

VAML_CORE_EXPORT
const PropertyKey& DependencyObject::register_property(PropertyKey key, PropertyMetadata metadata)
{
    // Type coherence: never register a key/metadata pair that disagree on the
    // bound value type (NO-LAZY guard). This is the WPF
    // `DefaultValuePropertyTypeMismatch` analogue (DependencyProperty.cs:376-434) —
    // a key type != metadata bound type (== defaultValue().type()) refuses.
    if (key.type() != metadata.boundType())
    {
        throw ValueTypeMismatch("DependencyObject::register_property: key.type() does not match metadata's bound value type");
    }

    // The canonical interned name + owner (composite store key, S802) NEXT —
    // The numeric identity of the key (resolved at construction through the cold
    // seam) is the store key (S1574) — no string, no interning, no content
    // compare. The owner comes from the key's OWNER-TYPE identity (the declaring
    // type), exactly WPF's (name, ownerType) pair, encoded in the id.
    const std::uint32_t keyId = key.id().raw();

    // S802: duplicate-detection is by identity. A same-name/different-owner key
    // is a DISTINCT property (coexistence) and registers a new entry; only a
    // same-id re-register throws (never overwrite).
    if (store_.find(keyId) != nullptr)
    {
        throw PropertyAlreadyRegistered(
            "DependencyObject::register_property: a property with this (name, owner) pair is already registered");
    }

    // S810_2 — REGISTRATION-TIME DEFAULT VALIDATION (the WPF
    // `ValidateDefaultValueCommon` / `DefaultValueInvalid` analogue). The
    // metadata `ValidateFunc` is run against the DEFAULT here, AFTER the
    // duplicate-pair check above (WPF `RegisterCommon` throws on an existing
    // name/owner before validating defaults) and BEFORE the owned-metadata/
    // stableKey heap nodes + `store_.emplace(...)` — so a false result throws
    // ATOMICALLY (no entry installed, nothing allocated, no partial state).
    // Mirrors WPF throwing ArgumentException(DefaultValueInvalid) from
    // ValidateDefaultValueCommon (DependencyProperty.cs:376-434) when
    // validateValueCallback(defaultValue) returns false. Reuses the S810_1
    // InvalidPropertyValueException (std::invalid_argument -> WPF
    // ArgumentException lineage), naming the property in canonical
    // `owner.name` form + the offending default.
    if (!metadata.validate(metadata.defaultValue()))
    {
        // S1582-4b: the canonical `owner.name` text comes from the codec's cold
        // edge (the ONE text composition) — the key owns no string.
        const std::string dotted =
            codec::diagnostic_owner(key.id()) + "." + codec::diagnostic_name(key.id());
        throw InvalidPropertyValueException(
            "DependencyObject::register_property: default value for property " + dotted +
                " failed its ValidateFunc at registration (DefaultValueInvalid)",
            dotted,
            render_value_for_diagnostic(metadata.defaultValue()));
    }

    // The OWNED metadata bundle lives in its own heap node (move-only,
    // never copied — S043), addressed by pointer so store growth/relocation
    // never invalidates it.
    PropertyMetadata* owned = new PropertyMetadata(std::move(metadata));

    // The stable KEY node holds the owned PropertyKey copy. register_property
    // returns `const PropertyKey&` valid for the object's lifetime; keeping the
    // key in a SEPARATE stable heap node (not a relocating PD slot) guarantees
    // the returned reference survives store overflow-growth (S142 §3).
    PropertyKey* stableKey = new PropertyKey(std::move(key));

    PD* entry = store_.emplace(PD{
        keyId,
        Value::Null(),
        owned,
        nullptr, // borrowed
        stableKey,
    });

    return *entry->stableKey;
}

VAML_CORE_EXPORT
Value DependencyObject::Get(PropertyId id) const
{
    return GetEffectiveValue(id);
}

VAML_CORE_EXPORT
bool DependencyObject::has_local_value(PropertyId id) const noexcept
{
    // S802/S803: composite (name, owner) resolution — the id always carries its
    // owner (WPF: no name-only DP lookup); a same-name/different-owner pair is
    // a distinct property. resolve_entry is strict-pair.
    const PD* entry = resolve_entry(id);
    if (entry == nullptr)
    {
        return false; // absent / no local override for an unattached read
    }
    // A local override is stored as a non-Null local in the object's OWN store.
    // (An inherited value never lands here — it resolves through the parent
    // chain, not the object's store; a Null-valued local is genuinely a local,
    // but DependencyObject stores absent == Null, so a present non-Null entry
    // flags a real authored/Set local override.)
    return !entry->local.isNull();
}

VAML_CORE_EXPORT
OwnerID DependencyObject::owner_type_id() const noexcept
{
    // S1580_4 (dep:S1579) — the runtime dependency-object-type key for
    // DependencyProperty::GetMetadata(forType). The base DependencyObject is the
    // ROOT: PARENT_OF_ROOT (PropertyId.h:102 / OwnerIds.h:162). GetMetadata of an
    // unknown/root owner returns the declarer `metadata_`, so this is exactly the
    // pre-S1580 `&globalDp->metadata()` behaviour — Increment A is behaviour-
    // preserving by construction. Derived element classes override this to report
    // their manifest owner (VAML_OWNER_TYPE); S1580 Increment B then relies on it.
    return OwnerID{PARENT_OF_ROOT};
}

VAML_CORE_EXPORT
Value DependencyObject::GetEffectiveValue(PropertyId id) const
{
    // S811: a non-affine Get THROWS (WPF DependencyObject.GetValue calls
    // this.VerifyAccess(), DO.cs:161). There is no cross-thread read queue; a
    // wrong-thread read is refused with a clear error (VERIFY the affinity
    // marker against the current thread before touching the store).
    if (affinity_ != std::this_thread::get_id())
    {
        throw WrongThreadException("DependencyObject::GetEffectiveValue: cannot read from a thread other than the object's affinity thread");
    }

    // S802/S803: the per-object store resolves on the composite (name, owner)
    // pair — the id always carries its owner (WPF: no name-only DP lookup).
    const PD* entry = resolve_entry(id);
    const bool inStore = (entry != nullptr);

    // The property's metadata provider + this object's local override.
    //
    // Three cases (S043 — attached-aware global resolution):
    //   1. in the local store: use the stored entry's metadata (owned ODR or
    //      a previously materialized borrowed attached entry) + its local.
    //   2. NOT in the store but globally registered: an ATTACHED property the
    //      object has not locally registered OR a purely-global descriptor.
    //      Resolve with the GLOBAL metadata + an empty local (local NULL) —
    //      so the value is `inherited ?? global-default`. The object needs NO
    //      local store entry to read an attached property.
    //   3. in NEITHER (no local entry, no global descriptor): PropertyNotFound
    //      (unchanged — an unregistered/unresolvable name still throws).
    //
    // S801/S802: the global metadata read resolves by the composite (name,
    // owner) PAIR (the id always carries its owner — WPF-faithful). The global
    // descriptor supplies the canonical flags + default for an
    // attached/purely-global property.
    const DependencyProperty* globalDp = resolve_global(id);

    const PropertyMetadata* mdPtr = nullptr;
    Value local = Value::Null();
    if (inStore)
    {
        mdPtr = &entry->md();
        local = entry->local.isNull() ? Value::Null() : entry->local;
    }
    else if (globalDp != nullptr)
    {
        mdPtr = &globalDp->GetMetadata(owner_type_id());
        local = Value::Null(); // no local override for an unattached read
    }
    else
    {
        // S1574: name the offending id through the COLD diagnostic seam (this is
        // an error path, never a hot one) so a missing registration is
        // immediately identifiable.
        throw PropertyNotFound(("DependencyObject::GetEffectiveValue: no property registered with id " +
                                codec::diagnostic_owner(id) + "." +
                                codec::diagnostic_name(id) + " (0x" +
                                std::to_string(id.raw()) + ")").c_str());
    }
    const PropertyMetadata& md = *mdPtr;

    // The inheritance descriptor (flags + default): the GLOBAL DependencyProperty's
    // when the property is globally registered (S039's real consumer); falling
    // back to the provider metadata keeps object-scoped S036 registration working
    // identically (no global entry -> object metadata governs).
    const PropertyFlags localFlags = md.flags();
    const bool inherits =
        has_flag(localFlags, PropertyFlags::Inherits)
        || (globalDp != nullptr && has_flag(globalDp->flags(), PropertyFlags::Inherits));

    // S819(c): `OverridesInheritanceBehavior` — the WPF semantic (FPM.cs:18-55):
    // "This property causes inheritance and resource lookup to override values
    // of InheritanceBehavior that may be set on any FE in the path of lookup."
    // WPF consumes it in the INHERITANCE TREE-WALK gating (TreeWalkHelper.cs:
    // 1137-1141/1183/1214): a frame-element barrier (`InheritanceBehavior !=
    // Default`) would normally STOP the inherited-lookup walk, but a property
    // whose metadata sets this flag OVERRIDES that barrier and the walk
    // CONTINUES. VAML's S039 inheritance walk is `nearest_ancestor_local`
    // (a straight upward scan for the nearest ancestor local). The full
    // per-element `InheritanceBehavior` DP + separated-tree walk-half is a
    // RECORDED LATER CONCERN (the plan's explicit scope boundary — here the FLAG
    // is represented + wired into resolution, NOT silent). The flag is captured
    // below and threaded into the walk authority so the future barrier step
    // consumes it without re-authoring the property's read.
    const bool overridesInheritance =
        has_flag(localFlags, PropertyFlags::OverridesInheritanceBehavior)
        || (globalDp != nullptr &&
            has_flag(globalDp->flags(), PropertyFlags::OverridesInheritanceBehavior));

    const Value defaultValue = GetDefaultValue(md);

    // NOT an inheriting property: local ?? default (unchanged S036 semantics).
    if (!inherits)
    {
        return local.isNull() ? defaultValue : local;
    }

    // Inheriting property: resolve the inherited value from the ancestor chain
    // (tolerant — never throws for an ancestor lacking the property) keyed on
    // the numeric id (S1574).
    const Value inherited =
        nearest_ancestor_local(*this, id, overridesInheritance);

    // S814: InheritOnly is retired. Every inheriting property resolves
    // local ?? inherited ?? default — a local override on the object WINS,
    // exactly as EvaluateEffectiveValue / GetValueEntry do in WPF (a child's
    // authored/Set local overrides the inherited ancestor value).
    return local.isNull() ? (inherited.isNull() ? defaultValue : inherited) : local;
}

VAML_CORE_EXPORT
void DependencyObject::set_parent(DependencyObject* parent) noexcept
{
    // S811: the S041 inverse-edge (registering `this` into the parent's
    // inheritance-scope for a descendant-push postbox) is RETRACTED. Only the
    // single non-owning parent link is installed. The INHERITANCE VALUE still
    // propagates through the S039 ancestor walk in Get()/GetEffectiveValue()
    // (pull model) — there is no per-object notification queue in WPF
    // (DO.cs:1704/1732/2039).
    parent_ = parent;
}

VAML_CORE_EXPORT
DependencyObject* DependencyObject::parent() const noexcept
{
    return parent_;
}

// S1574 resolution helper: the per-object store entry for `id` — one numeric
// probe (see Store::inline_index). The owner is always carried by the id, so a
// same-name/different-owner pair can never resolve to the wrong entry.
const DependencyObject::PD* DependencyObject::resolve_entry(PropertyId id) const noexcept
{
    return store_.find(id.raw());
}

DependencyObject::PD* DependencyObject::resolve_entry(PropertyId id) noexcept
{
    return store_.find(id.raw());
}

const DependencyProperty* DependencyObject::resolve_global(PropertyId id) const noexcept
{
    return DependencyProperty::TryGet(id);
}

VAML_CORE_EXPORT
Value DependencyObject::nearest_ancestor_local(
    const DependencyObject& self, PropertyId id,
    bool overridesInheritance)
{
    // Straight upward scan for the nearest ancestor with a LOCAL override for
    // the (name, owner) PAIR (S802 composite — a same-name/different-owner
    // ancestor local does not leak in). A plain-Inherits property's net value
    // is "nearest ancestor with a local override else default", because an
    // intermediate ancestor with no local defers to ITS own ancestor anyway —
    // so this is exactly equivalent to recursing into each ancestor's effective
    // value, without the throw hazard and re-deriving a single descriptor
    // (flags/default come from the caller).
    //
    // S819(c): `overridesInheritance` is the property's `OverridesInheritanceBehavior`
    // flag (the S039 resolution consumed it from the metadata above). It seeds
    // the walk authority with "this property overrides any InheritanceBehavior
    // barrier" — the WPF gate `!SkipNow(fo.InheritanceBehavior) ||
    // fMetadata.OverridesInheritanceBehavior` (TreeWalkHelper.cs). TODAY VAML has
    // NO per-element InheritanceBehavior barrier (the full override surface is a
    // recorded later concern), so the walk keeps its current "nearest ancestor
    // local else default" behavior; the flag is READ + threaded so the future
    // barrier step consumes it — the property's override is represented in the
    // resolution, NOT silent. (Kept as a [[maybe_unused]] parameter today so the
    // future barrier half has its authority seat pre-wired.)
    //
    // S1574: the walk compares the NUMERIC id — no interned view, no content
    // compare. `id` already carries its owner, so a same-name/different-owner
    // ancestor local does not leak in.
    (void)overridesInheritance;
    const DependencyObject* cur = self.parent();
    while (cur != nullptr)
    {
        const PD* entry = cur->store_.find(id.raw());
        if (entry != nullptr && !entry->local.isNull())
        {
            return entry->local;
        }
        cur = cur->parent();
    }
    return Value::Null();
}

VAML_CORE_EXPORT
SetResult DependencyObject::Set(PropertyId id, const Value& input)
{
    // Keyless path — a read-only target throws PropertyReadOnlyException.
    return SetCore(id, input, nullptr);
}

VAML_CORE_EXPORT
SetResult DependencyObject::Set(PropertyId id, const Value& input,
                                const DependencyPropertyKey& key)
{
    // S1588c — key-authorized path: a read-only target is written iff `key` is
    // the property's owned read-only key (verified in SetCore).
    return SetCore(id, input, &key);
}

// --- S1588d — WPF UncommonField<T> raw slot accessors -----------------------
// The direct mapping of UncommonField.cs: `SetEffectiveValue(entryIndex, dp:null,
// _globalIndex, metadata:null, valueObject, BaseValueSourceInternal.Local)` (:55)
// and `EffectiveValues[entryIndex.Index].LocalValue` (:88), over the ONE store.
// No DP/metadata is involved: the slot is created metadata-less (owned/borrowed
// both null), carrying only `local`. A non-affine write THROWS, mirroring the
// affinity discipline of Set()/GetEffectiveValue() (single-thread, ADR-018).
void DependencyObject::SetUncommonValue(PropertyId id, const Value& value)
{
    if (affinity_ != std::this_thread::get_id())
    {
        throw WrongThreadException("DependencyObject::SetUncommonValue: cannot write from a thread other than the object's affinity thread");
    }
    if (PD* entry = resolve_entry(id))
    {
        entry->local = value;
        return;
    }
    PD pd;
    pd.key = id.raw();
    pd.local = value;
    store_.emplace(std::move(pd));
}

Value DependencyObject::GetUncommonValue(PropertyId id) const
{
    const PD* entry = resolve_entry(id);
    return entry != nullptr ? entry->local : Value::Null();
}

void DependencyObject::ClearUncommonValue(PropertyId id)
{
    if (affinity_ != std::this_thread::get_id())
    {
        throw WrongThreadException("DependencyObject::ClearUncommonValue: cannot write from a thread other than the object's affinity thread");
    }
    if (PD* entry = resolve_entry(id))
    {
        // WPF UnsetEffectiveValue: the slot no longer contributes a local. We
        // reset `local` to Null (== "no local override", the store's own
        // convention) rather than erasing the entry — observably identical for
        // GetUncommonValue (reads Null) and for the store's no-parallel-table
        // invariant. The metadata-less entry lingers harmlessly.
        entry->local = Value::Null();
    }
}

VAML_CORE_EXPORT
SetResult DependencyObject::SetCore(PropertyId id, const Value& input,
                                    const DependencyPropertyKey* key)
{
    // S811: a NON-affine Set THROWS WrongThreadException (WPF
    // DependencyObject.SetValue calls this.VerifyAccess(), DO.cs:412) BEFORE
    // resolving the property / running any pipeline — there is NO cross-thread
    // value queue, no deferral, no queued-not-applied. A wrong-thread writer is
    // refused with a clear error (the exact S1724 "blocked with clear error"
    // instinct, WPF-confirmed).
    if (affinity_ != std::this_thread::get_id())
    {
        throw WrongThreadException("DependencyObject::Set: cannot Set from a thread other than the object's affinity thread");
    }

    // The property identity is the NUMERIC id (S1574) — no string_view, no
    // interning, no transient std::string on this path.
    const PropertyMetadata* mdPtr = nullptr;
    PD* entry = resolve_entry(id);
    if (entry != nullptr)
    {
        mdPtr = &entry->md();
    }
    else
    {
        const DependencyProperty* globalDp = resolve_global(id);
        if (globalDp == nullptr)
        {
            throw PropertyNotFound("DependencyObject::Set: no property registered with this id");
        }
        mdPtr = &globalDp->GetMetadata(owner_type_id());
    }
    const PropertyMetadata& md = *mdPtr;

    // S811 expression-as-value interception (WPF SetValueCommon, DO.cs:705-708):
    // if the target DP currently holds a live expression (a bound TwoWay
    // BindingExpression is "current value = expression"), a Set() arriving here
    // is first offered to the expression via `SetValue`. If the expression
    // HANDLES the value (a reflective binding stores + writes it back to the
    // source), the plain local-store write is skipped — the expression owns the
    // target value. If it declines (non-reflective), we fall through to the
    // plain store and DETACH the expression (WPF's `return false` + OnDetach,
    // BindingExpressionBase.cs:412, DO.cs:753-761).
    // S811 expression-as-value interception (WPF SetValueCommon, DO.cs:705-708):
    // if the target DP currently holds a live expression (a TwoWay
    // BindingExpression is "current value = expression"), a Set() arriving here
    // is first offered to the expression via `SetValue`. If the expression
    // HANDLES the value (a reflective TwoWay binding stores it + writes it back
    // to the source), the expression stays attached; either way we FALL THROUGH
    // to the plain store so the target's local value reflects the incoming edit
    // (WPF: the target's effective value holds what was set). If the expression
    // DECLINES (a non-reflective OneWay/OneTime binding), it is detached (WPF's
    // `return false` + OnDetach, BindingExpressionBase.cs:412, DO.cs:753-761).
    DependencyPropertyExpression* expr = current_expression(id);
    if (expr != nullptr && !expr->SetValue(input))
    {
        // Non-reflective expression declined: detach it.
        set_current_expression(id, nullptr);
    }

    // S045 + S1588c read-only guard: structural + value-independent. Placed
    // BEFORE coerce/validate (the pipeline never runs). The keyless path throws
    // PropertyReadOnlyException; the KEYED path verifies the authorization key
    // against the property's owned read-only key (WPF VerifyReadOnlyKey) and, on
    // success, proceeds with the SAME pipeline. Never materializes a borrowed
    // store entry for a refused read-only write.
    if (has_flag(md.flags(), PropertyFlags::ReadOnly))
    {
        if (key == nullptr)
        {
            throw PropertyReadOnlyException(
                "DependencyObject::Set: cannot Set a read-only property without its authorization key");
        }
        const DependencyProperty* globalDp = resolve_global(id);
        if (globalDp == nullptr)
        {
            throw PropertyNotFound(
                "DependencyObject::Set(key): the read-only property is not globally registered");
        }
        // Throws ReadOnlyKeyNotAuthorized when `key` does not match.
        globalDp->VerifyReadOnlyKey(*key);
    }

    // D1 (S810) pipeline step 1: validate ON THE RAW input - WPF
    // DependencyObject.cs:653 validates the incoming value BEFORE coercion.
    // S810_1: a ValidateFunc refusal THROWS InvalidPropertyValueException (WPF
    // ArgumentException(InvalidPropertyValue)) — SetResult::REJECTED is retired
    // as the out-of-range disposition. Store unchanged, no cb.
    if (!md.validate(input))
    {
        const std::string canonical =
            codec::diagnostic_owner(id) + "." + codec::diagnostic_name(id);
        throw InvalidPropertyValueException(
            "DependencyObject::Set: invalid value for property " + canonical,
            canonical,
            render_value_for_diagnostic(input));
    }

    // D1 (S810) pipeline step 2: coerce (WPF DO.cs:1692 coerces AFTER the raw validation).
    // S1504-B: pass `this` so an object-aware coerce (WPF CoerceValueCallback,
    // e.g. RangeBase.ConstrainToRange reading d.Minimum/d.Maximum) runs; the
    // objectless coerce path is unchanged for every other property.
    const Value coerced = md.coerce(this, input);

    // D1 (S810) pipeline step 3: re-validate ON THE COERCED value (WPF DO.cs:1692).
    // S810_1: same throwing disposition as the raw gate (WPF DO.cs:1692's
    // `if (!dp.IsValidValue(coercedValue)) throw new ArgumentException(...)`).
    if (!md.validate(coerced))
    {
        const std::string canonical =
            codec::diagnostic_owner(id) + "." + codec::diagnostic_name(id);
        throw InvalidPropertyValueException(
            "DependencyObject::Set: coerced value for property " + canonical +
                " failed validation",
            canonical,
            render_value_for_diagnostic(coerced));
    }

    // On the AFFINE thread, lazily materialize a BORROWED store entry for an
    // attached property so the local override has a home (S043). The global
    // descriptor is guaranteed present (we resolved `md` from it above).
    entry = resolve_entry(id);
    if (entry == nullptr)
    {
        // Resolve the global descriptor by the NUMERIC id (S1574) — the same
        // binary search the earlier resolution used; no string round-trip.
        const DependencyProperty& globalDp = *resolve_global(id);
        // The attached entry keeps a stable, OWNED PropertyKey node (the
        // returned-reference contract), but its STORE KEY is the numeric id —
        // nothing in the slot is a string_view (S1574).
        // S1582: numeric PropertyKey — no stored/projected text at construction.
        // The key's identity IS `id`; its owner is the declarer (`id.owner()`),
        // which is what the retired string ctor derived via cold_of(name, owner).
        PropertyKey* attachedKey = new PropertyKey(
            id, globalDp.metadata().boundType(), id.owner(), globalDp.flags());
        entry = store_.emplace(PD{
            id.raw(),
            Value::Null(),
            nullptr, // owned
            &globalDp.metadata(), // borrowed
            attachedKey,
        });
    }

    // Compute the current EFFECTIVE value (local override else default) for
    // both the change comparison and the changed cb's `old`.
    const Value currentEffective = entry->local.isNull() ? md.defaultValue() : entry->local;

    // D1 (S810) pipeline step 4: fire changed cb ONLY on a real change.
    if (coerced == currentEffective)
    {
        return SetResult::NO_CHANGE;
    }

    // D1 (S810) pipeline step 5: STORE the committed value FIRST. WPF commits
    // the value entry and THEN raises PropertyChangedCallback (DO.cs
    // SetValueCommon — the entry is updated, then the change is notified). The
    // pre-S1504 ordering (notify-then-store) left a changed callback observing
    // the OLD value via Get(). S1504-B REQUIRES commit-then-notify: an
    // object-aware changed callback (RangeBase.OnMinimumChanged) re-coerces a
    // SIBLING property (Maximum/Value) by reading THIS property's value with
    // Get() — that read must see the newly committed bound, else CoerceMaximum
    // would clamp against the stale Minimum.
    entry->local = coerced;

    // S811: the changed notification is the SINGLE synchronous metadata
    // PropertyChangedCallback (WPF DO.cs:2037) — `md.notifyChanged(d, old, new)`.
    // S1504-B: pass `this` so an object-aware changed callback (WPF
    // PropertyChangedCallback(DependencyObject, args), e.g. RangeBase.
    // OnMinimumChanged calling d.CoerceValue(...)) runs; the objectless path is
    // unchanged for every other property.
    md.notifyChanged(this, currentEffective, coerced);

    // S818: the WPF `DependencyObject.OnPropertyChanged` change call-out
    // (DO.cs:2039) — fired ONLY on this real change, synchronous, on the
    // affinity thread, AFTER the changed-cb (matching WPF's PostProcessGetValue
    // ordering). The default base no-op does nothing; UIElement's override
    // consumes the Affects* arms (FE.cs:2198-2251). Fires with the flags of
    // the RESOLVED property (the carrier of the Affects* arms).
    OnPropertyChanged(id, currentEffective, coerced, md.flags());

    return SetResult::APPLIED;
}

VAML_CORE_EXPORT
void DependencyObject::CoerceValue(PropertyId id)
{
    // S1504-B: WPF DependencyObject.CoerceValue — re-run the property's
    // CoerceValueCallback against the current effective value and store the
    // result. Affinity-guarded (no cross-thread coercion queue — S811/ADR-018).
    if (affinity_ != std::this_thread::get_id())
    {
        throw WrongThreadException("DependencyObject::CoerceValue: cannot CoerceValue from a thread other than the object's affinity thread");
    }
    // Read the current effective value (throws PropertyNotFound for an
    // unregistered id — every RangeBase DP is globally registered, so the
    // effective read resolves even when the object has no local entry).
    const Value current = GetEffectiveValue(id);
    // Re-enter Set so validate -> coerce -> changed -> store runs; when the
    // coerce yields the same effective value this is a NO_CHANGE (no cb fires),
    // so the re-coercion converges (clamping is idempotent — no infinite loop
    // across the RangeBase min/max/value re-clamp chain).
    (void)Set(id, current);
}

VAML_CORE_EXPORT
void DependencyObject::OnPropertyChanged(
    PropertyId /*id*/,
    const Value& /*oldValue*/,
    const Value& /*newValue*/,
    PropertyFlags /*flags*/)
{
    // Base no-op (WPF DependencyObject.OnPropertyChanged default). UIElement
    // overrides this to run the Affects* invalidation (FE.cs:2198-2251).
}

VAML_CORE_EXPORT
std::thread::id DependencyObject::thread_affinity_id() const noexcept
{
    return affinity_;
}

// S811 expression-as-value accessors. `expressions_` is a per-DP single-slot
// holder of the live expression that holds a bound target DP's value (WPF's
// "the expression IS the value", DO.cs:705-708). Lookup is on the composite
// PropertyId; a null Result means "not bound / plain local value".
VAML_CORE_EXPORT
DependencyPropertyExpression* DependencyObject::current_expression(PropertyId id) const noexcept
{
    const auto it = expressions_.find(id);
    return (it != expressions_.end()) ? it->second : nullptr;
}

VAML_CORE_EXPORT
void DependencyObject::set_current_expression(PropertyId id, DependencyPropertyExpression* expr) noexcept
{
    if (expr == nullptr)
    {
        expressions_.erase(id);
    }
    else
    {
        expressions_[id] = expr;
    }
}

VAML_CORE_EXPORT
DependencyObject::DestroyedToken DependencyObject::add_destroyed(DestroyedHandler handler)
{
    // Append in REGISTRATION ORDER; the token is a monotonically-increasing
    // counter never reused, so an expired token can never alias a live one
    // (mirrors add_property_changed/sub_ tokens). Single-threaded affinity,
    // no lock (ADR-018).
    const DestroyedToken token = next_destroyed_token_++;
    destroyed_.emplace_back(token, std::move(handler));
    return token;
}

VAML_CORE_EXPORT
void DependencyObject::remove_destroyed(DestroyedToken token)
{
    // Removal is O(n) but preserves the registration order of what remains.
    // No-op for an unknown/expired token (mirrors remove_property_changed).
    for (auto it = destroyed_.begin(); it != destroyed_.end(); ++it)
    {
        if (it->first == token)
        {
            destroyed_.erase(it);
            return;
        }
    }
}

void DependencyObject::fire_destroyed()
{
    // S245: fire the destruction handlers copy-before-invoke in registration
    // order. A handler that (un)subscribes mid-fire is safe (the snapshot is
    // already taken); an empty list is the no-cost default. Runs at the START
    // of the destructor, BEFORE member teardown.
    const std::vector<std::pair<DestroyedToken, DestroyedHandler>> snapshot = destroyed_;
    for (const auto& [token, handler] : snapshot)
    {
        (void)token;
        if (handler)
        {
            handler();
        }
    }
}

} // namespace vaml
