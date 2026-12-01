# Sprint 11dh — VBAML codec: string<->numeric at rest (char-array, version-robust) — S1583 + S1584 DONE

last_command: implementit uninterrupted
plan_digest: >
  Plan rev 7 (+ final gate). Storage mode FINALIZED = uniform CHAR-ARRAY: the persisted .vbaml
  stores authored NAMES (schema string table) resolved to numeric ids at LOAD via the S1578_7
  codec; runtime model numeric-only; NO wire change (version stays 1). Delivered:
  S1583 — RoutedEvent::find (pure, non-minting) + ensure_known_routed_events(); VamlReader::
  BindEvents now resolves EVERY registered routed event via find (deletes the six-name hardcode;
  beyond-six events attach) and a declared-but-unregistered event FAILS CLOSED as the new
  VamlReaderError::UnknownEvent (was a silent skip); VBamlReader Strand B binding-target strictness
  (unknown {Binding} target -> VBamlError::UnknownProperty at load); classifier precedence pinned
  DIRECTIVE -> PROPERTY -> EVENT on BOTH readers; UTF-8 byte-exact passthrough; Schema::events /
  EventToken recorded as forward MINIMAL REAL tokens (kept so the wire bytes are unchanged).
  S1584 — build/verify_s11dh.cmd gate; viewer_growth_11dh.h + sample.s11dh.vaml +
  ViewerGrowth11dh_test.cpp (compiled char-array blob reads the SAME numeric identity/values as the
  S2 text path, incl. Slider.Delay vs RepeatButton.Delay distinct ids, + renders). Docs reconciled
  (roadmap 11dh NOTE + progress SURVIVOR). NO-GAP: compile-time DP-name existence validation is a
  NAMED deferral to 11h (the live identity set is dynamic; a manifest-time reject is a false negative).
files_touched:
  - src/core/include/vaml/core/RoutedEvent.h        (find decl + ensure_known_routed_events decl)
  - src/core/src/RoutedEvent.cpp                     (find impl + ensure_known_routed_events impl)
  - src/core/include/vaml/core/VamlReader.h          (UnknownEvent enum + BindEvents doc)
  - src/core/src/VamlReader.cpp                      (BindEvents find-based + UnknownEvent; property-first Strand C)
  - src/tools/src/VBamlReader.cpp                    (property-first Strand C + literal strand; binding-target strictness Strand B)
  - src/tools/include/vaml/tools/vbaml/VbamlSchema.h (Schema::events/EventToken MINIMAL REAL sentinel; no wire change)
  - vaml_viewer/viewer_growth_11dh.h                 (NEW: char-array-at-rest dual-path parity seam)
  - vaml_viewer/sample.s11dh.vaml                     (NEW: the sample)
  - test/unit/EventCodec_s1583_test.cpp              (NEW: core event-axis pins)
  - test/unit/VBamlCodec_s1583_test.cpp              (NEW: tools char-array/binding/UTF-8/round-trip pins)
  - test/unit/ViewerGrowth11dh_test.cpp              (NEW: presentation dual-path parity + render)
  - test/unit/CMakeLists.txt                          (wire the 3 new TUs)
  - build/verify_s11dh.cmd                            (NEW: cumulative 11dh gate, both-lane)
  - docs/roadmap.md                                   (Sprint 11dh NOTE: storage finalized + design)
  - progress.md                                       (SPRINT 11dh SURVIVOR)
  - session-context.md                                (this block)
build_status: >
  GREEN both lanes FROM FIRST PRINCIPLES on the FINAL files. windows-msvc (build/verify_s11dh.cmd,
  exit 0): --check 545 pairs, --check-owner-maps 314 rows, --audit-addowner K=0, --gate-no-string OK,
  char-array-at-rest assertion OK, test TUs present, configure clean, build warning-as-error clean
  (588 targets), ctest 4/4 100%. ubuntu-clang (/mnt/hgfs/VamlPOC, clang-debug): BUILD_EXIT=0 (588
  targets, 0 errors/warnings), ctest 4/4 100%. New suites: EventCodec 4 cases, VBamlCodec 6 cases,
  ViewerGrowth11dh 4 cases - all pass (core 1431, tools 111, presentation 298 case totals).
next_step: >
  11dh S1583 + S1584 DONE (dual-CI green). Standing outstanding: commits (commitit is driver-seat
  only; none made). Named NO-GAP deferral: compile-time DP-name existence validation owned by 11h.
  Resume the next roadmap token after the 11dh checkpoint.
notes: >
  ZERO new locks (ADR-018). NO wire change (version=1; sidecars/embedded spans/ S282 golden untouched).
  Schema::events/EventToken KEPT as forward MINIMAL REAL (deleting them would change the wire bytes).
  classify precedence directive->property->event pinned on both readers. No git commands, no commits.
