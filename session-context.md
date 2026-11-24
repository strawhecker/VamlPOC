# session-context

last_command: carry on (S1502 REAL base-class authoring: Control/ContentControl/ButtonBase/ToggleButton authored + the 4 concretes re-based 1:1; dual-CI green; beyond-phantom roadmap tokens S1550-S1554 added)

plan_digest: |
  Consolidated Rule-4 plan over S1500 / S1501 (panels) / S1502 (button family).
  DECISION (corrected this run, per the user + the actual WPF source): phantom
  owner-strings are NOT acceptable. The WPF source has REAL class inheritance
  (Button : ButtonBase : ContentControl : Control : FrameworkElement), so the
  honest translation AUTHORS those real C++ classes and re-bases the concretes
  1:1. The earlier "string owner-chain, no invented C++ base classes" shortcut
  is the lazy path the user rejected. This run authored the real classes so the
  owner-strings name REAL types (no phantoms) and dynamic_cast walks the WPF-true
  chain; a hierarchy test proves it on both CI lanes.

files_touched:
  - src/core/include/vaml/core/Control.h + src/core/src/Control.cpp (NEW)
      * class Control : FrameworkElement (WPF Control.cs:20). Real base; the
        "Control"-owner DP surface now names a real class (not a phantom string).
  - src/core/include/vaml/core/ContentControl.h + src/core/src/ContentControl.cpp (NEW)
      * class ContentControl : Control (WPF ContentControl.cs:25).
  - src/core/include/vaml/core/ButtonBase.h + src/core/src/ButtonBase.cpp (NEW)
      * class ButtonBase : ContentControl, ICommandSource (WPF ButtonBase.cs:20);
        IMPLEMENTS the 3 ICommandSource queries reading the "ButtonBase"-owner DPs
        so it is concrete (ToggleButton/CheckBox/RadioButton inherit a working
        command source). Ctor arms register_buttonbase_properties().
  - src/core/include/vaml/core/ToggleButton.h + src/core/src/ToggleButton.cpp (NEW)
      * class ToggleButton : ButtonBase (WPF ToggleButton.cs:18). Ctor arms
        register_togglebutton_properties().
  - src/core/include/vaml/core/Button.h / RepeatButton.h
      * `: public FrameworkElement, public ICommandSource` -> `: public ButtonBase`
        (+ include ButtonBase.h). 1:1 chain now real.
  - src/core/include/vaml/core/CheckBox.h / RadioButton.h
      * `: public FrameworkElement` -> `: public ToggleButton` (+ include ToggleButton.h).
  - src/core/CMakeLists.txt
      * + src/Control.cpp, ContentControl.cpp, ButtonBase.cpp, ToggleButton.cpp.
  - test/unit/ButtonFamilyHierarchy_s1502_test.cpp (NEW) + test/unit/CMakeLists.txt
      * asserts dynamic_cast chain Button/RepeatButton->ButtonBase->ContentControl->
        Control->FrameworkElement; CheckBox/RadioButton->ToggleButton->ButtonBase->
        ContentControl->Control; "ButtonBase"-owner Command DP armed; ICommandSource
        inherited via ButtonBase (CheckBox neutral null command). GREEN both lanes.
  - docs/roadmap.md
      * NEW "Sprint 11dg - REAL-CLASS PHANTOM RESOLUTION" tokens S1550-S1554: the
        owners whose string exists but whose class is not yet authored (RangeBase,
        Selector, Thumb, HeaderedContentControl) MUST each resolve by authoring the
        real class + re-basing; S1554 is the zero-phantom build gate. Sentinel
        `// [PHANTOM OWNER] <Owner> - RESOLVED BY <token>`.
  - plan file (§7 Execution log appended)
      * records the executed S1502 real-class authoring + the S1550-S1554 beyond-set tokens.

build_status: |
  windows-msvc  (preset msvc-debug, build/verify_s1501.cmd): GREEN — AUDIT-OK,
                build warning-as-error clean, ctest 100% 4/4 passed (incl. new
                ButtonFamilyHierarchy_s1502_test). NOTE: a raw `cmake --build`
                without vcvars fails on cstdint (no stdlib include path); use the
                verify_*.cmd script (it calls vcvars64) — and a clean reconfigure
                was needed to clear a stale-object LNK1163 after the first broken-
                env build (a build-hygiene artifact, not a code defect).
  ubuntu-clang  (VM /mnt/hgfs/VamlPOC, clang-debug):         GREEN — build OK,
                ctest 100% 4/4 passed.

next_step: |
  Remaining Rule-4 work (each still must be dual-CI green before any ✅):
  1. S1550-S1554 (docs/roadmap.md, Sprint 11dg): author the REAL RangeBase / Selector /
     Thumb / HeaderedContentControl classes, re-base their concretes (Slider/ProgressBar/
     ScrollBar; ListBox/ComboBox/TabControl/ListView; GridSplitter/Track thumbs; GroupBox/
     Expander), delete their phantom guards, and land the S1554 zero-phantom build gate.
  2. R0.1 no-placeholder audit of the 74-class split; R0.3 CMake/factory-count integrity
     test; R0.4 full phantom-guard inventory (now the remaining owners all trace to the
     S1550-S1554 tokens).
  3. Content rendering (ContentControl default template / ContentPresenter materialization)
     — a named forward step (S1502.2), not silent.

notes: |
  - What is DONE and dual-CI verified now: the REAL hierarchy for the S1501-2 button
    family — Control/ContentControl/ButtonBase/ToggleButton authored as real C++ classes
    and Button/RepeatButton/CheckBox/RadioButton re-based 1:1, with a dynamic_cast-chain
    proof test green on windows-msvc AND ubuntu-clang. The phantom owner-strings for this
    family now name real types.
  - Phantom owners STILL open (beyond S1501-2): RangeBase, Selector, Thumb,
    HeaderedContentControl — recorded as binding tokens S1550-S1554 in docs/roadmap.md,
    NOT silent keeps.
  - The ElementDpFidelity.cpp guards that register DPs under ButtonBase/ToggleButton/Control/
    ContentControl are now legitimate (owner-string names a real class); re-homing the DP
    registration INTO each class (and deleting the guards) is folded into S1550-S1554's
    pattern for the remaining families; for the button family the guards are consistent.
  - Do NOT fabricate a whole-plan ✅. Each further increment must be dual-CI green.
