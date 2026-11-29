# session-context (S1580)

## RUN — S1505 (dep:S1582) D1 — TextBox/RichTextBox re-based onto TextBoxBase — GREEN both lanes (PARTIAL: D1 core slice; clean-stop at green boundary)
last_command: implementit — S1505 autonomous. Clean-stop at GREEN boundary (execution-budget boundary), per directive (not a question, not a blocker).
plan_digest: D1 core slice landed: `class TextBox final : public TextBoxBase` and `class RichTextBox final : public TextBoxBase` (WPF TextBox.cs / RichTextBox.cs) + TextBoxBase.h includes; `--bases` re-derived the manifest base column TextBox/RichTextBox -> TextBoxBase (owner 91, base Control); `--emit`/`--check` OK (414 pairs, acyclic, root-terminating). Dual-lane green. D2 ground truth captured from Primitives/TextBoxBase.cs: 20 DPs (IsReadOnly[AddOwner TextEditor, Inherits] / IsReadOnlyCaretVisible / AcceptsReturn[AddOwner KeyboardNavigation] / AcceptsTab / HorizontalScrollBarVisibility[AddOwner ScrollViewer, default Hidden] / VerticalScrollBarVisibility[AddOwner ScrollViewer, Hidden] / IsUndoEnabled[true] / UndoLimit[validate >= -1] / AutoWordSelection[false] / SelectionBrush / SelectionTextBrush / SelectionOpacity / CaretBrush / IsSelectionActive[attached RO key] / IsInactiveSelectionHighlightEnabled) + 2 routed events (TextChanged Bubble / SelectionChanged Bubble) + ctor CoerceValue(HorizontalScrollBarVisibility).
files_touched: src/core/include/vaml/core/TextBox.h (re-base + TextBoxBase.h include); src/core/include/vaml/core/RichTextBox.h (re-base + de-duped include); src/core/generated/property_id_manifest.tsv (base column via --bases); generated artifacts via --emit.
build_status: GREEN both lanes from first principles. --check OK: 414 pairs (293 product/121 test), N_vaml=93, acyclic root-terminating. windows-msvc 100% 4/4; ubuntu-clang (VM /mnt/hgfs/VamlPOC) 100% 4/4.
next_step: RESUME S1505 — finish D1 (re-base FlowDocumentScrollViewer : Control, DocumentViewerBase : Control, DocumentViewer : DocumentViewerBase) then D2 (TextBoxBase 20-DP + 2-event owner surface) -> D3 read-only-key seam -> D4 TextBox own surface -> D5 RichTextBox + Document + OverrideMetadata AcceptsReturn=true (flips the [token S1505a+S1505e]) -> D6 FlowDocumentScrollViewer 15-DP -> D7 TextBlock -> D8 registration reorg -> D9 codegen -> D10 phantom purge -> D11 tests+gate. RichTextBox.AcceptsReturn token still [GATED S1505a+S1505e].
notes: ctest under a cygwin PATH resolves a foreign ctest and mangles Windows exe paths (BAD_COMMAND) -> run ctest only after prepending the VS CMake bin (as verify_s1581.cmd does). This is a PARTIAL S1505 (D1 core only) — do NOT mark S1505 DONE. No commits (commitit outstanding). ZERO new locks.

## RUN — S1582 (dep:S1581) D6 — gate + records + DONE annotations — GREEN both lanes
last_command: implementit — S1582.
plan_digest: S1582 (D6). (1) build/verify_s11dg.cmd — cumulative 11dg gate (codegen --check/--audit-sites/--audit-owners/--audit-addowner/--audit-alias-surface/--verify-citations + the NO-STRING-INTERFACE gate + the S1581 D5 TU + windows-msvc). (2) DONE annotations: S1574=codegen EXTENDED BY 11dg (S1579); S800-registry=Register semantics SUPERSEDED BY 11dg (S1577); ADR-022=amended AddOwner=shared identity (ADR-LOG:381); 11ch=use the AddOwner seam (11dg). (3) no-string-interface gate codified. (4) SURVIVOR + checkpoint.
files_touched: build/verify_s11dg.cmd (new); docs/roadmap.md (S800/S1582/11ch annotations); docs/adr/ADR-LOG.md (ADR-022 already amended at 381 — confirmed, no edit); docs/progress.md (SURVIVOR appended); session-context.md.
build_status: GREEN both lanes from first principles. verify_s11dg.cmd: --check 414 pairs (293 product/121 test) N_vaml=93; --audit-addowner K=0 S=24; --audit-alias-surface OK; --verify-citations 620 OK; NO-STRING-INTERFACE gate OK; windows-msvc 4/4; ubuntu-clang (VM) configure+build+ctest 4/4.
next_step: S1505 (resumes, dep:S1582) — text-family segmentation; S1505a TextBoxBase re-base flips the RichTextBox.AcceptsReturn token [S1505a+S1505e] green.
notes: ADR-022 already carried the AddOwner=shared-identity amendment (ADR-LOG.md:381) — confirmed, no edit. S1574 already annotated (roadmap 4409/4445). verify_s11dg.cmd is cumulative (S1574→S1582). ZERO new locks (ADR-018). No commits.

## RUN — S1581 (dep:S1580) D5 — AddOwner_s11dg_test.cpp + text-trio declarer promotion — GREEN both lanes
last_command: implementit — S1581-A (codegen) + S1581-B (D5 test) + S1581-C (records). Driver picked (B) narrow-to-text-trio at the R1 magnitude gate (561 blocked rows NOT closeable in a test step; tokened to control sprints per roadmap:4449).
plan_digest: (A) promoted (TextBlock,TextWrapping) to a committed manifest pair (slot 4 raw 0x00460004) and RETIRED the TextBox distinct TextWrapping/TextAlignment/TextDecorations registrations (ElementDpFidelity.cpp) into AddOwner aliases of TextBlock/Block/Inline (property_id_addowner.tsv +3, cites TextBox.cs:576/743/920). (B) new test/unit/AddOwner_s11dg_test.cpp (4 cases / 32 assertions): round-trip declarer<->secondary same slot; FromName(TextWrapping,TextBox)==TextBlock id + owner()==declarer; no fragmentation; Register dup throws; same-name/diff-owner distinct; B3; ZERO-DEBT static_assert. RichTextBox AcceptsReturn clause bound [token S1505a + S1505e]. (C) re-baselined DpFidelity_s11k9 (+ensure_all before TextBox dp_exists) + WrapPanel_test (21->24); build/verify_s1581.cmd.
files_touched: src/core/generated/property_id_manifest.tsv (+1 row TextBlock/TextWrapping/70/4/4587524); src/core/src/ElementDpFidelity.cpp (retire 3 TextBox guards); src/core/generated/property_id_addowner.tsv (+3 alias rows); generated artifacts via --bases/--emit; test/unit/AddOwner_s11dg_test.cpp (new); test/unit/CMakeLists.txt (+1); test/unit/DpFidelity_s11k9_test.cpp (re-baseline); test/unit/WrapPanel_test.cpp (21->24); build/verify_s1581.cmd (new); docs/roadmap.md; session-context.md; progress.md.
build_status: GREEN both lanes from first principles. --check OK 414 pairs (293 product/121 test), N_vaml=93; --audit-owners OK; --audit-addowner N=620 C=33 K=0 S=24. windows-msvc 100% 4/4; ubuntu-clang (VM shared folder) 100% 4/4. S1581 D5 4 cases / 32 assertions pass.
next_step: S1582 (dep:S1581) — D6 gate build/verify_s11dg.cmd + records + DONE annotations; checkpoint last=S1582, next=S1505 (resumes, dep:S1582). RichTextBox shared-AcceptsReturn flips green at S1505e (dep:S1582). The 561 owner-blocked rows = coverage backlog tokened to control sprints (11bo/11br/11bu/S1505*/S1523/S1572).
notes: --manifest is a POST-REWRITE FOOTGUN (build_assignment uses PropertyId::of sites = 0 post-rewrite -> would WIPE the committed 413-row table); do manifest promotions by editing the committed TSV + --bases/--emit/--check. owner_id_of FAILS CLOSED for unknown owners (synthetic Register owners must be in the owner manifest) -> D5 used real TextBlock/Control owners. "Text" is content (not a DP); FontSize/Control needs a TextBlock ctor to trigger the 11j-5 shared bundle. --bases/--emit/--check are MUTUALLY EXCLUSIVE flags (run separately). ZERO new locks (ADR-018). No commits.

## RUN — S1580_3 slice 2: KeyboardNavigation.BringIntoViewOnFocusChange (E1) — GREEN both lanes
last_command: implementit ("carry on") — OverrideMetadata axis, E1 entry
plan_digest: Added E1 declarer DP KeyboardNavigation.BringIntoViewOnFocusChange (attached, Int32 default 1=true, no flags, bool-validated) — WPF KeyboardNavigation.cs:281/288. Declarer-only (no alias) => no CHECK-P1-1 collide. Verified Popup.StaysOpen already Int32(1) WPF-true; ContextMenu.StaysOpen aliases it (no change). Remaining absent OverrideMetadata DPs: WrapPanel.Default{H,V}ContentAlignment + full BringIntoView consumer (need wiring, NO-GAP).
files_touched: src/core/generated/property_id_manifest.tsv (+1 row 90/1/5898241); src/core/src/ElementDpFidelity.cpp (+registration near AcceptsReturn); regenerated artifacts via --emit.
build_status: GREEN. --check OK (413 pairs, N_vaml=93); --audit-owners OK. windows-msvc 4/4; ubuntu-clang 580/580 + ctest 4/4.
next_step: S1580_3 remaining — MenuItem.Background/Foreground=MenuTextBrush & ToolBar.Orientation=Vertical+AffectsMeasure (verify candidate status + distinct-pair ownership => seedable vs retire-before-alias); WrapPanel Default*ContentAlignment greenfield; then S1580_4..7.
notes: pre-slice manifest backup at build/_bk_manifest_s1580_3.tsv.


## RUN (latest) — S1580_3 OverrideMetadata slice 1: Viewbox rich override — GREEN both lanes

last_command: implementit ("carry on") — S1580_3 OverrideMetadata axis (slice 1)
plan_digest: filled the rich OverrideMetadata for Viewbox (C6 path): Stretch default
  None(0)->Uniform(2)+AffectsMeasure (Viewbox.cs:240); StretchDirection UpOnly(0)->Both(2)
  +AffectsMeasure (Viewbox.cs:501); Image.StretchDirection inherits Both(2)+AffectsMeasure.
  PropertyFlags ALREADY == WPF FrameworkPropertyMetadataOptions set (no new WPFFlags type);
  DependencyProperty::OverrideMetadata already implements validate+Merge+Seal.
files_touched: src/core/include/vaml/core/detail/ElementDetail.h (register_viewbox_properties
  Stretch+StretchDirection defaults+flags); src/core/src/ElementDpFidelity.cpp (Viewbox+Image
  StretchDirection defaults+flags); test/unit/OverrideMetadata_s1580_test.cpp (new parity test);
  test/unit/CMakeLists.txt (wire test).
build_status: GREEN. windows-msvc 100% 4/4; ubuntu-clang 100% 4/4. Tooling gates unchanged
  (--check N_vaml=93, --audit-addowner K==0, --audit-owners OK from the S1580_1.b run).
next_step: S1580_3 remaining OverrideMetadata entries — MenuItem Background/Foreground
  =MenuTextBrush; ToolBar Orientation=Vertical+AffectsMeasure; ContextMenu StaysOpen=true;
  WrapPanel DefaultHorizontal/VerticalContentAlignment=Stretch+AffectsMeasure; KeyboardNavigation
  BringIntoViewOnFocusChange=true; then AddOwner-only group E1/E3 (KeyboardNavigation
  IsTabStop/TabIndex, TextElement.Font*, Block.Padding, Inline.TextDecorations/TextEffects,
  TextBlock.LineHeight/LineStackingStrategy) — several are collide (retire-before-alias), gated
  by the composite-identity alias model extension already landed.
notes: Viewbox None->Uniform default is WPF-faithful; no corpus test relied on the old default.

## RUN (latest) — S1580_1.b + S1580_3 alias-seed landed; both lanes GREEN

last_command: implementit ("carry on") — executed the combined S1580_1.b + minimal
  S1580_3 unit (the atomic interlock: promoting owners makes 14 alias candidates
  seedable, so the owner promotion + alias seeding must land together).
plan_digest: promoted Block/Inline/KeyboardNavigation/TextBoxBase/TextElement to DP
  owners (ids 88..92 APPENDED; existing 0..87 untouched, dense <TEST_BLOCK 128); added
  their D1 DP declarations; seeded the 14 seedable AddOwner aliases; fixed a Rule-3
  composite-identity bug in the codegen (alias-anchor cross-check keyed by name ->
  (name,secondary), so Panel.Background and TextElement.Background coexist).
files_touched:
  - src/core/generated/property_id_manifest.tsv      (+16 owner/D1 rows, ids 88..92)
  - src/core/generated/property_id_addowner.tsv      (+14 seed rows, cites = candidates)
  - src/core/src/ElementDpFidelity.cpp               (D1 (void)Register block, 5 owners)
  - src/core/src/PropertyAddOwnerRegistration.cpp    (ensure_all calls vaml_run_dp_fidelity_closure first)
  - tools/property_id_gen.py                         (Rule-3 anchor check: name -> (name,secondary))
  - test/unit/PropertyIdNumeric_s1574_test.cpp       (VAML_LIMIT 88 -> 93)
  - test/unit/PropertyIdHolds_s1575_test.cpp         (last product owner WrapPanel -> TextElement)
  - test/unit/WrapPanel_test.cpp                     (apply total 7 -> 21)
build_status: GREEN both lanes from first principles.
  --check OK: 412 pairs (291 product/121 test), N_vaml=93 TEST_BLOCK=128 DYNAMIC_BASE=256.
  --audit-addowner: N=620 C=35 K=0 S=21 (every seedable candidate seeded).
  --audit-owners: OK (every product pair registered or referenced).
  windows-msvc: 100% tests passed 4/4. ubuntu-clang: 579/579 built, ctest 4/4.
next_step: S1580_3 FULL metadata axis (OverrideMetadata E1/E3 entries + AffectsRender/
  Inherits flag content for the supplied aliases), then S1580_4 C1 read path (IsSet
  authoritative, InsertInheritedValue getDefault), S1580_5 parity TU, S1580_6 closure
  audit, S1580_7 refactor gate.
notes: id space dense 0..92. TextElement base = FrameworkContentElement (root-terminating,
  parent_of acyclic). Alias apply is @WrapPanel ctor (unchanged design; ensure_all now
  forces the fidelity closure so direct-call tests see declarers). gen.py now models
  same-name/multi-declarer composites per Rule 3. No commits made.

## RUN (prior) — S1580_2 SystemColors/SystemFonts substrate landed; both lanes GREEN

last_command: implementit — full S1580 demanded by driver ("Full, nothing less"). This pass
  landed the SAFE, source-faithful slice: the REAL SystemColors + SystemFonts default substrate
  (S1580_2's declared deliverable / the D1-default prerequisite the prior REVISED note said was
  "absent (author = S1580_2)"), wired + tested + dual-lane green. The atomic S1580_1.b owner
  promotion/renumber unit did NOT land (see next_step / notes for why a single no-git-revert
  autonomous pass cannot complete it safely).

plan_digest: >-
  Delivered: src/core/include/vaml/core/SystemColors.h (full Win32 @96dpi classic palette:
  ControlText/Info/MenuText/Window/Highlight/... colors + the …Brush accessors the plan consumes,
  InfoBrush = #FFFFFFE1) + SystemFonts.h (Segoe UI 12pt MessageFont/ThemeMessageFont/Caption/Menu/
  Status/Icon metrics; weight/style/stretch = 0 Normal per the S206 Int32 convention). Both
  header-only constexpr value providers in vaml-core (ADR-011 held: Color/Brush are core data; no
  render coupling; ZERO locks ADR-018). Test: test/unit/SystemResources_s1580_test.cpp wired into
  vaml-core-tests. Both tagged [MINIMAL REAL] … RESOLVED BY S1580_2 (removed at this step).
  NOT landed: S1580_1.b (promote TextElement/Block/Inline + KeyboardNavigation/TextBoxBase to
  owners; D1 registrations; renumber 88->93; retire-then-alias the 7 colliding pairs; rewrite
  property_id_addowner.tsv; regenerate + --check + --audit-addowner K==0). This is the atomic unit
  every later S1580 step depends on and it is NOT safely completable in one pass here.

files_touched:
  - src/core/include/vaml/core/SystemColors.h        (NEW; real SystemColors substrate)
  - src/core/include/vaml/core/SystemFonts.h         (NEW; real SystemFonts substrate)
  - test/unit/SystemResources_s1580_test.cpp         (NEW; verifies both)
  - test/unit/CMakeLists.txt                          (wire the new test into vaml-core-tests)
  - session-context.md

build_status:
  windows-msvc: GREEN — build clean, ctest 4/4 (new S1580_2 test compiles + passes)
  ubuntu-clang: GREEN — native ~/VamlPOC (rsync from /mnt/hgfs/VamlPOC), build clean, ctest 4/4
  (both run from first principles this session; not assumed)

next_step: |
  S1580_1.b remains the blocking foundation. It is a codegen+code ATOMIC unit and CANNOT be
  partially applied without leaving the tree non-buildable, AND it cannot be safely completed in
  a single autonomous pass under the standing constraints (no git commands -> no revert; the
  manifest is hand-maintained post-S1574 so adding 5 owners renumbers all 88->93 product owners +
  regenerates every artifact). Recommended safe route (needs a dedicated pass):
    (1) Author a manifest-regeneration helper (tools/_s1580_1b_manifest.py): read committed
        manifest, insert Block/Inline/KeyboardNavigation/TextBoxBase/TextElement as product owners
        (dense id reassignment), add the D1 DP pairs, REMOVE the 7 retired secondary pairs
        (Control.FontSize, TextBlock.FontSize, Foreground@Icon/Label/TextBlock, FontFamily@Control,
        FontWeight@TextBlock, Background@Control/InkCanvas, Padding@Border/Control,
        AcceptsReturn@TextBox/RichTextBox), preserve (owner,name)->slot by name.
    (2) Author D1 registrations: give TextElement/Block/Inline VAML_CORE_EXPORT + DP Register
        (TextElement.FontSize/Foreground/Background/FontFamily/FontStyle/FontStretch/FontWeight;
        Block.LineHeight/LineStackingStrategy/Padding/TextAlignment/IsHyphenationEnabled; use the
        now-present SystemFonts/SystemColors for defaults). KeyboardNavigation.AcceptsReturn(false)
        (attached), TextBoxBase.AutoWordSelection(false) + AddOwner(AcceptsReturn, none).
    (3) Re-home the 7 collision sets to AddOwner aliases (property_id_addowner.tsv rows +
        the metadata factory in PropertyAddOwnerRegistration.cpp); remove the secondary Register()s.
    (4) --emit + --bases + --check + --audit-addowner (K==0) + dual-lane green.

notes:
  - The driver answered the scoping question with "Full, nothing less" (Rule 4 maximalism). A
    genuinely full S1580 (S1580_1.b renumber + S1580_2 metadata model + S1580_3 AddOwner/Override
    axes + S1580_4 C1 read path + S1580_5 parity TU + S1580_6 closure audit + S1580_7 gate) is a
    multi-pass effort; this pass delivered the highest-value safe slice (the SystemColors/SystemFonts
    substrate) GREEN on both lanes and did NOT risk the confirmed-green baseline with an unreverting
    half-renumber. NO fake green: the substrate is real + verified; the renumber is honestly OPEN.
  - WPF source IS present at E:\GitRepos\wpf (Rule 2 audits possible). SystemColors/SystemFonts in
    WPF resolve via GetSysColor/SystemParametersInfo at runtime, so the faithful @96dpi DEFAULT is
    the classic Win32 palette + Segoe UI 12pt (authored here, cited in the headers).
  - The SystemColors `…Brush()` accessors return Color (VAML brushes are core data resolved at the
    resource layer) — keeps this substrate render-decoupled (ADR-011) and reusable by S1580_3b.
  - Existing Control.FontSize default 12.0 already equals SystemFonts::MessageFontSize(); S1580_1.b
    can source it from SystemFonts now instead of the literal.

---

# session-context (S1580) — run: S1580_1.b attempt → verified interlock → rolled back GREEN

last_command: implementit (carry on) — S1580_1.b owner-promotion attempt, then rollback to green baseline.
plan_digest: S1580 rev5. This run executed the S1580_2 *substrate* slice (kept) and *attempted* the
  atomic S1580_1.b owner-promotion unit, which the live tooling PROVED inseparable from S1580_3.
files_touched:
  KEPT (green): src/core/include/vaml/core/SystemColors.h, SystemFonts.h (real WPF-default substrate);
    test/unit/SystemResources_s1580_test.cpp; test/unit/CMakeLists.txt (wired the test).
  REVERTED (byte-restored from build/_s1580_1b_backup): src/core/src/ElementDpFidelity.cpp,
    src/core/generated/property_id_manifest.tsv; generated artifacts re-emitted to the EXACT committed state
    (`--check OK: 396 pairs / 275 product / 121 test, N_vaml=88, TEST_BLOCK=128`). Transient helper deleted.
build_status: GREEN both lanes, from first principles —
  · windows-msvc (preset msvc-debug): 578/578 built, ctest 4/4 passed.
  · ubuntu-clang (native ~/VamlPOC via rsync from /mnt/hgfs/VamlPOC): 579/579 built, ctest 4/4 passed.
next_step (S1580_1.b+S1580_3 as ONE combined pass — they CANNOT be split):
  1) Append owners Block=88, Inline=89, KeyboardNavigation=90, TextBoxBase=91, TextElement=92 (dense, <128).
     Base column: TextElement='FrameworkContentElement' (verified graph base), Block/Inline='TextElement',
     TextBoxBase='Control', KeyboardNavigation=''. Pairs (name→owner, type, default):
       TextElement: FontSize(Double,12.0) Foreground(Brush,black) Background(Brush,black)
         FontFamily(String,"") FontStyle(Int32,0) FontStretch(Int32,0) FontWeight(Int32,0);
       Block: LineHeight(Double,0.0) LineStackingStrategy(Int32,0) Padding(Thickness{})
         TextAlignment(Int32,0) IsHyphenationEnabled(Int32,0);
       Inline: BaselineOffset(Double,0.0) TextDecorations(String,"");
       KeyboardNavigation: AcceptsReturn(Int32,0); TextBoxBase: AutoWordSelection(Int32,0).
  2) Register with `(void)DependencyProperty::Register(...)` in ElementDpFidelity.cpp (fires the codegen scan).
  3) `--bases` → `--emit` → seed the 14 now-seedable aliases in property_id_addowner.tsv (exact meta+cite in
     src/core/generated/addowner_candidates.tsv). The 14: KeyboardNavigation.AcceptsReturn→TextBoxBase(none);
     TextElement.Background→TextBlock(supplied); FrameworkElement.FlowDirection→Block(none)+→Inline(none);
     TextElement.FontFamily→Page(none)+→TextBlock(none); TextElement.FontSize→Page(none);
     TextElement.FontStretch/FontStyle/FontWeight/Foreground→Control(supplied); TextElement.Foreground→Page(none);
     Block.Padding→TextBlock(supplied); Inline.TextDecorations→TextBlock(supplied).
  4) S1580_3 CONTENT: extend the production `AddOwnerMetadataFactory` (PropertyAddOwnerRegistration) to supply
     metadata for the 7 new `supplied` rows (else runtime `apply_addowner_binding` throws PRESENCE mismatch).
  5) `--check` (CHECK-P1-1 seeding must be 0), `--addowner-unbound==0`, then dual-lane build.
notes:
  · VERIFIED INTERLOCK: the moment TextElement/Block/Inline become declarer owners, `--check` CHECK-P1-1 flags
    14 SEEDABLE candidates (e.g. TextElement.FontSize→Page, Block.Padding→TextBlock). Seeding the `supplied`
    ones requires real AddOwner metadata-factory CONTENT = S1580_3's machinery. So the plan's "S1580_1.b deps:
    none" is incorrect against the live tooling; S1580_1.b and S1580_3 are ONE atomic unit. Splitting it either
    leaves --check red (14 unseeded) or crashes the factory at startup — both forbid a green ✅.
  · Tooling facts (correct, differ from older plan text): codegen = tools/property_id_gen.py; manifest =
    src/core/generated/property_id_manifest.tsv; artifacts = src/core/include/vaml/core/generated/; the colliding
    pairs (Control.FontSize, Control.FontFamily, TextBlock.FontSize/Foreground/FontWeight, Border.Padding,
    Control.Background, Panel.Background …) are the K "collide" bucket — correctly deferred to S1580_3
    (retire-before-alias), NOT part of the 14.
  · Substrate (SystemColors/SystemFonts) was authored as real WPF defaults (Info=#FFFFFFE1, Segoe UI 12pt) — that
    part of S1580_2 is real and green and stands.

---

# session-context (S1580) — end of Increment A

last_command: implementit — Increment A complete; B sub-step 1 deferred (clean stop, decision (A) locked)

plan_digest: >-
  S1580 D4 (shared declarations) + C1 (Get -> GetMetadata(runtimeType)).
  Increment A landed: DependencyObject::owner_type_id() (virtual, returns OwnerID{PARENT_OF_ROOT})
  + GetEffectiveValue/Set default resolution -> globalDp->GetMetadata(owner_type_id()).
  Behaviour-preserving (root -> declarer metadata_); proven by green suites.
  Decision (A) locked: next pass authors the AddOwner metadata factory from cited WPF lines, then
  aggregator + apply_addowner_bindings() as ONE edit->build unit (supplied rows throw without a
  factory, D5, so factory/build/apply cannot be split). No phantom factory, no phantom aggregator.

files_touched:
  - src/core/include/vaml/core/DependencyObject.h   (owner_type_id() declaration)
  - src/core/src/DependencyObject.cpp               (owner_type_id() definition + 2 read-path swaps)
  - src/core/include/vaml/core/KeyboardNavigation.h (1a; MINIMAL REAL -> S1580_1b)
  - src/core/include/vaml/core/TextBoxBase.h + src/core/src/TextBoxBase.cpp (1a; sole real class, Branch C)
  - src/core/CMakeLists.txt                         (1a wiring)
  - session-context.md

build_status:
  windows-msvc: GREEN — 577 targets, ctest 4/4, codegen --check 88 owners artifacts==manifest
  ubuntu-clang: GREEN — native FS ~/VamlPOC, 577 targets, ctest 4/4

next_step: |
  Next pass executes 1->5. Steps 2+3+4 are ONE edit->build unit (factory must exist before apply;
  apply_addowner_bindings() throws on a supplied row with no factory). Raw output pasted; no asserted reads.

  1. LOCATE (real Get-ChildItem, not guessed paths) and capture raw metadata bodies:
       Border.cs / Page.cs / ToolBarTray.cs : BackgroundProperty = Panel.BackgroundProperty.AddOwner(...)
       WrapPanel.cs : OrientationProperty = StackPanel.OrientationProperty.AddOwner(...) -> default Horizontal

  2. AUTHOR set_addowner_metadata_factory(...) with those bodies: real flags/defaults; WrapPanel->Horizontal;
     Border/Page/ToolBarTray Background = Panel.Background default + cited flags.
     NO no-op factory (would keep WrapPanel Vertical = silent fidelity bug, forbidden).

  3. BUILD ensure_all_element_properties_registered() from the PASTED ensure list (root->leaf).
     Minimum for 7/0 = owners in the committed rows + base chains:
       Panel / Border / Page / ToolBarTray / StackPanel / WrapPanel / Popup / ContextMenu / Viewbox / MediaElement (~10).
     Grow-able: gains TextElement/Block/Inline/KeyboardNavigation/TextBoxBase at the renumber.
     Call apply_addowner_bindings() exactly once, immediately after it.

  4. VERIFY raw:
       ApplyReport == 7 applied, 0 declarer_not_registered (non-zero skip = registration-order bug, fail).
       WrapPanel.Get(Orientation)==Horizontal AND StackPanel.Get(Orientation)==Vertical.
       Border/Page/ToolBarTray.Get(Background) resolve Panel default with cited flags.
       If a test asserts WrapPanel Vertical -> fix to Horizontal (correct WPF change, not falsification).
       Both lanes green.

  5. RENUMBER (B) with binder live+proven: declarers + retire->alias + ordering graph + VAML_OWNER_TYPE macros
     + S1580_3b override axis (29 rows incl. FrameworkElement seed). Dual-lane green.

notes:
  - File tools resolve RELATIVE paths to E:\GitRepos\VamlPOC\vaml_viewer (decoy). ALWAYS use ABSOLUTE
    E:\GitRepos\VamlPOC\... for writes. (A stray decoy tree exists at vaml_viewer\src from an earlier slip;
    harmless, not in build.)
  - read_file silently returns empty on some files -> use Get-Content/findstr and PASTE raw. No asserted reads (Rule 2).
  - hgfs build segfaults; ubuntu lane builds on native ~/VamlPOC via rsync from /mnt/hgfs/VamlPOC.
  - apply_addowner_bindings() no-arg reads the committed generated table; supplied rows need a factory (else throw, D5).
  - 7 committed AddOwner rows: 4 supplied (Background Panel->{Border,Page,ToolBarTray}; Orientation StackPanel->WrapPanel),
    3 none (StaysOpen Popup->ContextMenu; Stretch Viewbox->MediaElement; StretchDirection Viewbox->MediaElement).

---

# ==========================================================================
# S1580_1.0 - WrapPanel WPF remediation (FULL WrapPanel.cs port) - DONE
# (APPENDED; the Increment-A record above is preserved. This is S1580_1's FIRST
#  declared sub-item; NOT a stray backfill. Source-wins: full port, NOT a rename.)
# ==========================================================================

last_command: implementit S1580_1.0 - retire the phantom WrapDirection; author the
  real WPF WrapPanel DP set (Orientation = AddOwner(StackPanel.Orientation),
  ItemWidth, ItemHeight) + the FULL WrapPanel.cs Measure/Arrange port + the
  AddOwner apply unit (production factory + ensure_all + apply) it depends on.

plan_digest: WPF WrapPanel.cs ground truth (E:\GitRepos\wpf ...\Controls\WrapPanel.cs):
  * OrientationProperty = StackPanel.OrientationProperty.AddOwner(typeof(WrapPanel),
      new FrameworkPropertyMetadata(Horizontal, AffectsMeasure, OnOrientationChanged)) :132-138
  * ItemWidth/ItemHeight = Register(..., typeof(double), typeof(WrapPanel),
      new FrameworkPropertyMetadata(NaN, AffectsMeasure), ValidateValueCallback(IsWidthHeightValid)) :74-127
  * IsWidthHeightValid :65-69 ; MeasureOverride :210-266 ; ArrangeOverride :271-327 ;
    arrangeLine :329-350 ; UVSize :174-204. Transcribed 1:1: UV-size line packing,
    the "wider than constraint => own line" branch, childConstraint =
    (ItemWidth|constraint.W, ItemHeight|constraint.H). (The accepted plan's "rename,
    keep Infinite basis" was REJECTED per Rule 4 - source wins; declaring
    ItemWidth/ItemHeight without consuming them in Measure/Arrange is the forbidden
    declared-but-ignored phantom.)

files_touched:
  - src/core/generated/property_id_manifest.tsv        WrapPanel WrapDirection -> ItemWidth(87,0,5701632) + ItemHeight(87,1,5701633)
  - src/core/include/vaml/core/detail/ElementDetail.h   register_wrappanel_properties -> ItemWidth/ItemHeight (Double NaN, AffectsMeasure, validate=is_width_height_valid); + inline is_width_height_valid (WPF IsWidthHeightValid); WrapDirection retired
  - src/core/include/vaml/core/WrapPanel.h              FULL rewrite: set_orientation/orientation, set_item_width/item_width, set_item_height/item_height; owner_type_id()->OwnerIDS::WrapPanel override
  - src/core/src/WrapPanel.cpp                          FULL rewrite: UVSize + MeasureOverride + ArrangeOverride + arrange_line (WrapPanel.cs port); ctor calls ensure_all_element_properties_registered()
  - src/core/include/vaml/core/PropertyAddOwnerBindings.h  declared ensure_all_element_properties_registered()
  - src/core/src/PropertyAddOwnerRegistration.cpp       NEW: production AddOwner metadata factory (Orientation=>Horizontal+AffectsMeasure; Background secondaries=>declarer metadata via without_default) + ensure_all (registers Panel/StackPanel/Popup/Viewbox/WrapPanel declarers, installs factory, apply once)
  - src/core/CMakeLists.txt                             added PropertyAddOwnerRegistration.cpp
  - src/core/generated/property_id_rewrite.staging.tsv  regenerated (0 literal sites)
  - src/core/include/vaml/core/generated/*              regenerated by --emit (WrapDirection gone; ids_WrapPanel ItemWidth/ItemHeight; PropertyConstants WrapPanel::Orientation = StackPanel alias)
  - test/unit/WrapPanel_test.cpp                        WrapDirection->Orientation; measure-basis corrected to CONSTRAINT basis (WPF :220-232); new tests: ItemWidth/ItemHeight partitioning + IsWidthHeightValid + ApplyReport 7/0 owner-scoped

build_status: BOTH LANES GREEN from first principles on the FINAL files (incl. comment cleanup):
  windows-msvc: build warnings-as-errors CLEAN + ctest 4/4 100%.
  ubuntu-clang: VM native ~/VamlPOC (rsync from /mnt/hgfs/VamlPOC, .vs/build excluded),
    no errors + ctest 4/4 100%.
apply_report: applied=7 declarer_not_registered=0 already_aliased_identical=0 total=7.
wrap_orientation: WrapPanel.orientation()=Horizontal(0) | StackPanel.orientation()=Vertical(1);
  WrapPanel ItemWidth/ItemHeight default NaN (IsWidthHeightValid; negative/+Inf throw).
wrapdirection_corpus: ZERO occurrences in src+test (excl build) - grep-pasted.
codegen: --emit (396 pairs) + --check OK (artifacts==manifest) + --rewrite (0 literal sites).

next_step: S1580_1.b (the REST of S1580_1: identity/owners/retire for the other 6 rows
  + TextElement/Block/Inline promotion + KeyboardNavigation/TextBoxBase MINIMAL REAL).
  The AddOwner apply unit those rows needed is now LIVE (ensure_all + factory +
  owner_type_id). Then S1580_2..S1580_7 per the plan.

notes: NO downgrade to a rename (full WrapPanel.cs port, source-wins / Rule 4). ZERO new
  locks (single-threaded registration; ADR-018). No MINIMAL REAL. Ordering: a WrapPanel
  ctor triggers ensure_all (registers every table declarer + applies) so Orientation is
  Horizontal even for a standalone WrapPanel, while a plain DependencyObject keeps the
  declarer default Vertical ((name, owner) identity). No commits (standing directive).

---
## S1580_1.b — identity/owners/retire (NOT STARTED; clean-stopped at S1580_1.0 green)

Per the standing clean-stop rule (a step that cannot reach dual-lane green in one pass stops
at the last green; scope does NOT downgrade). S1580_1.0 is green (both lanes). S1580_1.b is a
FULL structural pass (owner-registry + renumber + retire + regen), not a bounded edit.

Scope (plan S1580_1, verified against repo state):
- Re-home the TextElement truth-set to the TextElement DECLARER: FontSize/Foreground/Background/
  FontFamily/FontStyle/FontStretch/FontWeight. Current manifest distinct pairs to RETIRE to
  aliases: FontSize@Control(14)+@TextBlock(70); Foreground@Icon(32)+@Label(37)+@TextBlock(70);
  FontFamily@Control(14); FontWeight@TextBlock(70); Background@Control(14)+@InkCanvas(34)+@Panel(46);
  Padding@Border(3)+@Control(14); AcceptsReturn@TextBox(71)+@RichTextBox(55).
- CRITICAL FINDING (WrapDirection-class): the S1579a addowner tsv seeds `Background Panel ->
  {Border,Page,ToolBarTray} supplied` treating PANEL as the Background declarer; but plan D1
  names TextElement the Background declarer (TextElement.cs:493-494). Those 3 rows are premised
  on a wrong declarer and must be re-pointed TextElement -> {Control,Panel,Border,Page,ToolBarTray,
  InkCanvas} during S1580_1.b (same phantom-declarer defect as WrapDirection).
- New owners: TextElement, Block, Inline (real classes, FlowDocument.h:78/84/90), KeyboardNavigation
  (non-DO, base ROOT), TextBoxBase (MINIMAL REAL -> S1505). OwnerIDS is alphabetical/dense -> these
  INSERT and RENUMBER all later owners -> regenerate all artifacts (--emit) + broad recompile.
  Tests use enum NAMES so call sites stay green.
- Declare D1 DPs: TextElement{FontSize,Foreground,Background,FontFamily,FontStyle,FontStretch,
  FontWeight}; Block{LineHeight,LineStackingStrategy,Padding,TextAlignment,IsHyphenationEnabled};
  TextBlock{Text,TextWrapping,TextTrimming}; KeyboardNavigation{AcceptsReturn=false}; TextBoxBase
  {AutoWordSelection=false}. D2 secondaries already enumerated in addowner_candidates.tsv.
- Rewrite property_id_addowner.tsv (7 S1579a rows) to the declarer-corrected D2 set; --emit;
  --check; --audit-addowner K==0; dual-lane green.

next_step: resume S1580_1.b (owner promotion + TextElement re-home + retire colliding pairs +
  declarer-corrected addowner table + regen + dual-lane). Tree holds at S1580_1.0 green; no
  half-unit committed. No commits (standing directive).

REVISED (carry-on recon — supersedes any "substrate missing" idea; these UNBLOCK S1580_1.b):
- Resource/DEFAULT substrate EXISTS: ResourceDictionary.h, ResourceResolver.h, StyleApplier.h,
  PropertyFlags::Inherits=0x020 + PropertyMetadata. Only SystemFonts/SystemColors helper classes
  are absent (author = S1580_2). D1 defaults are SystemFonts.*/Brushes.Black + Inherits, cited
  TextElement.cs:443-750 + KeyboardNavigation.cs:269.
- Owner registry AUTO-NUMBERED alphabetically/dense (build_assignment: product_owners=sorted;
  owner_id=idx). `--manifest` (do_manifest) PRESERVES committed ids/slots/raws + only refreshes
  `base` from the C++ class graph. Adding owners RENUMBERS every later owner id/raw; --check
  validates committed==source-derived. => S1580_1.b is an ATOMIC tooling-driven regeneration
  (author Register()/class hierarchy -> regenerate -> --emit -> dual-lane), NOT a hand edit.
  Tool says: "Never hand-write an owner id."
- Safe next-pass workflow: (1) owner classes + Register(...) D1 declarers; (2) SystemFonts/
  SystemColors (S1580_2) or static defaults flagged for S1580_2; (3) regenerate manifest+--emit;
  (4) rewrite property_id_addowner.tsv declarer-corrected (Background declarer=TextElement, NOT
  Panel); (5) --check + --audit-addowner K==0 + dual-lane. Retire: FontSize@Control/TextBlock,
  Foreground@Icon/Label/TextBlock, FontFamily@Control, FontWeight@TextBlock, Background@Control/
  InkCanvas/Panel, Padding@Border/Control, AcceptsReturn@TextBox/RichTextBox -> aliases.
- HOLD-BACK: hand-editing the id registry corrupts generated state; must go through the generator.

## RUN 2026-11-28 S1580_2 slice 1: DependencyObjectType (wired) - GREEN both lanes
last_command: implementit (carry on) - S1580_2 DependencyObjectType + registry-from-owner-graph
plan_digest: Added DependencyObjectType value class derived ENTIRELY from the generated owner graph (parent_of/owner_name_of/OWNER_GRAPH_ROOT); no new registry, no stored names, no second authority. Wired via existing DependencyProperty::owner_type_id() (FromId). IsAssignableFrom/IsSubclassOf walk the numeric base chain (root-terminating). Parity test pins Name/BaseType/IsSubclassOf/IsAssignableFrom against a registered DP declaring owner.
files_touched: NEW src/core/include/vaml/core/DependencyObjectType.h; NEW test/unit/DependencyObjectType_s1580_test.cpp; test/unit/CMakeLists.txt (+1 line).
build_status: GREEN. windows-msvc 4/4; ubuntu-clang 581/581 4/4.
next_step: S1580_2 continues - get_default_value(cache+dispatch) as the metadata-default seam (replacing inline metadata().defaultValue() lambdas in DependencyObject read paths), then DefaultValueFactory + metadata virtuals (merge/create_instance/on_apply) + packed bits + BaseValueSourceInternal; then S1580_3b override universe; then S1580_4-full/5/6/7.
notes: IDE create_new_file/edit_file need ABSOLUTE E:\\GitRepos\\VamlPOC paths (relative roots at vaml_viewer). DependencyProperty.h unreadable by read_file (encoding) but fine to leave unedited - wiring via owner_type_id() needs no header change. No commits, no new md.

## RUN - S1580_2 slice 4: DefaultValueFactory + seam dispatch - GREEN both lanes
last_command: implementit (carry on) - S1580_2 DefaultValueFactory
plan_digest: Added abstract DefaultValueFactory + FreezableDefaultValueFactory (WPF DefaultValueFactory.cs/FreezableDefaultValueFactory.cs) in a NEW header-only file, with a pointer-keyed factory registry (DP singletons are stable addresses; PropertyMetadata.h layout UNTOUCHED). GetDefaultValue(const DependencyProperty&) now DISPATCHES through the registry first, else the stored metadata default (the cache). Wired into DependencyObject::GetEffectiveValue (GetDefaultValue(md) -> GetDefaultValue(*d)).
files_touched: src/core/include/vaml/core/DefaultValueFactory.h (new, header-only); src/core/src/DependencyObject.cpp (read-path dispatch via *d); test/unit/OverrideMetadata_s1580_test.cpp (factory-override dispatch test).
build_status: GREEN. windows-msvc 100% 4/4; ubuntu-clang 581/581 + 100% 4/4.
next_step: S1580_2 remaining - metadata virtuals (merge/create_instance/on_apply), packed flag bits, full BaseValueSourceInternal; then S1580_3b 29-row override axis; then S1580_5/6/7.
notes: create_new_file with relative path silently misses; MUST use absolute E:\\GitRepos\\VamlPOC\\... paths. Header-only factory = no CMake edit. No commits, no new md.

## RUN - S1580_2 get_default_value seam WIRED into read path - GREEN both lanes
last_command: implementit (carry on) - wire DefaultValueFactory/get_default_value seam into DependencyObject::GetEffectiveValue
plan_digest: DependencyObject.cpp GetEffectiveValue now resolves its default via GetDefaultValue(md) (DefaultValueFactory.h seam) instead of inline md.defaultValue() - seam is now the sole default-resolution chokepoint in the real read path. DefaultValueFactory+FreezableDefaultValueFactory+pointer-keyed registry+dispatch implemented and unit-tested (DP-overload path); per-owner metadata dispatch is a later slice.
files_touched: src/core/include/vaml/core/DependencyObjectType.h (new, wired via owner graph); src/core/include/vaml/core/DefaultValueFactory.h (new, header-only); src/core/src/DependencyObject.cpp (line ~575 GetDefaultValue(md)); test/unit/DependencyObjectType_s1580_test.cpp (new); test/unit/OverrideMetadata_s1580_test.cpp (+factory dispatch case); test/unit/CMakeLists.txt.
build_status: GREEN. windows-msvc 100% 4/4; ubuntu-clang 100% 4/4. --check/--audit-addowner/--audit-owners clean (N_vaml=93).
next_step: S1580_2 metadata virtuals (merge/create_instance/on_apply), packed flag bits, full BaseValueSourceInternal; then S1580_3b 29-row override axis; S1580_5 parity TU; S1580_6 closure audit; S1580_7 refactor gate.
notes: TOOLING: repo file edits must use terminal py -3 byte-replace with absolute E:\\GitRepos\\VamlPOC paths (edit_file/create_new_file hit a vaml_viewer phantom overlay and silently fail). No commits, no new md.

## RUN 2026-11-28 S1580_6 closure audit: candidate universe populated (620) - GREEN both lanes
last_command: implementit (carry on)
plan_digest: --extract-addowner-candidates (WPF) -> addowner_candidates.tsv now the real 620-row cited universe (was empty). --audit-addowner: N=620 C=35 K=0 S=21 Bd=371 Bs=193 (0 pending seedable; 564 owner-blocked backlog = missing controls). --check OK (413 pairs, N_vaml=93). Both lanes green.
files_touched: src/core/generated/addowner_candidates.tsv (populated 620 cited rows).
build_status: GREEN. windows-msvc 4/4; ubuntu-clang 4/4.
next_step: S1580_7 parser-core TU boundary; S1580_5 count==18 gated on the 564 owner-blocked controls.
notes: empty candidates.tsv previously hid the 564 owner-blocked backlog; gen.py --audit-addowner is the authoritative no-pending audit. No commits.
