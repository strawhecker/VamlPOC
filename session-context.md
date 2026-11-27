# session-context

last_command: implementit (S1576 dep:S1575 - D4: VIEWER-GROWTH(11df) + SURVIVOR;
             sample.s11df.vaml + viewer_growth_11df.h + ViewerGrowth11df_test +
             build/verify_s1576.cmd + build/audit_s1576.ps1 + the consolidated 11df
             SURVIVOR; dual-CI green.)

plan_digest: |
  S1576 (dep:S1575) - D4 the VIEWER-GROWTH + SURVIVOR of the numeric PropertyId
  (Sprint 11df). Proves the numeric (owner16<<16)|slot16 PropertyId
  (S1573/S1574/S1575) did NOT fragment the 11s composite (name, ownerType)
  identity:
  (i)  sample.s11df.vaml: three same-name/different-owner Widths authored
       OWNER-QUALIFIED - Rectangle FrameworkElement.Width=120 ((23<<16)|31),
       Icon Icon.Width=50 ((32<<16)|6), StickyNote StickyNote.Width=90
       ((65<<16)|5) - resolved + rendered through the numeric-id store.
  (ii) viewer_growth_11df.h (ADR-021 seam): retained VamlReader Load + finalize +
       named() resolve; reads each OWNER-QUALIFIED id via the GENERATED
       ::vaml::ids::... anchors; asserts three DISTINCT raws, per-owner values,
       no cross-resolve, and one-object-two-ids (Icon base FrameworkElement.Width
       + own Icon.Width); render-plan via encode_visual_slice.
  (iii) ViewerGrowth11df_test.cpp (vaml-presentation-tests - links presentation +
       tools): LOAD (distinct ids) + RENDER (SolidRect+TextGlyph, no black
       screen) + S222_1 RELOAD (edited Width re-resolves) + S293 --compiled
       PARITY on the SAME doc (compile_to_bytes -> VBamlReader ->
       compare_dual_path all green + per-id identical on S2 text + S7 compiled;
       the S288 DualPathParity).
  (iv) build/verify_s1576.cmd + build/audit_s1576.ps1 (grep audit: sample + seam
       + test exist, seam uses generated anchors not PropertyId::of, no MINIMAL
       REAL); the consolidated 11df SURVIVOR written to progress.md.

files_touched:
  - vaml_viewer/sample.s11df.vaml (NEW: the three same-name/different-owner Widths).
  - vaml_viewer/viewer_growth_11df.h (NEW: ADR-021 consumer seam - run/render plan).
  - test/unit/ViewerGrowth11df_test.cpp (NEW: LOAD/RENDER/RELOAD/parity proof).
  - build/verify_s1576.cmd (NEW: two-lane unified gate).
  - build/audit_s1576.ps1 (NEW: grep-audit, generated-anchors + no MINIMAL REAL).
  - test/unit/CMakeLists.txt (register ViewerGrowth11df_test.cpp in
    vaml-presentation-tests).
  - vaml_viewer/vaml_viewer.vcxproj (ClInclude viewer_growth_11df.h + None
    sample.s11df.vaml).
  - docs/roadmap.md (S1576 [DONE - both CI lanes green]).
  - progress.md (SPRINT 11df SURVIVOR block + checkpoint).
  - session-context.md (this file).

build_status: |
  windows-msvc (preset msvc-debug, /W4 /WX): GREEN - configure clean + build
    warning-as-error clean + ctest 4/4 100% (incl. ViewerGrowth11df 5 cases /
    38 assertions PASS).
  ubuntu-clang (VM /mnt/hgfs/VamlPOC, clang-debug, -Werror): GREEN - configure
    clean + build warnings==0 + ctest 4/4 100%.

next_step: |
  S520 (Sprint 11h - the 3rd-party import/inject seam), which finalizes the
  owner-id block/count-sum allocation the S1574 skeleton proposes. Checkpoint:
  last = S1576, next = S520.

notes: |
  - ZERO new locks (ADR-018). No MINIMAL REAL (property_id_gen.py is permanent
    build-time codegen; the seam + sample are permanent ADR-021 consumer surface).
  - The three ids are integer-distinct by construction ((23<<16)|31, (32<<16)|6,
    (65<<16)|5); the seam additionally proves one object's store holds TWO
    distinct owner-ids (Icon FrameworkElement.Width + Icon.Width) - the
    single-SIMD-compare disambiguation - with the numeric-id store, no string
    lookup.
  - The S2 text + S7 compiled paths resolve the three ids + values IDENTICALLY
    (the S288 DualPathParity on the same doc).
  - The LIVE window display of sample.s11df.vaml stays the [both-apps, not CI]
    on-machine local gate (recorded NO-GAP); the headless seam is the CI half.
