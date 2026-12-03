# S1586 session-context

last_command: >-
  implementit (uninterrupted) — Sprint 11di D2: TEXT-FAMILY ELEMENT-TYPE IDS WITH AN
  ACCURATE BASE (kill the collapse), dep S1585. Delivered Part A (the 20 owner-only type
  ids + accurate parent_of) end-to-end, the S1586 conformance suite that translates the two
  WPF consumers literally, and the `wpf_assembly` / literal-`IsKnownType` obligation that
  S1585's in-code markers bound to this step. Every WPF line cited is read directly from
  E:\GitRepos\wpf.
plan_digest: >-
  S1586 D2 — give the content-model classes DISTINCT element-type ids with a faithful
  parent_of base so IsAssignableFrom / GetStandardElementType / IsValidChild are exact.
  DELIVERED: NEW src/core/generated/element_type_owners.tsv (20 declared owners, ids
  108..127 dense, base_type_name = the WPF base) merged by the SINGLE reader
  manifest_to_info into OwnerIDS / the numeric parent_of switch / PropertyIdOwnerMap.inc /
  PropertyIdOwnerIdMap.inc and into NOTHING that enumerates DP pairs (no phantom property
  id); parent_of = the resolved NEAREST-OWNER ancestor (Hyperlink->Span keeps the real link,
  TableColumn/FlowDocument -> PARENT_OF_ROOT, AccessText -> FrameworkElement). NEW
  src/core/generated/element_type_wpf_assemblies.tsv + generated ElementTypeAssemblies.inc
  (the TRUE declaring WPF assembly of all 128 product types: 112 PresentationFramework, 10
  PresentationCore, 6 none, every row CITED) produced by the NEW --emit-wpf-assemblies mode;
  ElementTypeRegistry stamps wpf_assembly by binary search over that immutable table and
  is_known_type is the LITERAL translation of TextSchema.cs:267-271, CLOSING the S1585
  DependencyObject divergence (now false, WindowsBase) with ONE uniform rule. NEW
  test/unit/ElementTypeTextFamily_s1586_test.cpp (8.1 distinct/canonical ids .. 8.8 the
  literal is_known_type) including literal translations of GetStandardElementType
  (TextSchema.cs:360-442, both reduceElement branches + the Assert tail) and IsValidChild
  (TextSchema.cs:798-878, the real null parent, the !AnchoredBlock exclusion, the
  Span/Paragraph/AccessText group). NEW build/verify_s1586.cmd + build/audit_s1586.py (A-E).
  ElementTypeRegistry_s1585_test 8.6/8.7 RESOLVED (they pinned the pre-fill
  emptiness/divergence by design; S1586 was their named resolver).
files_touched:
  - src/core/generated/element_type_owners.tsv            # NEW: the owner-only element-type rows (Part A authority)
  - src/core/generated/element_type_wpf_assemblies.tsv    # NEW: per-type declaring WPF assembly, one cite per row
  - src/core/include/vaml/core/generated/ElementTypeAssemblies.inc  # NEW (generated): { type id, "assembly" }
  - src/core/include/vaml/core/generated/OwnerIds.h       # regenerated (the 20 ids + parent_of cases + asserts)
  - src/core/include/vaml/core/generated/PropertyIdOwnerMap.inc      # regenerated (canonical rows for the 20)
  - src/core/include/vaml/core/generated/PropertyIdOwnerIdMap.inc    # regenerated
  - tools/property_id_gen.py                              # --emit-wpf-assemblies; the assembly loader/renderer/checker; THE TEST_BLOCK DEFECT FIX
  - src/core/src/ElementTypeRegistry.cpp                  # wpf_assembly_of() over the generated table; the literal is_known_type
  - src/core/include/vaml/core/ElementType.h              # wpf_assembly semantics + the RESOLVED marker (no open S1586 pointer)
  - src/core/include/vaml/core/ElementTypeRegistry.h      # is_known_type doc = the literal module-identity test
  - test/unit/ElementTypeTextFamily_s1586_test.cpp        # NEW: 8 cases
  - test/unit/ElementTypeRegistry_s1585_test.cpp          # 8.6 / 8.7 resolved against the filled data
  - test/unit/CMakeLists.txt                              # wired the new TU into vaml-core-tests
  - build/verify_s1586.cmd                                # NEW: codegen audits + audit_s1586.py + the windows-msvc lane
  - build/audit_s1586.py                                  # NEW: checks A-E
  - docs/roadmap.md                                       # S1586 DELIVERED; S1587's IsKnownType pointer corrected; checkpoint last=S1586
  - progress.md                                           # the SPRINT 11di S1586 block + the NAMED remaining coverage-table programme
  - session-context.md                                    # this file
build_status: >-
  windows-msvc: build\verify_s1586.cmd -> GREEN (codegen --check/--audit-sites/--audit-owners/
  --audit-addowner clean; audit-s1586.py A-E OK; msvc-debug build warnings-as-errors clean;
  ctest 4/4 100%, 1488 core cases).
  ubuntu-clang (VM, /mnt/hgfs/VamlPOC): cmake --preset clang-debug + cmake --build --preset
  clang-debug + ctest --preset clang-debug -> 4/4 100%; plus python3 tools/property_id_gen.py
  --check and python3 build/audit_s1586.py -> OK. LINUX_GREEN.
next_step: >-
  S1587 (11di D3) — TextSchema, numeric: implement every WPF member on base-chain walks over
  the element type id (IsValidChild, IsValidSibling, IsFormattingType, IsNonFormattingInline,
  IsParagraphOrBlockUIContainer, IsMergeableInline, IsBlock, IsBreak, AllowsParagraphMerging,
  GetStandardElementType, GetInheritableProperties/GetNonInheritableProperties), consuming
  S1586's is_known_type and accurate bases. NO strings, NO RTTI on any predicate; coverage
  table == the WPF source member count with Path.cs:LINE per row.
notes: >-
  THE DEFECT FOUND BY THIS STEP (pre-existing, silent): manifest_to_info derived TEST_BLOCK
  by scanning the first ABSENT id over the merged owner set. Correct while the product block
  ENDED the id run; the owner-only rows (108..127) continue it and the TEST owners (128..164)
  continue it again, so the union has NO GAP and "first absent" inflated TEST_BLOCK to 256 —
  silently re-banding every TEST owner as a PRODUCT owner (165 "product" owners, not 128).
  Corrected to the S1585 rule over the merged set: walk the DP-owner dense run from 0 (108),
  continue it with the owner-only rows (+20), take next_pow2 => 128.
  ASSEMBLY DATA IS DERIVED, NEVER GUESSED: a type's assembly is the source root that DECLARES
  it; when a name occurs in more than one root the candidate whose DECLARED BASE equals the
  port's class-graph base wins (a source-derived tie-break). 122/128 resolved, ZERO ambiguity.
  The 6 'none' rows (Icon, ObservableCollectionBase, ObservableObject, SinglePageViewer,
  StickyNote, VamlTestSupport) were verified ABSENT BY NAME from all three roots — WPF's
  counterpart is StickyNoteControl, a different name — and each carries the reason in the
  cite column rather than a guess.
  | assertion | result |
  | is_known_type(DEPENDENCY_OBJECT_TYPE) | false (WindowsBase) — the S1585 divergence CLOSED |
  | is_known_type(STRING_CONTENT_TYPE_ID) | false (System.Private.CoreLib, no special case) |
  | is_known_type(UIElement) | true (PresentationCore) |
  | type_count() | VAML_LIMIT + 2 (= 130) |
  | VAML_LIMIT / TEST_BLOCK / DYNAMIC_BASE | 128 / 128 / 256 |
  STILL OPEN inside S1586's coverage-table programme (ENUMERATED in progress.md, binding, never
  a silent backfill): the base-owner DP surface (TextElement 8 / Inline 3 / Block 12), the
  plan-section-5 manifest fixes + the TextBlock re-home, the value types / enum domains /
  FreezableCollection, the FontFamily subtree, the 23 class coverage tables, the
  FrameworkContentElement::text_ phantom destruction, and plan checks 7-13.
  ZERO new locks (ADR-018): the assembly table is immutable static data read by binary search
  on a const noexcept path; registration stays startup-single-threaded. NO MINIMAL REAL.
