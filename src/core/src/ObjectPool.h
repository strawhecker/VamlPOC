#pragma once
// S145 — object block pool free-list (thread-local, retain-forever, LOCKLESS).
//
// The object-side half of the allocation fix (dep:S144). This pool dole/recycles
// DependencyObject/UIElement (and all derived element) slabs; the pool NEVER
// deletes during the thread's life, with an opt-in master_destroy_all().
//
// DESIGN (ADR-018: THREAD-LOCAL + LOCKLESS):
//   - This pool is NOT itself thread_local. It is a plain class so tests can
//     instantiate isolated pools and master_destroy_all() them. The per-thread
//     binding lives in ObjectPool.cpp (thread_local instantiation) — mirrors
//     InternStore.
//   - No mutex ANYWHERE. A thread owns its pool; allocate/deallocate are
//     single-threaded by construction — the pool stays thread-affine per
//     S037/ADR-018, so it needs NO lock (unlike the process-global string-pool
//     framing that was rejected). Zero deadlock surface.
//   - Retain-forever: blocks are freed ONLY on master_destroy_all()/destruction.
//     Dole/recycle never free a block and never delete the object bytes.
//
// HOW THE OBJECT FITS A SLOT (the "SIMD store sized per block slot"): a slot is
// sized to the LARGEST poolable element type (Grid, 1056 B in msvc-debug → 1088
// after the cache-line round-up; S146 pimpl-collapse grew it from 856). Because
// the S142 store (Store slots_[kInline]) is a DependencyObject member living at
// a fixed offset IN the object's allocation, a slot carries BOTH the object AND
// its inline SIMD store — no per-object heap
// hop. Only store overflow / vector growth spills (monotonic).
//
// RECYCLE == SLAB REUSE, NOT STATE CARRYOVER: the object's internal dynamic
// state (Store overflow, children_/subs_/inheritance_scope_ vectors, owned
// PropertyMetadata/PropertyKey nodes, Grid::Impl) is torn down NORMALLY by the
// destructor; only the object's own slab bytes are retained on the free-list and
// reused.

#include <cstddef>
#include <cstdint>

namespace vaml::detail {

class ObjectPool
{
public:
    // The fixed slot size: the LARGEST poolable element type across BOTH CI
    // lanes, rounded up to a cache line. S146 (refactor gate) GREW the sizes:
    // collapsing the element pimpls inlined the owned runtime state (Grid's two
    // definition vectors, the ChangeQueue's two item deques + the S037 mutex,
    // the ChangeRecorder's probe store + order list, the registries' NameTable
    // probes) directly into the public types.
    //
    // S802 GREW it AGAIN: re-keying the per-object DP store onto the composite
    // (name, owner) pair adds one interned `owner` std::string_view to EACH of
    // the store's kInline=8 PD slots (+64B) and re-keys the property-changed
    // subscriber map from a single interned-name key to a (name, owner) SubKey
    // (+one view per map bucket/node). This is the unavoidable, WPF-faithful
    // cost of composite per-object identity. In the msvc-debug lane (/MTd
    // checked iterators inflate the inline vectors — the WORST case; release
    // Linux clang is ~1040) sizeof(Grid) is now 1344 — the LARGEST poolable
    // element — so kSlotSize = align_up(1344, 64) = 1344. 1344 % 64 == 0
    // (cache line) and 1344 % 16 == 0 (Linux max_align_t). A slot holds the
    // object AND its inline S142 store with no per-object heap hop.
    // S833 (dep:S832) GREW it: the conditional render-slot clip stores the
    // WPF GetLayoutClip rectangular result (`clip_rect_`) as CORE LAYOUT
    // GEOMETRY on UIElement — a sibling of `final_rect_` (WPF caches its Clip on
    // the UIElement inline). One `Rect` (16 B) on every UIElement. In the
    // msvc-debug lane (the worst case) sizeof(Grid) grew 1344 -> 1360, so
    // kSlotSize = align_up(1360, 64) = 1408. 1408 % 64 == 0 (cache line) and
    // 1408 % 16 == 0 (Linux max_align_t). A slot holds the object AND its inline
    // S142 store with no per-object heap hop.
    // S835 (dep:S834) GREW it once more: the WPF `_finalRect` mirror
    // (`arrange_slot_`) — the requested arrange slot cached for incremental
    // arrange — is another CORE LAYOUT GEOMETRY `Rect` (16 B) on every
    // UIElement, a sibling of `clip_rect_`/`final_rect_` (not a side-table).
    // sizeof(Grid) grew 1360 -> 1376; kSlotSize = align_up(1376, 64) = 1408 was
    // UNCHANGED.
    //
    // **S1574 (dep:S1573_1) SHRANK it**: re-keying the per-object DP store onto
    // the assigned NUMERIC `PropertyId` removes BOTH interned `std::string_view`s
    // (name + owner) from each of the store's kInline=8 PD slots (-32 B/slot,
    // -256 B/object) and replaces them with one `std::uint32_t` key plus the
    // contiguous sentinel-padded u32 probe array (8 x 4 B = +32 B/object). The
    // net effect on the RE-MEASURED worst case (msvc-debug /MTd, checked
    // iterators — the conservative lane): sizeof(Grid) 1376 -> 1112, so
    // kSlotSize = align_up(1112, 64) = 1152. 1152 % 64 == 0 (cache line) and
    // 1152 % 16 == 0 (Linux max_align_t). A slot still holds the object AND its
    // inline store with no per-object heap hop — the ObjectPool_test
    // static_asserts are the gate that keeps this honest.
    static constexpr std::size_t kSlotSize = 1152;

    // Guard: the pool doles elements of ANY type that fits; derived element
    // classes larger than this worst case would over-run a slot. The largest
    // current element is Grid (1112 in the msvc-debug /MTd lane after S1574, the
    // re-measured worst case: UIElement 1000 / StackPanel 1048 / WrapPanel 1048 /
    // Canvas 1048 / Button 1080 / TextBlock 1000 / Window 1008 / Grid 1112). If a
    // future control exceeds this, RAISE it (compile-time constant, cheap).
    static constexpr std::size_t kLargestElement = 1112;

    ObjectPool() = default;
    ~ObjectPool();
    ObjectPool(const ObjectPool&) = delete;
    ObjectPool& operator=(const ObjectPool&) = delete;

    // Dole a slot: free-list pop; else monotonic bump within the current block;
    // else monotonic spill to a NEW block (never reset/reorder). Returns a
    // cache-line-aligned slot of kSlotSize.
    void* allocate();

    // Recycle `p` onto the free-list (LIFO). Never frees the block / never
    // deletes the object bytes. `p` MUST have come from this pool's allocate() —
    // except a foreign pointer is defensively forwarded to ::operator delete.
    void deallocate(void* p) noexcept;

    // True if `p` addresses a live (allocated, non-freed) slot of this pool.
    // Used by DependencyObject::operator delete to route object slabs back to
    // the pool vs the process heap. O(#blocks) — fine for the rare delete path.
    [[nodiscard]] bool contains(const void* p) const noexcept;

    // Opt-in reset: free every block + reset all state (test-only / explicit
    // teardown). Mirrors InternStore::master_destroy_all().
    void master_destroy_all() noexcept;

    // --- Introspection / heap-churn assertions -----------------------------
    [[nodiscard]] std::size_t size() const noexcept { return live_; } // live (non-recycled) objects
    [[nodiscard]] std::size_t block_count() const noexcept;           // current #blocks
    [[nodiscard]] std::size_t slot_capacity() const noexcept;         // total doled-or-recyclable slots

private:
    struct Block
    {
        Block*         next;
        std::uint8_t*  base;
        std::size_t    capacity; // slots in this block
        std::size_t    used;     // slots doled via monotonic bump
    };

    void*       freeList_  = nullptr; // intrusive LIFO (next written into each freed slot)
    Block*      blocks_    = nullptr; // block chain (head = most-recently spilled)
    Block*      current_   = nullptr; // the block being bump-filled
    std::size_t live_      = 0;
    std::size_t slotsTotal_ = 0;      // total slots across blocks (never shrinks)
};

// --- Per-thread object-pool binding (defined in ObjectPool.cpp) -------------
// The "object-side" allocation funnel invoked by DependencyObject's class-scoped
// operator new/delete (see DependencyObject.cpp). A size that fits a slot is
// doled from the pool; an oversized request falls back to ::operator new (and
// operator delete forwards it back there via deallocate's contains() check).
[[nodiscard]] void*       object_pool_allocate(std::size_t size);
void                     object_pool_deallocate(void* p) noexcept;
void                     object_pool_master_destroy_all() noexcept;
[[nodiscard]] std::size_t object_pool_size() noexcept;
[[nodiscard]] std::size_t object_pool_block_count() noexcept;

} // namespace vaml::detail
