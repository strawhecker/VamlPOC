# session-context

last_command: implementit (S1574 dep:S1573_1 - D2: THE ATOMIC REWIRE, big-bang NO
             bridge; numeric PropertyId + OwnerIDS + u32 SIMD store + numeric-id
             registry/GlobalTable + hierarchy-first constants + tool rewrite of
             ALL call sites + string of()/name() DELETED + tests -> TEST_BLOCK;
             ONE atomic landing; dual-CI green.)

plan_digest: |
  S1574 (dep:S1573_1) - D2 the atomic rewire. The S1573 tool proved the id
  assignment, so this cut is mechanical + verified. One landing:
  (i)  PropertyId = uint32 (owner<<16)|slot16 composed only by make(ObjectID,
       OwnerID) (distinct structs, no `using`), kInvalid=0xFFFFFFFF; string
       of(name,owner) + .name()/string .owner() DELETED; naming moves to the COLD
       seam (cold_of / find / diagnostic_name / diagnostic_owner over the
       build-time tables); runtime string->id confined to PropertyId.cpp.
  (ii) enum class OwnerIDS + VAML_LIMIT/TEST_BLOCK/DYNAMIC_BASE/SENTINEL_OWNER +
       static_asserts + the S520 onboarding contract (test-pinned text).
  (iii)store PD key = uint32; <=8-slot probe = one _mm256_cmpeq_epi32 + movemask +
       tzcnt over a sentinel-padded contiguous u32 key array (SSE2 + scalar
       fallbacks); overflow u32-keyed; std::hash identity; ObjectPool::kSlotSize
       RE-MEASURED 1408 -> 1152 (kLargestElement 1112).
  (iv) PropertyRegistry numeric try_find(PropertyId) + DependencyProperty::
       GlobalTable re-keyed onto detail::IdTable (sorted-u32 binary search) with a
       HOT TryGet(PropertyId); cold TryGet(name,owner) routes via the registry.
  (v)  constants hierarchy-first: canonical anchor vaml::ids::Owner::Name + the
       real-class constexpr alias (one generated .inc per owner header); a name
       shadowing a TYPE or a member FUNCTION stays anchor-only.
  (vi) the tool rewrote 1206 literal sites / 164 files + the 181 non-literal
       sites -> cold_of.
  (vii)tests -> TEST_BLOCK constexpr owner ids (vaml_test_ids::*).

files_touched:
  - tools/property_id_gen.py (extended: --emit/--apply/--wire-includes/
    --audit-owners/--audit-sites; --check RE-BASED manifest->artifacts + no
    literal sites; --manifest gained the three-way PROVENANCE PLACEMENT +
    macro-seam rule; --classify re-based onto the committed manifest).
  - src/core/generated/property_id_manifest.tsv (regenerated: 395 pairs,
    274 product / 121 test, 125 owners; product raw ids UNCHANGED).
  - src/core/include/vaml/core/generated/OwnerIds.h (NEW, generated).
  - src/core/include/vaml/core/generated/PropertyConstants.h (NEW, generated).
  - src/core/include/vaml/core/generated/PropertyIdNameTable.inc (NEW, generated).
  - src/core/include/vaml/core/generated/PropertyIdInfo.inc (NEW, generated).
  - src/core/include/vaml/core/generated/property/ids_<Owner>.inc (NEW, 88 files).
  - test/unit/generated/TestPropertyIds.h (NEW, generated).
  - test/unit/generated/property_id_manifest_check.inc (NEW, generated: 395
    static_asserts).
  - src/core/include/vaml/core/PropertyId.h (REWRITTEN: numeric contract + cold
    seam declarations + the anchor include).
  - src/core/src/PropertyId.cpp (NEW: cold seam impl, table lookups, mint).
  - src/core/include/vaml/core/detail/IdTable.h (NEW: sorted-u32 keyed store).
  - src/core/include/vaml/core/PropertyKey.h/.cpp (numeric id() resolved once).
  - src/core/include/vaml/core/PropertyRegistry.h/.cpp (numeric try_find + id).
  - src/core/include/vaml/core/DependencyProperty.h/.cpp (numeric GlobalTable +
    TryGet(PropertyId); bridge preserved over the numeric table).
  - src/core/include/vaml/core/DependencyObject.h/.cpp (PD u32 key + SIMD probe +
    id-keyed resolution + cold diagnostics in error paths; attach entry keyed by
    id).
  - src/core/include/vaml/core/ObservableObject.h/.cpp (store keyed by
    PropertyId; strings leave the VM store).
  - src/core/src/StyleApplier.cpp (locals snapshot keyed by PropertyId).
  - src/core/src/{BindingExpression,ObservableObject,DependencyProperty,
    EnumDomainRegistry,VamlReader}.cpp + src/tools/.../DualPathParity.cpp +
    src/core/include/vaml/mvvm/property_bindable.h (non-literal sites ->
    cold_of / diagnostics).
  - 88 owner headers (one generated fragment include each, in the public
    section) + 1206 rewritten call sites across 164 files.
  - src/core/src/ObjectPool.h (kSlotSize 1152 / kLargestElement 1112 +
    S1574 rationale).
  - src/core/CMakeLists.txt (PropertyId.cpp) + test/unit/CMakeLists.txt
    (PropertyIdNumeric_s1574_test.cpp).
  - test/unit/PropertyId_test.cpp (REWRITTEN to the numeric contract; Width|Button
    re-homed + preserved; non-colliding test owners).
  - test/unit/PropertyIdNumeric_s1574_test.cpp (NEW).
  - build/verify_s1574.cmd (NEW gate).
  - docs/roadmap.md (S1574 status marker only; text unchanged), progress.md
    (checkpoint + ACTIVE-CURRENT), session-context.md (this file).

build_status: |
  windows-msvc (preset msvc-debug, /W4 /WX, build/verify_s1574.cmd): GREEN -
    AUDIT-OK + CLOSURE-OK, configure/build clean, ctest 4/4 100%.
  ubuntu-clang (VM /mnt/hgfs/VamlPOC, clang-debug, -Wall -Wextra -Wpedantic
    -Werror): GREEN - python3 --check/--audit-sites/--audit-owners OK, configure
    + build clean, ctest 4/4 100%.
  NOTE: the hgfs shared folder was EMPTY on the VM at session start; re-mounted
    with `sudo vmhgfs-fuse .host:/ /mnt/hgfs -o subtype=vmhgfs-fuse,allow_other`
    before the lane could see /mnt/hgfs/VamlPOC.

next_step: |
  S1575 (dep:S1574) - the REFACTOR GATE + the HOLDS-pin: build/verify_s1575.cmd
  (both lanes + the full grep-audit against the numeric scheme + the S288
  DualPathParity) + the explicit parity test pinning the 11s composite identity
  (FrameworkElement::Width vs Icon::Width vs StickyNote::Width distinct), the
  (name, ownerType) identity authority, the OwnerIDS open-space invariant and the
  sentinel/id reservation. S1574's DONE is gated there. Then S1576 (viewer
  growth) and S520 (11h import/inject seam, which owns the owner-id block/
  count-sum allocation shape the S1574 skeleton proposes - it MUST add its owners
  as manifest pairs so DYNAMIC_BASE re-derives above them).

notes: |
  - ZERO new locks (ADR-018). No MINIMAL REAL introduced.
  - Path adjustment recorded: the generated CODE lives under
    src/core/include/vaml/core/generated/ (an include root) so
    `#include "vaml/core/generated/..."` resolves with no CMake include-dir
    change; the manifest/non-literal TSVs stay in src/core/generated/.
  - A name that equals a declared TYPE or a member FUNCTION of the owning class
    is emitted ANCHOR-ONLY (Value/Visibility/Orientation/Count/Dock/Slot) - that
    is what keeps every owner class scope compilable; every such case is a
    compile-time fact, not a hand list.
  - The rewire EXPOSED a real defect: ObservableObject's value store was
    NAME-keyed, so a VM read with a product DP id silently aliased the VM's own
    property. The store is now ID-keyed; 4 test assertions were corrected to read
    the VM's real identity (cold_of(name,"ObservableObject")) and the S819 binder
    fixture now writes the VM under the reader's identity.
  - Width|Button was RE-HOMED (not deleted): Button does not own Width (it is
    registered on FrameworkElement); the registry-mechanics coverage moved to
    vaml_test::Button and FrameworkElement::Width is asserted separately.
  - Scratch helpers used during the landing were deleted (tools/_s1574_*.py,
    build/_s1574_size*.*, build/_b_s1574.cmd, build/_t_s1574.cmd); the durable
    gate is build/verify_s1574.cmd.
