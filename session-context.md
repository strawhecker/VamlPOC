# session-context

last_command: implementit (S1575 dep:S1574 - D3: REFACTOR GATE(11df) + the
             HOLDS-pin; build/verify_s1575.cmd unified gate + build/audit_s1575.ps1
             grep-audit + the two HOLDS-pin test TUs (core identity + S2<->S7
             parity); roadmap SUPERSEDED BY 11df annotation; dual-CI green.)

plan_digest: |
  S1575 (dep:S1574) - D3 the REFACTOR GATE + the HOLDS-pin. A GATE, not a
  feature (no checkpoint advance - that is S1576's SURVIVOR):
  (i)  build/verify_s1575.cmd - the unified gate:
       property_id_gen.py --check/--audit-sites/--audit-owners/--classify, then
       build/audit_s1575.ps1 (comment-aware closed-axis grep-audit A..H + the
       HOLDS-pin wiring), then msvc-debug configure/build + ctest (which runs the
       two new HOLDS TUs + the S288 VBamlReader_s288_parity). The ubuntu-clang
       lane commands are in the header (run on the VM from /mnt/hgfs/VamlPOC).
  (ii) the grep-audit closes every axis: PropertyId numeric uint32 + the
       make(ObjectID,OwnerID) composer + distinct structs (no `using`) + kInvalid
       + .name()/string of() gone + the cold seam; OwnerIDS open 16-bit enum +
       Count sentinel + bounds static_asserts + no owner-indexed table; store
       slot key u32 + one 256-bit SIMD probe (+movemask, SSE2 fallback,
       sentinel-padded); NO runtime string->id on the HOT store (no
       cold_of/find in DependencyObject.cpp); the build-time name<->id codegen
       tables exist + are consulted cold; hierarchy-first anchors incl. the three
       Width anchors; zero STUB/backfill; no invented names on the hot path.
  (iii)HOLDS-pin A (reader-independent, vaml-core-tests): the four HOLDS pinned -
       the composite identity (FrameworkElement::Width vs Icon::Width vs
       StickyNote::Width distinct), the (name, ownerType) pair-keyed authority
       (find/cold_of/diagnostic_*), the OwnerIDS open-space invariant, and the
       sentinel/id reservation (+ real-owner per-object coexistence).
  (iv) HOLDS-pin B (S2<->S7, vaml-tools-tests): the three same-name/different-
       owner Width ids authored OWNER-QUALIFIED and resolved identically on BOTH
       the S2 text reader and the S7 compiled reader (the S288 DualPathParity).
  (v)  docs/roadmap.md: the 11s string_view store representation carries
       `SUPERSEDED BY 11df (numeric encoding)`; S1575 marked DONE.

files_touched:
  - build/verify_s1575.cmd (NEW: the unified gate).
  - build/audit_s1575.ps1 (NEW: comment-aware closed-axis grep-audit A..H +
    the HOLDS-pin wiring F).
  - test/unit/PropertyIdHolds_s1575_test.cpp (NEW: core HOLDS-pin - composite
    identity distinct + pair-keyed find/cold_of + OwnerIDS open space +
    sentinel/id reservation + real-owner per-object coexistence via
    register_property(PropertyKey,...)).
  - test/unit/DualPathParity_s1575_test.cpp (NEW: S2<->S7 HOLDS-pin - a
    three-same-name/different-owner Width doc authored owner-qualified +
    compare_dual_path all-green + per-reader per-id resolution).
  - test/unit/CMakeLists.txt (register PropertyIdHolds_s1575_test.cpp in
    vaml-core-tests; DualPathParity_s1575_test.cpp in vaml-tools-tests).
  - docs/roadmap.md (S1575 DONE marker; the SUPERSEDED BY 11df annotation was
    already present; text otherwise unchanged).
  - session-context.md (this file).

build_status: |
  windows-msvc (preset msvc-debug, /W4 /WX, build/verify_s1575.cmd): GREEN -
    TOOL-AUDIT-OK + GREP-AUDIT-OK (A..H), configure/build clean, ctest 4/4 100%
    (incl. PropertyIdHolds_s1575 + DualPathParity_s1575 + VBamlReader_s288_parity).
  ubuntu-clang (VM /mnt/hgfs/VamlPOC, clang-debug, -Wall -Wextra -Wpedantic
    -Werror): GREEN - python3 --check/--audit-sites/--audit-owners/--classify OK,
    build (474 targets) clean, ctest 4/4 100%.

next_step: |
  S1576 dep:S1575 - D4 VIEWER-GROWTH(11df) + SURVIVOR: sample.s11df.vaml (the
  three same-name/different-owner props resolved + rendered in the LIVE viewer,
  S222_1 RELOAD re-demonstrated + the S293 --compiled path re-verified via the
  S288 parity), the consolidated 11df SURVIVOR line written to progress.md, and
  build/verify_s1576.cmd. Checkpoint: last = S1576, next = S520 (Sprint 11h,
  which MUST add its owners as manifest pairs so DYNAMIC_BASE re-derives above
  them).

notes: |
  - ZERO new locks (ADR-018). No MINIMAL REAL. A GATE (no checkpoint advance -
    that is S1576's SURVIVOR).
  - HOLDS-pin choice: the S2<->S7 half authors the three Widths in the
    OWNER-QUALIFIED composite form (FrameworkElement.Width / Icon.Width /
    StickyNote.Width), not bare `Width`. Reason: a bare `Width` resolves through
    the element's base-walk; StickyNote does not expose an own-chain `Width` (a
    bare `Width` on a StickyNote landed on FrameworkElement::Width), so
    owner-qualified authoring is the faithful, robust way to pin the
    (name, owner) pair->exact-id authority identically on both readers - exactly
    the pair-keyed identity the HOLDS-pin names (NOT a base-walk test; that is
    covered elsewhere).
  - The core coexistence assertion uses the blessed per-object
    register_property(PropertyKey(name,type,owner),metadata) idiom (the S802
    precedent), NOT a bare Set on an unregistered id (Set requires per-object
    registration: "no property registered with this id").
  - The durable gate is build/verify_s1575.cmd (+ build/audit_s1575.ps1). No
    scratch helpers left behind.
