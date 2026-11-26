# session-context

last_command: implementit (S1573 dep:S1572 - D1: the name<->id generator + verifier + reporter;
             permanent build-time codegen; ADDITIVE; dual-CI green.)

plan_digest: |
  S1573 (dep:S1572) - D1 name<->id generator + verifier + reporter. ADDITIVE
  against today string-pair PropertyId (no numeric type yet). A committed,
  reproducible build-time tool: strip // and /* */ comments, find each
  PropertyId::of(, capture balanced ) (multi-line), extract two leading literals;
  assign dense owner_id/slot_id -> raw=(owner_id<<16)|slot_id (owners sorted,
  names sorted); prove injectivity (no alias / sort uniq -d empty); classify
  literal<->literal (auto-rewritable) vs non-literal (reported manual reserved-id
  list); --check regenerates in memory and diffs committed manifest (determinism
  guard, nonzero on drift); --rewrite emits staging transforms only (un-applied).
  NO generated header; NO live call-site edit; numeric rewire is S1574.

files_touched:
  - tools/property_id_gen.py (NEW) - modes --manifest/--report/--rewrite/--check
    (comment-stripping tokenizer, balanced-paren scan, literal-vs-nonliteral
    classify, dense id assignment, injectivity proof, cross-platform determinism
    self-test + static ADDITIVE audits).
  - src/core/generated/property_id_manifest.tsv (NEW, committed) - 396 pairs,
    124 owners; columns owner,name,owner_id,slot_id,raw.
  - src/core/generated/property_id_nonliteral_report.tsv (NEW, committed) - 181
    non-literal sites with scope(product|test); the PRODUCT reserved-id list is
    the short explicit 12-row subset (property_bindable.h:100 #NAME;
    BindingExpression 72/77/84/167/228/411/635; DependencyProperty.cpp:476;
    ObservableObject.cpp:104; PropertyRegistry.cpp:93/103; DualPathParity.cpp:360).
  - src/core/generated/property_id_rewrite.staging.tsv (NEW, committed,
    UN-APPLIED) - 1206 of("X","Y") -> Owner::Name transforms.
  - build/verify_s1573.cmd (NEW) - --check audit + windows-msvc lane.

build_status: |
  windows-msvc (preset msvc-debug, build/verify_s1573.cmd): GREEN - AUDIT-OK,
    configure/build clean (ninja no work: additive, no C++ changed), ctest 4/4.
  ubuntu-clang (VM /mnt/hgfs/VamlPOC, clang-debug): GREEN - python3 --check OK
    (identical 396/181/1206 -> cross-platform deterministic), build clean, ctest 4/4.

next_step: |
  S1573 COMPLETE, dual-CI green. Numeric PropertyId type + generated header +
  live call-site rewire are S1574 atomic landing (consumes property_id_manifest.tsv
  raw values; uses the 12-row product reserved-id list for the non-literal sites).
  No silent backfill: S1574 is a named binding resolution step.

notes: |
  - ADDITIVE only: no C++ file changed; both lanes re-verified from first principles.
  - Comment-strip kills the doc-comment traps (UIElement.cpp:108, FrameworkElement.cpp:24,
    FrameworkElement.h:94, PropertyId.h:43, PropertyRegistry.h:91, BindingExpression.cpp:57,
    property_bindable.h:89) - proven absent from manifest/report.
  - Multi-line call handled (FrameworkElement.cpp:363).
  - ids are ASSIGNED dense (never hashed) -> no birthday risk; 16-bit field bound asserted.
  - --check diff-clean confirms committed artifacts == regeneration (determinism guard).
  - No generated header and no live edit in-tree (staging un-applied).
