# S1585 session-context

last_command: >-
  implementit (uninterrupted) — Sprint 11di D1: the ELEMENT TYPE REGISTRY (the `System.Type`
  analog), dep S1582/S1584. Authored the real record + registry from the actual WPF source read
  directly (TextSchema.cs:88-91/:267-271/:360+/:800-803/:808-811, TextRangeSerialization.cs:564/
  :568-578/:967-970, TextRangeEdit.cs:29 — every line cited in the headers).
plan_digest: >-
  S1585 D1 — one per-type record on the ELEMENT axis, keyed by an OPEN numeric id that DELEGATES to
  the S1578_7 codec type domain (single authority; a second type table is a drift class).
  DELIVERED: NEW ElementType.h (ElementTypeId — a DISTINCT struct whose DEFAULT is WPF `Type` null;
  NO_ELEMENT_TYPE / DEPENDENCY_OBJECT_TYPE / STRING_CONTENT_TYPE_ID; TypeOrigin; NameSource;
  TypeFlags; TypeFactoryFn; ElementTypeRecord), NEW ElementTypeRegistry.h/.cpp (one-pass census over
  codec::owner_pair_at keeping CANONICAL owner rows in [0,VAML_LIMIT) + [DYNAMIC_BASE,OPEN_BAND_END);
  bases ElementTypeId{parent_of(id)} with NO census transform; the two AxisSynthetic rows; DERIVED
  TypeFlags; fail-closed register_type/register_axis_synthetic_types; find/type_id_of/type_name_of/
  record_at/root/is_known_type/origin_of/is_assignable_from/create_instance/type_count/type_at;
  TypeNotRegistered/TypeRegistryDefect; detail::validate_type_hierarchy), NEW
  test/unit/ElementTypeRegistry_s1585_test.cpp (12 cases), NEW build/verify_s1585.cmd +
  build/audit_s1585.py. CODEGEN: OwnerIds.h emits THE TAIL (NULL_TYPE_ID 0xFFFC / STRING_SENTINEL
  0xFFFD / EMPTY_OWNER 0xFFFE / SENTINEL_OWNER 0xFFFF == PARENT_OF_ROOT, OPEN_BAND_END ==
  NULL_TYPE_ID) + 8 role asserts + the rewritten band skeleton; EVERY `128` band literal in
  tools/property_id_gen.py became derive_test_block(rows)/derive_product_owner_ids/derive_owner_band;
  check_manifest_invariants gained RESERVED-TAIL-LEAK / UNLISTED-GAP / PRODUCT-DENSITY /
  AXIS-SYNTHETIC-NAME; parent_of_root_of returns the named EMPTY_OWNER. PropertyCodec.cpp's
  kEmptyOwnerId DELETED (the generated EMPTY_OWNER is the one authority). ensure_element_types_
  registered() is the LAST statement of register_builtin_elements(). CHAIN: S1585 (D1, DONE) ->
  S1586 (D2, accurate bases + wpf_assembly + the literal IsKnownType module test) -> S1587 (D3,
  TextSchema numeric) -> S1588 (D4, ITextPointer off RTTI; the ONLY step permitted to replace
  Type.h's MINIMAL REAL marker) -> S1589 (D5, O(1) render dispatch) -> S1590/S1591.
files_touched:
  - tools/property_id_gen.py                      # tail emission + asserts + band-comment rewrite; derive_test_block/derive_product_owner_ids/derive_owner_band replace EVERY 128; four new fail-closed invariants; parent_of_root_of -> EMPTY_OWNER
  - src/core/include/vaml/core/generated/OwnerIds.h                    # regenerated (the tail + the S1585 asserts)
  - src/core/include/vaml/core/generated/PropertyIdOwnerMap.inc        # re-emitted (PRE-EXISTING --check drift closed: TextTreeFixupNode had no forward row)
  - src/core/include/vaml/core/generated/property/ids_*.inc            # 434 fragments re-emitted (PRE-EXISTING drift closed: StickyNote::Type now correctly ANCHOR-ONLY, shadowing vaml::Type)
  - src/core/src/PropertyCodec.cpp                # kEmptyOwnerId DELETED -> generated EMPTY_OWNER (one authority)
  - src/core/include/vaml/core/ElementType.h      # NEW: the type-axis id + the record struct + the three terminal constants + the generated-constant proofs
  - src/core/include/vaml/core/ElementTypeRegistry.h  # NEW: the registry API + TypeNotRegistered/TypeRegistryDefect + detail::validate_type_hierarchy (the testable production validator) + friend ensure_element_types_registered
  - src/core/src/ElementTypeRegistry.cpp          # NEW: census, axis rows, derived flags, all lookups, the validator
  - src/core/CMakeLists.txt                       # wired src/ElementTypeRegistry.cpp into vaml-core
  - src/core/src/Element.cpp                      # ensure_element_types_registered() as the last statement of register_builtin_elements()
  - test/unit/ElementTypeRegistry_s1585_test.cpp  # NEW: 12 cases (8.1 census .. 8.12 factory)
  - test/unit/CMakeLists.txt                      # wired the new TU into vaml-core-tests
  - build/verify_s1585.cmd                        # NEW: codegen audits + audit_s1585.py + the windows-msvc lane
  - build/audit_s1585.py                          # NEW: checks A-E (no band literal / no handwritten tail id / no v3 regression / wpf_assembly discipline / the registry is DERIVED + Type.h marker untouched)
  - docs/roadmap.md                               # S1585 -> DONE with the digest; S1586/S1587/S1588/S1589 + 11h NO-GAP pointers restated
  - progress.md                                   # new ACTIVE-CURRENT (11di-S1585) + the SPRINT 11di S1585 SURVIVOR block
  - session-context.md                            # this file
build_status: >-
  windows-msvc: build\verify_s1585.cmd -> GREEN (codegen --check/--audit-sites/--audit-owners/
  --audit-addowner clean; audit_s1585.py A-E OK; msvc-debug build warnings-as-errors clean;
  ctest 4/4 100%, 1481 core cases).
  ubuntu-clang (VM, /mnt/hgfs/VamlPOC): cmake --preset clang-debug + cmake --build --preset
  clang-debug + ctest --preset clang-debug -> 4/4 100%; plus python3 tools/property_id_gen.py
  --check and python3 build/audit_s1585.py -> OK. LINUX_GREEN.
next_step: >-
  S1586 (11di D2) — text-family element-type ids with ACCURATE base (kill the collapse): give the
  content-model classes DISTINCT type ids with a faithful parent_of base (Run/Span/Hyperlink ->
  Inline, AnchoredBlock -> Inline, Figure/Floater -> AnchoredBlock, Paragraph/Section/List/Table ->
  Block, ListItem/TableRowGroup/TableRow/TableCell -> TextElement, BlockUIContainer -> Block,
  InlineUIContainer -> Inline, AccessText/TextBlock on the FrameworkElement branch), extend the
  codegen class-root rows, and in the SAME step fill every record's `wpf_assembly` and turn
  `is_known_type` into the LITERAL translation of TextSchema.cs:267-271 (closing the single
  DependencyObject divergence). NO registry reshape is needed — the census re-derives.
notes: >-
  DECISIVE (the axis, settled from the source): `parent_of(x) == PARENT_OF_ROOT` MEANS
  "x : DependencyObject", so DependencyObject consumes NO new id; the type null is NULL_TYPE_ID
  (0xFFFC) and is NOT that root — WPF distinguishes them (TextSchema.cs:800-803) and inverting them
  flips IsAssignableFrom for every top-level type; `object` is deliberately OFF the axis (no id);
  EMPTY_OWNER stays the live codec key + parent_of's poison, never a type.
  | assertion | result |
  | is_assignable_from(DO, UIElement) | true |
  | is_assignable_from(DO, STRING_CONTENT_TYPE_ID) | false |
  | find(NULL_TYPE_ID) / find(EMPTY_OWNER) | nullptr / nullptr |
  | type_count() | VAML_LIMIT + 2 (= 110) |
  TWO CORRECTIONS AGAINST THE PLAN, each recorded in the roadmap/progress with its reason:
  (1) the hierarchy validator does NOT require strictly-decreasing ids — owner ids are OPAQUE
  APPEND KEYS (S1582 appends at max+1 without renumbering peers), so Adorner 0 has base
  FrameworkElement 23; the real invariants are TERMINATION + ACYCLICITY (no revisit, <= 64 hops).
  (2) plan 8.12's "register a factory after bootstrap, then re-read create_instance" MUTATES the
  process-wide factory census that Milestone407 pins at 110 (found by the build); the no-snapshot
  property is therefore proven by the SHARED stateless function-pointer identity across all records.
  ALSO CLOSED (pre-existing, found by the gate): PropertyIdOwnerMap.inc lacked the TextTreeFixupNode
  forward row and ids_StickyNote.inc wrongly injected `Type` (which shadows vaml::Type) — both were
  artifact drift against the current tree; `--emit` fixed them and `--check` is clean.
  ZERO new locks (ADR-018): registration is startup-single-threaded; every lookup is const noexcept
  over immutable storage; no store and no render path touched. NO MINIMAL REAL introduced.
