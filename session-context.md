# session-context

last_command: implementit (S1504-D — fixed the Slider "\1" octet-escape routed-event
             name → real "ValueChanged"; made the DP object-aware coerce pipeline the
             SINGLE clamp authority, demolishing the manual std::clamp in
             Slider/ProgressBar/ScrollBar set_value. Dual-CI green.)

plan_digest: |
  S1504 (dep:S1503) — Segment Element.h RANGE family, decomposed into four
  buildable, dual-CI-verified sub-increments. ALL FOUR LANDED + GREEN.
    A (DONE): real RangeBase : Control class + type-tree edge + base DP
      registration + re-base. Killed the "RangeBase" phantom owner.
    B (DONE): object-aware coerce/changed callback seam (DependencyObject*),
      DependencyObject::CoerceValue re-coercion, and WPF-faithful
      CoerceMaximum/ConstrainToRange/IsValidDoubleValue/IsValidChange wired onto
      RangeBase. Fixed a latent Set ordering (now commit-then-notify, WPF order).
    C (DONE): re-homed Value/Minimum/Maximum off per-control owners onto the
      single "RangeBase" owner; per-TYPE Maximum default via object-scoped
      OverrideMetadata analogue (Slider 10.0 / ProgressBar 100.0 / ScrollBar
      inherits base 1.0); resolver collect_owner_chain walks Slider/ProgressBar/
      ScrollBar → RangeBase; migrated Controls_test S403 (default max 100→10).
    D (DONE): Slider "\1" → "ValueChanged" defect fix; coerce single clamp
      authority (manual clamps removed).

files_touched:
  - src/core/include/vaml/core/RangeBase.h (NEW) — real RangeBase : Control.
  - src/core/src/RangeBase.cpp (NEW).
  - src/core/include/vaml/core/detail/ElementDetail.h — register_rangebase_properties
    (+ object-aware coerce/validate/changed callbacks inbound), ensure_*,
    override_rangebase_maximum(obj, default); the three per-control register fns
    now delegate Value/Min/Max to the shared RangeBase base.
  - src/core/include/vaml/core/PropertyMetadata.h/.cpp — ADDITIVE object-aware
    ObjectCoerceFunc/ObjectChangedFunc (DependencyObject*) + with_object_coerce/
    with_object_changed + coerce(d,v)/notifyChanged(d,old,new) overloads; objectless
    API preserved (no test breakage).
  - src/core/include/vaml/core/DependencyObject.h + src/DependencyObject.cpp —
    public CoerceValue(PropertyId); Set() commit-then-notify; passes `this` to the
    object-aware seam.
  - src/core/include/vaml/core/DependencyProperty.cpp — collect_owner_chain adds
    "RangeBase" for Slider/ProgressBar/ScrollBar.
  - src/core/include/vaml/core/Slider.h,ProgressBar.h,ScrollBar.h — : public RangeBase;
    accessors re-homed to ("...","RangeBase"); ctors apply per-type Maximum default.
  - src/core/src/Slider.cpp,ProgressBar.cpp,ScrollBar.cpp — accessors RangeBase-owner;
    coerce-authority set_value; Slider "\1"→"ValueChanged".
  - test/unit/RangeFamilyHierarchy_s1504_test.cpp (NEW) + test/unit/CMakeLists.txt.
  - test/unit/Controls_test.cpp — S403 default-max 100→10 migration + widen.
  - build/verify_s1504.cmd (NEW).

build_status: |
  windows-msvc  (preset msvc-debug, build/verify_s1504.cmd): GREEN — warning-as-error
                clean, ctest 4/4 passed.
  ubuntu-clang  (VM /mnt/hgfs/VamlPOC, clang-debug):        GREEN — build clean,
                ctest 4/4 passed.

next_step: |
  S1504 segment COMPLETE and dual-CI green. The structural goal (a real RangeBase
  owner + a single object-aware coerce authority + correct per-type Maximum
  defaults + the Slider routed-event defect fixed) is achieved. Remaining items are
  BOUND (named, recorded — NO-GAP, never silent) to the RangeBase/range-family
  behavioral closure (11bo S1150+) and the per-control chrome steps:
    - F5 typed RoutedPropertyChangedEventArgs<double> ValueChanged payload (old,new)
      + firing ValueChanged from the coerce pipeline / authored-binding path (today
      it fires only via set_value). Requires migrating the ~4 Signal<void()>
      value_changed() subscribers (Controls_test x2, RenderingScenarioA range_changed,
      AppShell) to a typed Signal<void(double,double)>.
    - RangeBase ChangeVisualState/OnVisualStatePropertyChanged VSM wiring; IsEnabled/
      IsMouseOver metadata.
    - Slider chrome (14 DPs, 6 commands, tick/selection/auto-tooltip, SliderGesture);
      ProgressBar chrome (IsIndeterminate/Orientation/glow/animation-as-scheduler);
      ScrollBar chrome (ScrollEventArgs+ScrollEventType, 19 commands, ContextMenu,
      Track/Thumb coupling, IsStandalone/CommandTarget) — each bound to its named
      control-chrome step; full per-member tables already authored in the S1504 plan.

notes: |
  - RangeBase is a REAL class; dynamic_cast<RangeBase*> succeeds; the "RangeBase"
    DP owner names a real type. Value/Min/Max now live ONLY under the "RangeBase"
    owner (per-control dotted Value/Min/Max registrations DEMOLISHED — no second
    authority). Bare and dotted (`Slider.Maximum`, `ProgressBar.Value`) authors
    resolve through the owner-chain to RangeBase.
  - Coerce pipeline is the single clamp authority; manual std::clamp removed from
    all three set_value. Set() now commits then notifies (WPF order) so an
    object-aware changed callback can re-coerce siblings via DependencyObject::
    CoerceValue (e.g. lowering Minimum re-coerces Maximum then Value).
  - Object-aware callback seam is ADDITIVE (objectless PropertyMetadata API kept),
    so the ~15 test files using the old objectless with_coerce/with_changed were
    NOT touched — zero regression.
  - Do NOT fabricate a whole-plan ✅ beyond what each increment verified. Each
    increment was dual-CI green (windows-msvc + ubuntu-clang) before its signal.
