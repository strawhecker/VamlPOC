# test/unit — unit test target(s). S005: first real test harness.
# vaml-core-tests links vaml-core from an external consumer (the S005 acceptance
# surface) and applies the same warnings-as-errors policy as the libraries.
#
# This is an EXECUTABLE, not a library, so the artifact model
# (vaml_add_library / layer tags) does not apply here. doctest is a pure
# 0-feature vendored dependency (VAML_DEPS_DIR/doctest, v2.4.11) — permanent test
# infrastructure, not a STUB / MINIMAL REAL marker.
add_executable(vaml-core-tests
    smoke_test.cpp
    shouldly_test.cpp
    BlockResidentStore_test.cpp
    ObjectPool_test.cpp
    Intern_test.cpp
    InternStore_test.cpp
    Value_test.cpp
    Value_roundtrip_test.cpp
    PropertyKeyRegistry_test.cpp
    PropertyId_test.cpp
    PropertyIdNumeric_s1574_test.cpp
    # S1575 (dep:S1574, Sprint 11df) — D3 REFACTOR GATE: THE HOLDS-PIN (core
    # half). Pins the 11s composite identity (FrameworkElement::Width vs
    # Icon::Width vs StickyNote::Width distinct) + the (name, ownerType)
    # pair-keyed authority + the OwnerIDS open-space invariant + the sentinel /
    # id reservation, reader-independent (compile-time static_asserts + the cold
    # seam `find`/`cold_of`/`diagnostic_*`). The S2<->S7 parity half lives in
    # vaml-tools-tests (DualPathParity_s1575_test.cpp). No silent backfill.
    PropertyIdHolds_s1575_test.cpp
    # S1577 (dep:S1577_0, Sprint 11dg) — D1a REGISTRY + ID PLUMBING (deltas A1/A2/A3/C2).
    # The RUNTIME ALIAS seam: a secondary-owner (name, owner) pair SHARES the
    # declarer's numeric PropertyId (WPF AddOwner — one id, many pairs). Proves
    # A1 (cold_of(name,secondary) == declarer raw, NO second id), A2 (diagnostics
    # keep the declarer identity — minted + manifest), A3 (TryGet(name,secondary)
    # bridges alias key.id() -> byId_ -> declarer DP), and C2 (dup / adversarial
    # registrations are HARD ERRORS leaving table_+ids_ unchanged — atomic). The
    # B1-B4 object model (AddOwner/OverrideMetadata/GetMetadata) is S1578; C1 is
    # S1580. ZERO new locks (ADR-018); NO MINIMAL REAL.
    RegistryAlias_s1577_test.cpp
    PropertyRegistryExhaustive_test.cpp
    S802_composite_store_test.cpp
    MutexRelocation_rekey_test.cpp
    PropertyMetadata_test.cpp
    PropertyMetadata_semantics_test.cpp
    DependencyObject_test.cpp
    DependencyObject_marshalling_test.cpp
    HeapChurn_test.cpp
    Asan_teardown_test.cpp
    DependencyProperty_test.cpp
    EffectiveValue_test.cpp
    InheritanceCascade_test.cpp
    AttachedProperty_test.cpp
    AttachedInheritanceNotification_test.cpp
    ReadOnlyAndValidation_test.cpp
    DependencyCallbacks_test.cpp
    StringMaker_test.cpp
    XmlScanner_test.cpp
    XmlNamespace_test.cpp
    XmlDirective_test.cpp
    AttributeValueGrammar_test.cpp
    ParsedElement_test.cpp
    ParsedRoundtrip_test.cpp
    ElementFactoryRegistry_test.cpp
    ElementResolver_test.cpp
    UIElement_test.cpp
    FrameworkElement_s824_test.cpp   # S824 — the REAL FrameworkElement base + layout-slot relocation
    VisualTree_test.cpp
    LayoutSlot_test.cpp
    Measure_test.cpp
    FreshElementReentrancy_test.cpp   # S840 - fresh-element / reentrancy / constraint-cache (D7+D1)
    Arrange_test.cpp
    ArrangeClip_test.cpp   # S834 (dep:S833) — the ClipToBounds DP + forced-mode slot clip
    RenderSizeInk_s841_test.cpp   # S841 (dep:S840) — the slot/ink/anchor triad (render_size/ink_rect) fidelity
    LeafPanelArchetype_test.cpp
    LayoutManager_test.cpp
    MeasureArrangeOverride_test.cpp
    DirtyOnlySubpass_test.cpp
    StackPanel_test.cpp
    # S818 (dep:S817, Sprint 11aa) — WIRE the Affects* runtime invalidation
    # exactly as FrameworkElement.OnPropertyChanged (FE.cs:2198-2251): a real
    # change on an AffectsParentMeasure/Arrange DP invalidates the nearest
    # layout parent's measure/arrange; AffectsMeasure/Arrange invalidate the
    # own axis; AffectsRender (gated by SubPropertiesDoNotAffectRender for
    # non-value changes) invalidates the visual. Consumed through the S126
    # dirty axis + the S208/S210 render-dirty seam.
    AffectsInvalidation_test.cpp
    # S819 (dep:S818, Sprint 11aa) — the THREE runtime effects of the
    # S818-carried framework flags against the REAL binding engine + S039
    # effective-value resolution: (a) NotDataBindable (0x080) — create() REFUSES
    # the target -> nullptr + the new Class B NotDataBindableTarget diagnostic arm
    # (S240_1-BindingEngine refusal; observation-only, NEVER throws under either
    # policy); (b) BindsTwoWayByDefault (0x100) — a no-Mode= binding to a
    # flagged target DEFAULTS to TwoWay (the S045 NO-GAP resolved; explicit Mode=
    # always wins; un-flagged target stays OneWay; programmatic explicit modes
    # stay verbatim); (c) OverridesInheritanceBehavior (0x040) — carried through
    # the GLOBAL DP flags+metadata + CONSUMED in the inherited-lookup walk (S039),
    # wired into resolution not silent.
    FlagsRuntime_s819_test.cpp
    StackPanel_stretch_test.cpp
    Grid_test.cpp
    GridSpan_test.cpp
    Grid_stretch_test.cpp
    WrapPanel_test.cpp
    Canvas_test.cpp
    Transform_render_test.cpp
    ValueConverter_test.cpp
    ValueConverterRegistry_test.cpp
    NamedColor_s11j3_test.cpp
    UserControl_s11j1_test.cpp
    ApplicationRoot_s11j6_test.cpp
    RDRoot_s11j2_test.cpp
    ControlDp_s11j5_test.cpp
    # 11k-9 (dep:11k-8) — DP-FIDELITY CLOSURE IMPLEMENTATION (FULL closure):
    # the 11k-8 audit table BECOMES CODE — ElementDpFidelity.cpp registers every
    # audited DP/property/EVENT surface (base-class + per-control own surfaces +
    # Window/Border/TextBlock/DockPanel/Image/DataGrid/TreeView/DatePicker + the
    # 11k-4 brush surfaces) so a corpus doc authoring ANY WPF-valid property
    # RESOLVES (never UnknownProperty). The audit table is the acceptance
    # checklist: EVERY row registers (asserted per-name) + a corpus-shaped doc
    # authoring the VIEWER-GROWTH spread (Button.IsDefault, Slider.Ticks,
    # ComboBox.IsEditable, ScrollBar.ViewportSize, TextBlock.TextWrapping/
    # LineHeight, Popup.StaysOpen, ToolBar.BandIndex, ...) loads + finalizes.
    # Guarded/idempotent (TryGet-skipped — NO duplicate-Register throw). ZERO
    # rows deferred; ZERO MINIMAL REAL.
    DpFidelity_s11k9_test.cpp
    ButtonFamilyHierarchy_s1502_test.cpp   # S1502 - proves Button/CheckBox/RadioButton derive the REAL Control/ContentControl/ButtonBase/ToggleButton chain
    SelectorFamilyHierarchy_s1503_test.cpp  # S1503 - proves ListBox/ComboBox/TabControl derive the REAL Selector : ItemsControl : Control chain (+ TabItem/ListBoxItem/etc.)
    RangeFamilyHierarchy_s1504_test.cpp      # S1504 - proves Slider/ProgressBar/ScrollBar derive the REAL RangeBase : Control chain + the RangeBase-owner DP identity (no phantom) + WPF-faithful base defaults
    # S1502 (Rule 3/4) — HONEST OWNER-CHAIN DP IDENTITY for the button family:
    # Command/CommandParameter/CommandTarget/ClickMode registered ONCE under
    # ButtonBase; IsChecked/IsThreeState ONCE under ToggleButton; Content/HasContent/
    # ContentTemplate/... ONCE under ContentControl. The pre-Rule-4 concrete-owner
    # duplicates + wrong-typed String phantoms are DEMOLISHED. Asserts the shared
    # pairs + correct types, no concrete duplicate survives, bare + dotted
    # (WPF FromName base-walk) resolution hit the true base pair, accessors
    # round-trip through it, and authored CheckBox.IsChecked / RadioButton.IsChecked
    # / RepeatButton.CommandParameter load + read back through the base DP.
    ButtonFamilyOwnerChain_s1502_test.cpp
    # 11k-11 (dep:S085/11k-1/S440) — GENERIC CONTENT-OWNER ROUTING + the S649
    # control-material RE-BIND: 11k-1's TextBlock-scoped content→DP proof is
    # GENERALIZED (TextBlock→Text, Label→Content; object containers → the S440
    # set_content slot), and the S085 mixed-content ordering conscience note is
    # RESOLVED IN-11K (parse_vaml captures the ordered contentRuns Text|Child
    # stream; the reader routes text runs in document order). Proves the order +
    # the 11k-1 regression + the S649 re-bind surface.
    ContentRouting_s11k11_test.cpp
    # 11k_12 (the alpha feature END-OF-LINE, dep:S11k11) — FIDELITY CLOSURE on
    # RichTextBox + the FLOW-DOCUMENT content model it relies on: author
    # RichTextBox (a TextBoxBase-leaf CONTROL — WPF Controls\RichTextBox.cs; own
    # DP surface ONLY IsDocumentEnabled + the inherited TextBoxBase TextEntry) +
    # the rich-text descendants (FlowDocument/Paragraph/Span/Run/Section — the
    # WPF Documents\*.cs FrameworkContentElement content nodes in FlowDocument.h).
    # Audits + fixes GAPS on RichTextBox + its descendants for 100% completeness
    # against the WPF source. ZERO MINIMAL REAL, ZERO invented names.
    RichTextBox_s11k12_test.cpp
    WindowDp_s11j4_test.cpp
    TagDp_s11j8_test.cpp
    ElementTriggers_s11j7_test.cpp
    11k5_eventTrigger_test.cpp
    EventTrigger_s495a_test.cpp
    Animation_test.cpp            # S510 (11g) — animation engine (Storyboard/DoubleAnimation/keyframes/transform)
    StoryboardAnimation_test.cpp  # S510 (11g) — REAL Storyboard tick on a live element tree (see Animation_test.cpp for the fused-clock proto)
    Effect_test.cpp               # S511 (11g) — the effects model (DropShadow/Blur) + the pure shadow seams + set_effect side-table
    EventTriggerAnimation_s512a_test.cpp # S512a (11g) — LIVE evaluation of the EventTrigger Actions payload (BeginStoryboard)
    GridColumnDefs_s11j9_test.cpp
    ItemsControlTemplate_test.cpp   # S500 (11f) — DataTemplate + ContentPresenter + per-item DataContext
    ConverterSurface_test.cpp       # S501 (11f) — IValueConverter + BooleanToVisibility + Converter= authoring
    Behaviors_test.cpp              # S502 (11f) — Behavior/BehaviorCollection/TriggerAction/InvokeCommandAction + the
                                    #             InteractivityEventTrigger (the behavior fires the command on the routed
                                    #             event — the S11k-5 Actions payload resolved at 11f)
    VamlReader_test.cpp
    VamlReader_defer_test.cpp
    VamlReader_s093_test.cpp
    VamlReader_s094_test.cpp
    GoldenDocs_test.cpp
    # S452 (dep:S451) — PROPERTY-ELEMENT + ATTRIBUTE-ELEMENT authoring grammar
    # (the S366 NO-GAP hand-off). The S2 text reader accepts
    # `<X.Content><StackPanel/></X.Content>` and `<X.Background>Literal</...>` —
    # content into the named DP via the S043 attached-aware path, NOT a visual
    # child. Pure dotted-name helpers (is_property_element /
    # split_property_element) + object-value set as UntypedPtr + literal
    # content convert + empty skip + unknown-dotted -> the structured
    # UnknownProperty reader error, + nested property-elements.
    PropertyElement_s452_test.cpp
    # S453 (dep:S452) — RESOURCE-DICTIONARY AUTHORING + x:Key (the S366 NO-GAP
    # hand-off RESOLVED). A `<X.Resources>` property-element routes an OWNED
    # ResourceDictionary into the S360 side-table; authored children carrying
    # x:Key are built + captured as S360 Object resources (the S361 x:Key
    # deferral resolved); MergedDictionaries merges (self-wins + sibling-last-
    # wins); {StaticResource}/{DynamicResource} resolve over the authored dict
    # via find_for_element; duplicate x:Key -> ResourceAlreadyRegistered;
    # missing authored key -> MissingKey (Class A); an authored resource with no
    # x:Key in a dictionary -> structured reader error.
    ResourceAuthoring_s453_test.cpp
    # S454 (dep:S453) — STYLE AUTHORING + TRIGGERS (the S362/S363 engine AUTHORED
    # from .vaml). <Style TargetType BasedOn> + <Setter Property Value> (literal /
    # Static/Dynamic/TemplateBinding SetterValues) + <Style.Triggers>
    # (PropertyTrigger/DataTrigger with child setters) authored into the live S362
    # model; BasedOn resolved at end-of-Load; explicit-vs-implicit application
    # (implicit <Style> with no x:Key -> registered under "Style:{TargetType}"
    # + applied via apply_implicit_style; an explicit x:Key'd style does NOT
    # auto-apply).
    StyleAuthoring_s454_test.cpp
    # S360 (dep:S329) — ResourceDictionary + merged dictionaries + three-scope
    # lookup (tree + app + system). The Sprint-9 resource foundation: the
    # OWNED ResourceValue model (Object/Plain/Deferred), interned-keyed ordered
    # store with dedupe-throws-unchanged, WPF merge precedence (self-wins +
    # sibling-last-wins), get() -> shared ResourceLookupException(MissingKey),
    # the find_for_element tree->...->app->system walk with shadowing at each
    # scope, and the UIElement.resources() slot.
    ResourceDictionary_test.cpp
    # S360_1 (dep:S360) — IconKey resource entry (ADR-015): a strong content-
    # equal key a ViewModel exposes (never a path/SVG/render object), resolved
    # through the ResourceDictionary. resolve_icon reuses the shared S360
    # ResourceLookupError::MissingKey (decision 3 — NOT duplicated; S361 reuses
    # the same error); a Plain/non-Object entry -> MissingKey; the S360 tree
    # -> app walk with element-scope shadowing.
    IconKey_test.cpp
    # S361 (dep:S360) — StaticResource/DynamicResource resolution; merge
    # precedence; missing-key errors. RESOLVES the S092 x:Key and the S252/S253
    # MarkupExtensionKind::None deferrals. The parse_resource_markup seams
    # ({StaticResource X}/{DynamicResource X}; non-resource -> recognized=false;
    # empty-key -> malformed), the ResourceResolver static path (applied once,
    # missing -> the SHARED decision-3 ResourceLookupException(MissingKey)), the
    # merged-dictionary precedence through markup, and the dynamic path (applies
    # now + records the link; reapply_dynamic_resources re-pushes on a source
    # change; NEVER throws on a transiently-missing key — holds).
    ResourceResolution_test.cpp
    # S362 (dep:S361) — Style + Setter + BasedOn + PropertyTrigger + DataTrigger:
    # the WPF-faithful style DATA MODEL + seams. setter_value_kind discrimination,
    # Style target_type + ordered setters, BasedOn pointer wiring, trigger kind
    # discrimination (Property vs Data with the S240 PropertyPath on DataTrigger),
    # style_valid gate.
    Style_test.cpp
    # S363 (dep:S362) — Style applied to type: explicit setters land on DPs,
    # BasedOn chain (base then child-overrides), local-wins (authored local not
    # clobbered), PropertyTrigger fires/un-fires on DP-equality, DataTrigger fires
    # through the S240 path + dependency-object reader, and implicit style by
    # target type (find_implicit_style + apply_implicit_style from the tree/app
    # scope).
    StyleApply_test.cpp
    # S364 (dep:S363) — ControlTemplate + visual states: template record + owned
    # content, instantiate -> live tree, apply_control_template, enter_state/
    # exit_state brush swap (SolidColorBrush Color lands on the target brush DP),
    # find_state, target-type checking. SolidColorBrush is core data (ADR-011).
    ControlTemplate_test.cpp
    # S365 (dep:S364) — TemplateBinding to control props; templatable Button
    # restyle: the {TemplateBinding prop} read of the control DP, control-DP
    # change observed (re-skin), the templated Button restyle + visual-state
    # attach. Real Button remains its own S401 (mechanism proven here).
    TemplateBinding_test.cpp
    # S240 (dep:S226) — PropertyPath parser + evaluator (dot-path; indexers;
    # null-safe; errors reported). The Class A syntax suite (valid dot/indexer/
    # mixed paths + every syntax error as a typed PropertyPathException naming
    # the offending fragment + try_parse never-throws) + the Class B evaluator
    # suite (test-local indexable host for the indexer axis, real DependencyObjects
    # via the default reader for the property/null-safe/missing/not-readable
    # axis). Registers S240-unique property names.
    PropertyPath_test.cpp
    # S240_1 (dep:S240) — BindingDiagnostics: the record + IBindingDiagnostics
    # sink. Class A/B tagging authority (binding_class_of, exhaustive over all
    # 11 reason codes), the two factories (diagnostic_from_property_read maps
    # MissingProperty/NullIntermediate/NotReadable -> Class B; the degenerate
    # empty-path -> EmptyPath Class A; diagnostic_from_path_error maps a
    # PropertyPathError -> MalformedPath/EmptyPath Class A), the NO-OP default
    # sink (emit is a safe no-op) and the opt-in/recurrent set_binding_diagnostics
    # (a recording sink receives emission through binding_diagnostics().emit;
    # set returns the previous sink; restore default -> no-op again). Pure
    # value-domain — registers no property names.
    BindingDiagnostics_test.cpp
    # S241 (dep:S240) — ObservableObject: Set() + typed PropertyChanged signal
    # (INotifyPropertyChanged-analogue). Set/Get round-trip (String/Int32/Bool),
    # real-change-only firing (same value -> no signal), broadcast vs per-property
    # subscriptions + registration order + remove/re-add, has() distinguishing
    # null-valued-present from absent, and the S240 observable_object_reader()
    # through evaluate_property_path (present resolves, final-null ok=true,
    # absent -> MissingProperty, non-final-null -> NullIntermediate, Index ->
    # NotReadable, non-ObservableObject root -> NotReadable). ADR-018: zero locks.
    ObservableObject_test.cpp
    # S242 (dep:S241) — BindingExpression: source/target, mode one/one-time/two-way,
    # converter, fallback value, and the first transfer. Registers S242-unique
    # object-scoped DPs on real DependencyObject targets + reads real
    # ObservableObject sources through the S241 reader + S240 evaluator. Covers
    # OneTime initial APPLIED transfer + resolve-once (no live re-push — that is
    # S243/S244), mode()/to_binding_direction, Class B fallback on MissingProperty/
    # NullIntermediate/NotReadable, no-fallback -> ResolveFailed with target
    # untouched, converter String->Int32 APPLIED, converter failure -> ConverterFailed
    # + fallback -> FallbackApplied, Class A malformed/empty path -> create nullptr
    # (emitted, NO fallback applied), NoChange, wrong-typed -> TargetRejected (the
    # SetTargetFailed emission is S243's — NOT emitted here), monotonic bindingId,
    # and exact reason codes per arm via a recording sink. NO-GAP forward contracts
    # to S243/S244 (live wires) + S242_1 (Strict) recorded, not silent.
    BindingExpression_test.cpp
    # S242_1 (dep:S242) — BindingPolicy { Strict | Fallback } on BindingExpression.
    # Strict promotes a Class A path error to a BIND-TIME THROW (BindingPolicyException,
    # emit-then-throw per ADR-016); Class B NEVER throws under either policy (fallback +
    # diagnostic only). Registers S242_1-unique object-scoped DPs. Covers the default
    # Fallback policy (S242 parity: malformed path -> create nullptr, emitted, no throw),
    # Strict + malformed path -> throws BindingPolicyException with matching kind() + path
    # while the MalformedPath diagnostic is STILL emitted (observation is never the control
    # flow), Strict + empty/whitespace -> EmptyPath-kinded throw, policy() carried through
    # create, the ADR-016 headline (Class B MissingProperty/NullIntermediate/NotReadable/
    # ConverterFailed NEVER throw under Strict — TransferResult + exact reason codes),
    # and Strict + valid path -> normal Applied transfer.
    BindingPolicy_test.cpp
    # S243 (dep:S242) — BindingExpression live ONE-WAY. The live one-way source→target
    # subscription (source ObservableObject per-property subscription keyed on the FIRST
    # PATH SEGMENT, armed at create for OneWay; on a real source change the exact S242
    # pipeline re-runs and re-pushes) + the S240_1 SetTargetFailed FORWARD ARM (a live
    # one-way re-push whose target Set is rejected emits BindingReasonCode::SetTargetFailed
    # once, Class B observation never control-flow per ADR-016; the caller-driven first
    # push and the OneTime path emit NOTHING — S242 parity preserved) + DP invalidation
    # COALESCING proven from the real-change discipline (S241 source Set fires only on a
    # real change; S035 target Set returns NO_CHANGE on an equal push): an interleaved
    # A,A,B,B,C burst yields EXACTLY 3 target writes. Registers S243-unique object-scoped
    # DPs; counts target changed-callbacks + subscription-invocation effects. Covers OneWay
    # initial APPLIED push, LIVE auto-re-push, distinct burst 1->2->3, source-side + 
    # target-side coalescing, mode introspection (armed only for OneWay; OneTime none),
    # OneTime unchanged (no auto-update), converter re-run live, fallback + live restore,
    # SetTargetFailed emission (live only), SetTargetFailed != fallback (a target rejection
    # is never masked by a bound fallback), lifetime/dtor unsubscribe, and move re-arm.
    BindingOneWay_test.cpp
    # S244 (dep:S243) — BindingExpression live TWO-WAY (feed-back: target→source).
    # The TARGET→SOURCE WRITE-BACK — a TwoWay binding arms a per-property
    # subscription on the TARGET DependencyObject (S041 add_property_changed keyed
    # on targetProp_; the "target changed" signal = a TextBox edit landing on the
    # target DP) and, on a real target change, writes the target's value BACK to
    # the source VM (the "TextBox edit → VM updates" headline). The FORWARD wire is
    # the EXACT S243 shared layer now armed for TwoWay too. RESOLVES S242's
    # convertBack seam (reverse converter wire target→source) + binds the S240_1
    # WriteBackRejected FORWARD ARM (a live two-way write-back that is rejected —
    # failed convertBack / no source / no source key — emits
    # BindingReasonCode::WriteBackRejected, Class B, never a throw). LOOP-SAFETY by
    # the real-change discipline (a source→target→write-back→source cycle is
    # BOUNDED, no reentrancy flags — NO-LAZY-LLM). Registers S244-unique object-scoped
    # DPs on real DependencyObject targets + real ObservableObject sources. Covers
    # initial push APPLIED + both wires armed, live forward (S243 reuse), the
    # HEADLINE target-edit→source, convertBack (forward String→Int32 + target edit
    # convertBack'd→source), bounded echo/cycle, stability (edit to equal source:
    # no re-trigger), WriteBackRejected (failed convertBack / no source), WriteBackRejected
    # != SetTargetFailed (never conflated), OneWay parity (forward only),
    # OneTime inert, no-converter round-trip, lifetime/dtor, and move re-arm (both
    # wires).
    BindingTwoWay_test.cpp
    # S245 (dep:S244) — BindingExpression EXPRESSION LIFECYCLE: detach on element
    # destroy. The target DependencyObject's destruction notification (S245
    # DependencyObject::add_destroyed) auto-DETACHES the binding before the
    # element's memory is reclaimed; a detached binding writes NOTHING (a later
    # source/target change emits BindingReasonCode::Detached — the S240_1
    # forward arm, Class B, a SILENCED non-error — exactly once, never a
    # dangling-target write); explicit Detach() is idempotent/no-throw/no-emission
    # + unsubscribes both wires; OneWay/OneTime parity; Detached is Class B;
    # move re-arms the destruction wire; dtor leaves no dangling callback.
    # Registers S245-unique object-scoped DPs on real DependencyObject targets +
    # real ObservableObject sources. NO-GAP: resolves the S240_1 Detached forward
    # arm + the S243/S244 "S245 follows" hand-offs in place; S252 ({Binding}
    # markup) builds on this.
    BindingLifecycle_test.cpp
    # S245_1 (dep:S245) — BINDING-FAILURE test suite: the harness SUBSCRIBES to
    # the sink and asserts the EXACT reasonCode per Class (not just fallback
    # values); detach/lifecycle (S245) is a Class-B-tagged, silenced non-error;
    # Diagnostics ≠ control-flow (the subscriber gets info, never control).
    # TEST-ONLY consolidation (the S040/S042/S044/S125/S128/S130/S133/S135/S137
    # precedent): exercises EVERY failure arm of the real binding engine through
    # the REAL BindingExpression on the REAL S241 reader + S240 evaluator + S240_1
    # sink, asserted by exact reasonCode sequences recorded by a subscribing
    # RecordingSink. Covers Class A malformed/empty -> create nullptr + exactly
    # [MalformedPath]/[EmptyPath] (StaticAuthoring, no fallback), Class A Strict
    # (emit-then-throw, emit never the control flow), Class B MissingProperty with/
    # without fallback -> exactly [MissingProperty] ([FallbackApplied]), Class B
    # NullIntermediate/NotReadable/ConverterFailed (+ fallback) -> exact codes,
    # Class B live OneWay SetTargetFailed (first push silent, S242/S243 parity),
    # Class B live TwoWay WriteBackRejected (source untouched), HEADLINE detach/
    # lifecycle -> [Detached] once + Class B + never throws, and the
    # diagnostics≠control-flow proof (NO-OP vs recording sink -> identical
    # TransferResult + target). ADR-016 + ADR-018 honored. NO-GAP: no new
    # forward contracts (S246 RelayCommand is the next chain link).
    BindingFailure_test.cpp
    # S247 (dep:S246) — RelayCommand TESTS. Verifies the S247 title against the
    # REAL vaml::RelayCommand through the REAL vaml::ICommand interface where it
    # matters: invoke (Execute), CanExecute, CanExecuteChanged — full, no stub.
    # Covers the execute-only always-executable default, a predicate governing
    # CanExecute per parameter, Execute invoking the action with the exact
    # parameter Value, subscribe -> NotifyCanExecuteChanged fires once, multiple
    # subscribers fire in REGISTRATION order, remove removes one + the remainder
    # fire + re-add appends, distinct monotonic tokens, zero-subscriber safe
    # no-op, side-effect-free CanExecute (fires nothing), a Value::Null()
    # parameter, the MOVE-ONLY transfer contract (post-move fires, moved-from
    # inert, move-assign re-arms), and the re-query contract (a captured flag
    # flips CanExecute + a subscribed handler observes via NotifyCanExecuteChanged).
    # Pure value-domain — registers no property names. ADR-018 zero locks.
    RelayCommand_test.cpp
    # 11n-1 — AUTOMATIONPROPERTIES (vaml::core): the PresentationCore static
    # attached-property class (Name/AutomationId/HelpText/ItemStatus/
    # IsOffscreenBehavior), reusing the existing DependencyProperty/PropertyId/
    # SetResult machinery (NO new base). Typed static round-trip + real-change
    # discipline + validate gate + corpus-doc authoring on a UIElement.
    AutomationProperties_s11n1_test.cpp
    # 11n-2 — THE ICOMMAND SPINE (vaml::core): RoutedCommand : ICommand
    # (DECISION-1: ONE interface, no bridge) + CommandManager (table +
    # RequerySuggested) + InputGesture->KeyGesture/MouseGesture +
    # InputBinding(Freezable,ICommandSource)->KeyBinding/MouseBinding +
    # Button/RepeatButton/MenuItem upgraded to ICommandSource (real ICommand*
    # Command DP executing on raise_click, CanExecute-gated).
    ICommand_s11n2_test.cpp
    # 11n-2 — Freezable invariant (isolated, lightweight TU so the MSVC PCH
    # heap does not exhaust when editing the heavy Element-context test).
    Freezable_s11n2_test.cpp
    # 11n-3 — FRAMEWORKTEMPLATE + ITEMSPANELTEMPLATE (vaml::core): unify the
    # FrameworkTemplate base under ControlTemplate + DataTemplate (target-type
    # on ONE shared slot; DataTemplate.DataType maps to it) + add
    # ItemsPanelTemplate (the panel recipe ItemsControl.ItemsPanel resolves).
    FrameworkTemplate_s11n3_test.cpp
    # 11n-4 (foundation) — the ObservableCollection notification spine: a
    # VAML-native ObservableCollection raises PropertyChanged(Count/Item[]) +
    # CollectionChanged in WPF order on every mutation (Add/Insert/Remove/
    # RemoveAt/Clear/SetAt/Move) with the token + real-change discipline.
    ObservableCollection_s11n4_test.cpp
    # 11n-4 (main, step 1) — the BindingBase recipe family: MarkupExtension
    # base + BindingBase -> Binding/MultiBinding/PriorityBinding. REUSES the
    # S240-S245 BindingExpression engine (make_spec carries the input).
    BindingBase_s11n4_test.cpp
    # 11n-4 (main, step 2) — the IWeakEventListener weak-lifetime contract:
    # a subscribed listener receives ReceiveWeakEvent; a COLLECTED listener is
    # dropped (the weak bridge holds no strong reference — the source can be
    # collected while the binding lives; no leak, no dangling call).
    IWeakEventListener_s11n4_test.cpp
    # 11n-4 (main, step 3) — the CollectionView live read model: DispatcherObject
    # affinity + ICollectionView read/navigation + INotifyPropertyChanged(Count) +
    # the DECISION-2 change-log (default sync fill==drain, zero locks) + the
    # opt-in cross-thread budget-drain via drain_one_pass() with re-queue; the
    # weak-lifetime subscription (a collected view is dropped, no leak).
    CollectionView_s11n4_test.cpp
    # 11n-4 (main, step 4) — the ItemsControl reactive host: incremental per-item
    # container add/remove on the bound ObservableCollection's CollectionChanged
    # (mutate -> the bound ItemsControl reflects the change live); weak/detach-on-
    # destroy lifetime (a destroyed ItemsControl no longer reacts).
    ItemsControl_s11n4_test.cpp
    # S247_1 (dep:S247) — Bindable-property convenience layer (vaml/mvvm):
    # PROPERTY_BINDABLE(type, Name) + the vaml::mvvm::set_property free template
    # over the S240/S241 core. Verifies the macro's typed backing field + getter/
    # setter, the REAL-change contract (same-value set -> false, no store write,
    # no signal), the genuine S241 PropertyChanged (id, old, new) firing with the
    # right id, independence of multiple bindable props, reader parity through
    # observable_object_reader + the S240 evaluator, direct (non-macro)
    # set_property usage, and Color/Thickness round-trip through the bounded
    # Value store. NO runtime DI, NO reflection — plain C++ templates. ADR-018
    # zero locks. [VIEWER GROWTH: consumed at S256.]
    PropertyBindable_test.cpp
    # S250 (dep:S247_1) — STATIC APP-OWNED COMPOSITION (docs + audit; the lib
    # ships NO DI). Audit (grep-refactor-gate) proves the library ships NO
    # CompositionRoot type, NO runtime container, NO ViewModelLocator, NO
    # pub/sub anywhere in src/core/include, src/vulkan/include,
    # src/presentation/include — only the documented pattern exists. The docs
    # (docs/adr/ADR-LOG.md ADR-006/ADR-008 + docs/guide/03-mvvm-core.md §3.4)
    # are revised in place to state plainly: the library ships NO composition
    # type; the engineer authors their own VM/repository/command construction
    # via PLAIN CONSTRUCTORS + their wiring; the lib only DOCUMENTS the pattern.
    # SRP: docs-only (no code changes). NO-GAP: S250_1 (accessors) + S251
    # (app-constructed VM tests) prove the pattern at the binding level.
    # S250_1 (dep:S250) — ONE CHANNEL, TWO CONSUMERS (ADR-016) via a PLAIN
    # ACCESSOR on EACH layer, NOT a library DI slot: the VM-layer accessor
    # (vaml/mvvm/diagnostics.h: vaml::mvvm::binding_diagnostics /
    # set_binding_diagnostics / binding_policy_default) + the view/control-layer
    # accessor (vaml/core/BindingAccess.h: vaml::view_binding_diagnostics /
    # set_view_binding_diagnostics / view_binding_policy_default), BOTH
    # forwarding to the SAME core channel (BindingDiagnostics.cpp's atomic
    # current sink) — one sink, two consumers. The accessors are pure forwards;
    # zero state, zero injection, zero new locks (ADR-018). BindingAccess_test
    # proves identity (VM accessor == view accessor), emission through both
    # directions, policy-default agreement (Fallback) + the not-a-DI-slot
    # forward-only contract. Pure value-domain — registers no property names.
    BindingAccess_test.cpp
    # S251 (dep:S250) — APP-CONSTRUCTED VM-WITH-INJECTED-SERVICE tests: the app
    # authors its OWN VM (real vaml::ObservableObject + PROPERTY_BINDABLE) and
    # passes its OWN service in via PLAIN CONSTRUCTOR WIRING (no library
    # container, no CompositionRoot) — then VAML binds ONE-WAY (S243 live) and
    # TWO-WAY (S244 write-back) to that VM, and a RelayCommand invoked from the
    # VM calls the INJECTED service + its resulting property change auto-pushes
    # through a one-way binding to a real DependencyObject target. Proves the
    # S250 "engineer wires, we bind" headline. Registers S251-unique object-scoped
    # DPs. ADR-018 zero locks.
    VmAgnosticInjection_test.cpp
    # S252 (dep:S251) — BindingMarkup: the {Binding ...} / {Command ...} markup
    # parser (the S2-tag resolution point). Pure value-domain — registers no
    # property names. Covers the {Binding} path + Mode variants, {Command}, kind
    # None (StaticResource/x:Null), and malformed -> structured malformed flag.
    BindingMarkup_test.cpp
    # S252 (dep:S251) + S253 (dep:S252) — VamlReader markup {Binding} resolution:
    # BindExtensions resolves the deferred S2 tag into a LIVE BindingExpression
    # against a data context (the app-constructed S250/S251 VM) + target DP,
    # applying the first transfer + the live S243 one-way re-push; Mode=TwoWay
    # arms the S244 write-back end-to-end; malformed {Binding} -> a Class A
    # VamlReaderException(MalformedBindingMarkup); kind None (StaticResource)
    # stays deferred. S253 {Command DoIt} is left deferred, then resolved +
    # invocable via the reader's command registry + the S246 ICommand surface.
    VamlReader_binding_test.cpp
    # S221 (dep:S220) — headless suite over the viewer's load_file seam. Compiles
    # the ACTUAL seam source (vaml_viewer/load_file.cpp) into the test target so
    # the golden-fixture tests exercise the exact code the CLI runs (single
    # source of truth across the apps + the test — ADR-021 consumer path,
    # never a duplicate copy). Deterministic through load_text (pure seam) with
    # a real temp-file I/O case through load_file.
    ViewerLoadFile_test.cpp
    ../../vaml_viewer/load_file.cpp
    # S222_1 (dep:S222) — file-watch LIVE RELOAD headless suites. Compiles the ACTUAL
    # seam sources (vaml_viewer/file_watch.cpp + vaml_viewer/live_reload.cpp) into the
    # test target so the golden-fixture tests exercise the exact code both apps run
    # (single source of truth, ADR-021 consumer). FileWatch_test proves the pure
    # decision table + the real-file lifecycle; LiveReload_test is the GOLDEN proof
    # (edit → reload → same tree) + the reload_action table.
    FileWatch_test.cpp
    LiveReload_test.cpp
    ../../vaml_viewer/file_watch.cpp
    ../../vaml_viewer/live_reload.cpp
    # S223 (dep:S222_1) — drag-and-drop → reopen DECISION seams (vaml_viewer/
    # drop_reopen.h, the PURE drop-dispatch half — is_vaml_drop + drop_choice).
    # Header-only like live_reload.h's reload_action table (compiled from the
    # vaml_viewer include path, ADR-021 single source of truth). The reopen
    # HANDLER is the S222_1 apply_reload machinery (golden in LiveReload_test).
    ViewerDropPlan_test.cpp
    # S256 (dep:S253) — VIEWER-GROWTH: the reload populates a VM (plain ctor;
    # NO DI) + renders `{Binding}` (the S240–S252 binding path visible at the
    # viewer boundary). Headless through vaml_viewer/viewer_binding.h (the S256
    # seam — the app-constructed VM + run_viewer_binding_plan, the ADR-021
    # consumer path): proves the S250/S251 app-constructed VM (plain ctor +
    # injected service), the pure bind-render decision table, the REAL plan
    # runner resolving `{Binding Dim}` onto the target UIElement Opacity DP
    # (the S242 first transfer — the visible dim the S208 encoder folds), and
    # the S243 LIVE WIRE staying armed through the RETAINED reader (a later
    # set_Dim re-pushes the bound Opacity). Registers no S256-unique DPs (binds
    # onto the REAL UIElement Opacity DP, S120). ADR-018 zero locks.
    ViewerBindingPlan_test.cpp
    # S620 (dep:S605) — VIEWER SEED CONTEXT (Sprint 11q root B1): vaml_view
    # injects a SEED/placeholder data-context (a plain ObservableObject whose
    # properties derive deterministically from the authored single-segment
    # {Binding} paths — the property name AS TEXT) BEFORE BindExtensions so a
    # bound-but-data-empty .xaml renders visible placeholder content instead of
    # black/transparent. Headless through vaml_viewer/viewer_seed_context.h
    # (the S256 ADR-021 consumer precedent): the pure seed-render decision table,
    # the seed function (single-segment -> name-as-text; multi-hop NOT seeded,
    # recorded scope), the REAL plan runner (run_viewer_seed_plan) landing the
    # seed TEXT on the target Text DP, the seed-disabled null-context control,
    # + a load-failure reports structured detail (never silent). VIEWER-ONLY,
    # zero lib change. ADR-018 zero locks.
    ViewerSeedContext_s620_test.cpp
    # S621 (dep:S620) — PLACEHOLDER BRUSH/VALUE SEEDING (Sprint 11q root B2): the
    # S620 text-only seed is upgraded to be TYPE-AWARE on the TARGET DP's declared
    # bound type, so a bound-but-data-empty doc whose {Binding} targets a
    # BRUSH/OPACITY/COLOR DP renders VISIBLE (never transparent/black). Headless
    # through vaml_viewer/viewer_seed_context.h (the S256 ADR-021 consumer
    # precedent): the deterministic seed primitives (FNV name hash -> opaque
    # saturated Color; non-zero BrushId; Opacity -> 1.0), seed_typed_bindings
    # (Color-typed Background -> opaque non-black Color; BrushId-typed Foreground
    # -> non-zero id), run_viewer_seed_plan landing the visible fill + full
    # Opacity, + the deterministic same-doc-same-color re-run. VIEWER-ONLY, zero
    # lib change. ADR-018 zero locks.
    ViewerSeedBrush_s621_test.cpp
    # S329_1 (dep:S323) — VIEWER-GROWTH INTERACTIVE: a click on a rendered element
    # -> a routed ClickEvent (S320/S321) -> the markup handler (S322) -> the VM ->
    # the live binding repaints. Proves "input works in the live viewer" headlessly
    # through vaml_viewer/viewer_interactive.h (the ADR-021 consumer path; the
    # S256 precedent). Registers no S329_1-unique DPs. ADR-018 zero locks.
    ViewerInteractivePlan_test.cpp
    # S224 (dep:S223) — the viewer CLI `--help` ENTRY seam (vaml_viewer/cli.h,
    # the PURE cli_action/cli_usage decision layer) + the RENDERED-VIEW PAN & ZOOM
    # view model (vaml_viewer/view_transform.h, the PURE ViewState seams folding
    # the S208 Matrix2D). Both header-only, compiled from the vaml_viewer include
    # path (ADR-021 single source of truth) — headless, no window/runtime.
    ViewerCli_test.cpp
    ViewerViewState_test.cpp
    # S400 (dep:S368) — the Text control + the pure TextLayout seam (vaml::core;
    # the CORE half — wrap/advance math + the real Text DPs + MeasureOverride +
    # the foreground BrushId resolution). The Material/TextGlyph render half
    # lives in TextGlyphPlan_test.cpp (vaml-vulkan-tests) + ViewerTextMaterial_
    # test.cpp (vaml-presentation-tests).
    Text_test.cpp
    # S401 (dep:S400) — the Button control (the S087 Button MINIMAL-REAL seed
    # RESOLVED at S401): the real re-based Button (IsEnabled DP + the Click
    # routed event + the hover/pressed/disabled visual states + Measure). The
    # material + the classifier half live in the vulkan/presentation targets.
    Button_test.cpp
    # S402 (dep:S401) — the TextBox control (the S087 TextBox MINIMAL-REAL seed
    # RESOLVED at S402): the real re-based TextBox (Text/AcceptsReturn DPs,
    # caret/selection model, key-driven editing, single/multi-line Enter, the
    # S244 two-way write-back on an edit, the S400 wrap Measure). The material
    # + classifier half live in the vulkan/presentation targets.
    TextBox_test.cpp
    # S403/S404/S405 (dep:S402/S403/S404) — the Slider / CheckBox / ScrollViewer
    # controls (the S087 seeds RESOLVED at S403/S404/S405 — all re-based onto
    # UIElement): the combined core controls suite (Slider Value/Min/Max + the
    # value-changed routed event + thumb-drag; CheckBox nullable IsChecked +
    # IsThreeState + the WPF on-toggle cycle; ScrollViewer offset/clipping/wheel).
    # The material + classifier half live in the vulkan/presentation targets.
    Controls_test.cpp
    # S406 (dep:S405) — Focus + tab order + Enter-activates-default + routed key
    # events: extends the S325 FocusManager (default-button + the Enter
    # activation). The material/classifier half lives in the vulkan/presentation
    # targets.
    Focus406_test.cpp
    # S407 (dep:S406) — the Sprint-10 Milestone: every S10 control is a real
    # UIElement re-base (Text/Button/TextBox/Slider/CheckBox/ScrollViewer/Icon),
    # each registered concrete + tested, no DependencyObject-only seeds remain.
    Milestone407_test.cpp
    # S440 (dep:S408) — the dedicated Window RE-BASE test (core). Window is the
    # app-shell root of Sprint 11's in-repo v1 viewer; it is re-based onto
    # UIElement here (resolving the S087 `[MINIMAL REAL] Element Window` sentinel
    # at its own step — NO-GAP, not a backfill). Proves Window IS-A UIElement,
    # resolves via the S087 factory by name, hosts EXACTLY ONE content child (the
    # WPF-faithful single-content slot), and lays its content child out to FILL
    # its box (the implicit single-child layout — a Window root RENDERS content).
    Window_rebase_test.cpp
    # Sprint 11d (S480–S486) — the core display + input controls (core:
    # Label/Border/shapes/Image/ProgressBar/PasswordBox/GroupBox/Expander/
    # Separator/StatusBar DPs + measure + the S480–S485 core surfaces). The
    # classifier/material halves live in the vulkan/presentation targets.
    Label_test.cpp
    Border_test.cpp
    Shapes_test.cpp
    Image_test.cpp
    ProgressBar_test.cpp
    PasswordGroupStatus_test.cpp
    # S440 (dep:S408) — app-shell authored + MainView.vaml + the S120/S121 gap
    # closure (AppShellPlan_s440_test.cpp) is compiled into the presentation
    # target below.
    # S441 (dep:S440) + S442 (dep:S441) — the app-shell MainViewModel (final
    # ObservableObject + PROPERTY_BINDABLE props the markup binds: Text/Checked/
    # SliderValue/Dim/Status) + RelayCommands (S246/ICommand) wired to the S442
    # AppShellDemoService via PLAIN CONSTRUCTORS (the S250/S256 wiring pattern),
    # + the S442 static composition seam (build_app_shell_composition). Compiled
    # from the vaml_viewer include + the REAL app_shell_vm.cpp (ADR-021).
    AppShellViewModel_test.cpp
    ../../vaml_viewer/app_shell_vm.cpp       # S441/S442: the VM + service impls (single source of truth)
    # S443 (dep:S442) — app-shell ↔ MainViewModel wired via {Binding}+{Command}:
    # the authored MainView.vaml driven through the S252/S253/S322 reader path
    # (set_data_context + BindExtensions + register_event("Click")/bind_class_handler
    # + BindEvents), reusing/extending the S256/S329_1 plan pattern into
    # run_app_shell_binding_plan (retained reader/VM alive — S243/S244 wires armed).
    # Proves one-way first-transfer; VM set re-pushes the target DP; TextBox.Text
    # two-way write-back (S244); {Command} resolves to the VM RelayCommand + Click
    # via BindEvents runs handler → VM → binding repaint; malformed binding →
    # structured never-silent error. Header-only seam (app_shell_binding.h), no TU.
    AppShellBinding_test.cpp
    # S445 (dep:S444) — the app-shell E2E VERTICAL SLICE (headless): the full
    # authored MainView.vaml driven end-to-end through the S443/S445 binding plan
    # against the retained reader/VM + the target DPs. Proves RENDER (finalized
    # Window), CLICK (RunButton → routed Click → handler → VM → one-way Status
    # repaint), TYPE (TextBox two-way → VM Text), SLIDE (the S445 SliderValue
    # TwoWay wire → VM prop), CHECK (the S445 app-owned CheckBox↔VM wire → VM
    # Checked), + a cohesive flow (all four drive the same VM + bound targets).
    AppShellE2E_test.cpp
    # S320+S321 (dep:S292/S320) — Signal<T> + RoutedEvent primitive + the routed-
    # event engine (bubbling + tunneling + handled over the REAL parent chain).
    RoutedEvent_test.cpp
    # S322 (dep:S321) — markup event wiring: Click="OnClick" -> handler on the
    # x:Class owner via the S322 class-owner registry + the S320/S321 engine.
    VamlReader_event_test.cpp
    # S323 (dep:S322) — hit-testing (deepest/topmost/z/clip/visibility) + the
    # InputMarshaller (input -> routed events; the S160 resolution point).
    S323_Input_test.cpp
    # S595a (dep:S595) — `UIElement.IsHitTestVisible` (core Rail 1): the REAL Bool
    # DP (default true, NOT inherited) + the HitTestAt skip (an element with
    # IsHitTestVisible=false still renders but does NOT intercept input — the WPF
    # UIElement.IsHitTestVisible/HitTestCore model, decoupled from Visibility).
    # Default true, typed round-trip + Set/Get parity, the headline (Visible +
    # false -> skips for hit-test while still RENDERED), the Visibility decoupling,
    # the corpus-shaped Bool authoring, + the NOT-inherited contract.
    ViewerHitTest_s595a_test.cpp
    # S324 (dep:S323) — a click hit-tests a real element and raises a bubbling
    # routed event with the correct source: the formal end-to-end gate.
    S324_ClickFlow_test.cpp
    # S325 (dep:S324) — keyboard focus + routed key events (bubble): the
    # Focusable DP, FocusManager tab-order + RaiseKeyRouted.
    S325_Focus_test.cpp
    # 11n-6 (dep:S121/S124/S550/S323) — ADORNER + VISUALTREEHELPER, CPU side
    # (the standard BOTH-LANE headless suite; the step's GPU/[both apps, not CI]
    # lane — encode_adorner_tree in the vulkan encoder — is NOT a ctest here).
    # VisualTreeHelper.GetParent/GetChildrenCount/GetChild over real S121 trees +
    # GetDescendantBounds (the S124 final_rect union) + the Adorner
    # measure-to-adorned-size + GetDesiredTransform default + the AdornerLayer
    # Add/Remove/Update/GetAdorners/GetAdornerLayer(static walk) attach/detach
    # + z-order + the AdornerDecorator host. ZERO MINIMAL REAL.
    VisualTreeHelper_s11n6_test.cpp
    # 11k-A (dep:S11n6/11k_12/S554) — STICKYNOTE + CAF ANNOTATION ENGINE, core:
    # the plain CAF model (Annotation/AnnotationResource/AnnotationService +
    # IAttachedAnnotation + the StickyNoteTokens token<->name authority) + the
    # StickyNote control (DP surface + the SNC<->annotation bridge + the
    # anchored-element binding) + the content-host abstraction
    # (StickyNoteContentControl abstract base + StickyNoteRichTextBox (Text) +
    # StickyNoteInkCanvas (Ink) behind Save/Load/IsEmpty/Type + the MaxBufferSize
    # guard) + the S-kA-4 adorner integration (GetDesiredTransform composes the
    # PositionTransform onto the offered transform; AdornerHitTest RESOLVES the
    # 11n-6 forward token; StickyKeepOnPage page-boundary clamp). ZERO MINIMAL REAL.
    StickyNote_s11ka_test.cpp
    # S600 (11p dep:S596) — VALUE/TYPE-AWARE CONVERSION root A1: the literal
    # converter now binds to the DP's DECLARED enum domain (EnumDomainRegistry;
    # WPF-true ordinals + symbolic DP defaults; cross-domain wrong name ->
    # MalformedValue; the Dock="Left"->0 A1 wrong-typed fix). Shared by both
    # readers (S2 + S7 parity).
    ValueTypeAware_s600_test.cpp
    # S601 (11p dep:S600) — GEOMETRIC/UNIT VALUE TYPES root A2: GridLength as a
    # first-class registered converter (parse_grid_length: Auto/Star/Pixel) +
    # the Grid track authoring units + typed enum values.
    GeometricValue_s601_test.cpp
    # S602 (11p dep:S601) — COLOR FIDELITY root A3: parse_color accepts the WPF
    # `#RGB` (3-digit) and `#ARGB` (4-digit, ALPHA-FIRST) shorthand (WPF
    # ParseHexColor), plus the 6/8-digit + named forms unchanged.
    ColorFidelity_s602_test.cpp
    # S603 (11p dep:S602) — BRUSH property-element AUTHORING ORDER root A4:
    # GeometryDrawing accepts .Geometry/.Pen/.Brush (WPF: no ContentProperty);
    # LinearGradientBrush accepts BOTH bare <GradientStop> (WPF GradientStops
    # ContentProperty) and the `.GradientStops` property-element.
    BrushAuthoring_s603_test.cpp
    # S604 (11p dep:S603) — STRUCTURED-ERROR taxonomy tightening root A5: the
    # A-class failure arms fire the precise structured exception (MalformedValue/
    # UnknownProperty) naming type + literal + the offending fragment, never a
    # message catch-all.
    StructuredError_s604_test.cpp
    # S643a (gap-closure dep:S643) — HEX-COLOR LITERAL ON BrushId DPs (the
    # 11k-4 ~ 11k-6 recorded NO-GAP, RESOLVED): `#RRGGBB` (and Background/Fill/
    # Stroke/BorderBrush) on BrushId DPs parse + render in BOTH readers.
    # Ground truth: WPF's Generated BrushConverter -> Parsers.ParseBrush is a
    # PURE context-free type-level converter (no id registry/dedup/collision) —
    # VAML's only divergence is registering a fresh SolidColorBrush under
    # "Brush:<autoId>" on the TARGET element so the render-time
    # find_for_element/register-to-resolve seam resolves the BrushId. Headline:
    # TextBlock Foreground="#FFE8E8E8" + Rectangle Fill="Red" + Border
    # BorderBrush="#80808080" (alpha honored) load with NO throw in both
    # readers, the DPs carry BrushIds (auto-id >= kAutoBrushIdBase), and
    # resolve_foreground_color returns the parsed Color (register->resolve seam).
    # NUMERIC literal stays a brush id (GeometryDrawing convention); a
    # NON-UIElement target (GeometryDrawing.Brush) or a malformed literal fails
    # loud (MalformedValue) — never silent (NO LAZY LLM). Gated through the real
    # vaml_viewer <xaml> load so the smoke .xaml is proven loadable by the real
    # actual-frame producer.
    HexBrushId_s643a_test.cpp
    # S643b (BRUSH-OBJECT DP closure, D1/D2/D3): the enumerated paint DPs hold
    # Brush OBJECTs (Value::Brush); SAME literal -> SAME SHARED FROZEN brush
    # (D3); a Style setter + authored literal CO-OCCUR on ONE element without the
    # id/registry seam collision (seam-2 regression); the object round-trips
    # through resolve_foreground_brush asserting .color(); cross-Load auto-id
    # reuse cannot resolve into a prior tree (process-lifetime allocator).
    HexBrushId_s643b_test.cpp
    # S326/S327 (Dispatcher/Task/async) are DEFERRED to Sprint 11a (the
    # multithreaded-UI construction) — NOT tested in Sprint 8 (single-threaded).
    # NO S326/S327 test TUs are present in this target.
)

# The test target is held to the same strict compile bar as the libraries.
vaml_apply_compiler_policy(vaml-core-tests)

# vaml-core public include (for <vaml/version.h>) — strict /WX applies here.
# + deps root marked SYSTEM so vendored doctest is treated as an *external*
# header on MSVC (excluded from /W4 /WX): upstream doctest triggers benign
# C5285 (std::tuple specialization false-positive on new MSVC), which must not
# fail our own strict bar.
target_include_directories(vaml-core-tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/core/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/core/src  # test-only seam: S141 InternStore internal header
    ${CMAKE_CURRENT_SOURCE_DIR}/../../vaml_viewer    # S221: the viewer's load_file.h (the consumer seam's header)
)
target_include_directories(vaml-core-tests SYSTEM PRIVATE
    ${VAML_DEPS_DIR}
)

# On MSVC, keep external (vendored) headers fully quiet so /WX only governs our
# own sources. /external:I is emitted by the SYSTEM dirs above; /external:W0
# makes those headers warning-free by default.
if(MSVC)
    target_compile_options(vaml-core-tests PRIVATE /external:W0)
else()
    # Clang/Linux: fully suppress the `#warning` diagnostic family. vendored
    # doctest includes the compiler-provided <ciso646> ONLY for clang (a libc++
    # detection heuristic) — on GNU libstdc++ that header carries a benign C++20
    # `#warning`. We never use libc++, so the heuristic is meaningless here; the
    # noisy Rust-style diagnostic must not pollute a warning-clean build. ciso646
    # is a system header we cannot patch, so we hide the family for the test
    # target. Every OTHER warning stays an error (strict bar intact).
    target_compile_options(vaml-core-tests PRIVATE "-Wno-#warnings")
endif()

# Link the real library — proves an external consumer can consume vaml-core.
# S643a adds the S7 compiled reader to this target (the compiled-path parity
# half of the hex-color BrushId test) — vaml-tools links vaml-core transitively.
target_link_libraries(vaml-core-tests PRIVATE vaml-core vaml-tools)

# S643a — the real vaml_viewer <xaml> gate: the test loads the COMMITTED
# sample.s643a.xaml via the real actual-frame producer's seam (vaml::load_file).
# VAML_VIEWER_DIR is the repo path to vaml_viewer/ at compile time (mirrors the
# S643 VAML_UI_TESTER_DIR convention; repo root is CMAKE_SOURCE_DIR).
target_compile_definitions(vaml-core-tests PRIVATE
    VAML_VIEWER_DIR="${CMAKE_SOURCE_DIR}/vaml_viewer"
)

# Register with CTest. Per-case discovery via doctest_discover_tests is deferred
# to a follow-up (scoped decision for S005: harness proven first; documented,
# not a silent omission).
add_test(NAME vaml-core-tests COMMAND vaml-core-tests)

# ============================================================================
# vaml-tools-tests — S280 (dep:S255) headless tests of the vamlcc compiler.
# Links the real vaml-tools library (which PRIVATE-links vaml-core), so the
# S280→S283 suites exercise the S2 scanner + factory/value/property tables the
# compiler parses and resolves against — single source of truth, ADR-021
# consumer pattern, never a spawned subprocess in CI.
# ============================================================================
add_executable(vaml-tools-tests
    smoke_test.cpp         # doctest main (DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN), same as vaml-core-tests
    Vamlc_s280_test.cpp
    Vamlc_s280_1_test.cpp
    VbamlSchema_s281_test.cpp
    VbamlSerializer_s282_test.cpp
    Vamlc_s283_test.cpp
    # S284 (dep:S283) — GOLDENS: a full VAML file compiles to a .vbaml with a
    # correct token stream. TEST-ONLY golden gate over compile_to_bytes() — the
    # produced token stream asserted DECODED FROM REAL BYTES (magic/version,
    # schema tables, element-id records in document order, attribute
    # flag/extension/binding/target-prop bits, string-table dedup) + the S282
    # byte-identity + decode-equality re-proof on the golden + positive/negative
    # controls (clean-minimal compiles; bad magic -> VbamlMalformedBuffer).
    Vamlc_s284_test.cpp
    # S285 (dep:S284) — Runtime VBamlReader (vaml::tools): bytes -> DependencyObject
    # tree (InitializeComponent-style). Compiles a golden .vaml to bytes then loads
    # through the REAL compiled-path reader; asserts root type, retained count/order,
    # parent chain, converted literal props (incl. attached dotted keys) + the S285
    # error taxonomy (UnknownProperty/MalformedValue/MalformedBuffer, exported
    # VBamlException element-id + detail).
    VBamlReader_s285_test.cpp
    # S452 (dep:S451) — PROPERTY-ELEMENT authoring grammar, COMPILED-PATH (S7)
    # parity. The S7 vamlcc flat-property-element grammar reproduces the SAME
    # DP-set outcome as the S2 text reader for both value kinds: literal-content
    # folded as a parent attr (propertyElement bit) Sets the parent's DP; object-
    # value emitted as a marked child (propertyElementTarget) Sets the parent's
    # DP to UntypedPtr AND is excluded from the S121 visual-children transfer;
    # unknown-dotted -> VBamlException(UnknownProperty).
    PropertyElementS7_s452_test.cpp
    # S470 (dep:S466) — DockPanel control RESOLVED (11c): the ONLY missing layout
    # container. Attached DockPanel.Dock DP (resolves the S462-recorded NO-GAP),
    # the WPF-faithful dock-stacking Measure/Arrange (Left/Right consume width,
    # Top/Bottom consume height, last-child Fill takes the remaining), DesiredSize
    # = Σ tracks, dirty-respect (S128), registered built-in 16 -> 17.
    DockPanel_test.cpp
    # S471 (dep:S470) — RadioButton control RESOLVED (11c): IsChecked + the
    # honest single-parent exclusive group semantic + routed Checked/Unchecked,
    # registered built-in 17 -> 18.
    RadioButton_test.cpp
    # S472 (dep:S471) — ComboBox control RESOLVED (11c): Items/ItemsSource +
    # SelectedIndex/SelectedItem + SelectionChanged + the dropdown interaction
    # (is_open/open/select_item), registered built-in 18 -> 19.
    ComboBox_test.cpp
    # S473 (dep:S472) — ListBox + ListView controls RESOLVED (11c): the shared
    # item-selection base + ItemTemplate property-element authoring -> items
    # render authored content through the S364 seam, registered built-ins 19->21.
    ListBoxListView_test.cpp
    # S286 (dep:S285) — Reader instantiates via factory registry, sets props,
    # attaches deferred events (S8). The full compiled-path deferred surface:
    # x:Name/x:Class/x:Key registries (DuplicateName/ClassOnNonRoot/root_class),
    # {Binding} DeferredExtensions recorded verbatim (NOT set/resolved), event
    # attach via register_event -> DeferredEventHandler (never unknown-property),
    # per-Load clearing + error-taxonomy distinctness. Parity of the deferred
    # api-shape with the S092 text reader is asserted structurally + behaviorally.
    VBamlReader_s286_test.cpp
    # S287 (dep:S286) — vamlcc integrated in CMake: custom command per .vaml ->
    # .vbaml embedded or sidecar. RESOLVES the S003 tools MINIMAL REAL marker.
    # Three proofs: (1) the embed generator units (write_embed + symbol
    # sanitization), (2) the CMake-WIRED format — the demo .vaml is compiled at
    # build time by vaml_compile_vaml() into BOTH a side-car .vbaml AND an
    # embedded C++ pair whose generated .cpp is COMPILED here as a real source
    # (VAML_S287_EMBED_CPP) so the test proves the embedded span == the sidecar
    # bytes AND the sidecar loads through the S285 reader, (3) the tools version
    # marker is now REAL tooling surface (S003 resolved; sentinel removed).
    Vamlc_s287_test.cpp
    # S288 (dep:S287) — Dual-path parity harness: runtime-parsed (S2 core
    # VamlReader) vs compiled (S7 tools VBamlReader over vamlcc->.vbaml bytes)
    # trees behaviorally identical (asserted). Drives BOTH real readers over the
    # same VAML source and asserts the per-axis comparator (compare_dual_path +
    # compare_dual_path_props) reports all green: root type, retained
    # count/order/types, parent chain, x:Name registry, deferred {Binding}
    # extensions, deferred event handlers, literal-prop converted values (incl.
    # attached dotted keys). Proven on the S284 golden + a focused control; the
    # harness is honest (no false-green). Release-consumer contract: S7 is the
    # release path, S2 the dev tool — parity, not duplication.
    VBamlReader_s288_parity_test.cpp
    # S1575 (dep:S1574, Sprint 11df) — D3 REFACTOR GATE: THE HOLDS-PIN (S2<->S7
    # parity half). Drives a three-same-name/different-owner Width doc
    # (FrameworkElement::Width / Icon::Width / StickyNote::Width) through BOTH
    # the S2 text reader and the S7 compiled reader; asserts the S288
    # DualPathParity comparator is all-green AND each Width resolves to its OWN
    # owner's distinct id (authored value) IDENTICALLY on both readers — no
    # cross-resolve. The reader-independent core pin lives in vaml-core-tests.
    DualPathParity_s1575_test.cpp
    # S289 (dep:S288) — Pack/identity: x:Class name mapping; embedded resource
    # lookup; release uses compiled only. Tests the REAL pack/identity layer
    # (PackUri parse matrix, ResourcePack register/resolve/dedupe-throws/
    # registered_keys order, the add_embedded "embedded resource lookup",
    # resolve_pack_uri pack-identity -> bytes seam) + the VBamlReader
    # InitializeComponent / InitializeComponentFrom compiled-release entries
    # (x:Class owner binding + class mapping + OwnerClassMismatch + the
    # no-text-parameter static_assert for "release uses compiled only").
    Pack_s289_test.cpp
    # S366 (dep:S365) — Dual-path shared style/template resolution parity: a
    # styling doc loads through BOTH the S2 text reader and the S7 compiled
    # reader; implicit-style + {StaticResource} resolution reach the SAME core
    # surface (find_implicit_style/apply_implicit_style/find_for_element)
    # identically on both paths. Proves S2+S7 agree on the styling RESOLUTION
    # surface. (Full resource-<authoring>-grammar in the S2/S7 parsers is a
    # recorded NO-GAP forward surface; the mechanism tokens S360–S365 ship the
    # resolution engine this test drives through the shared core functions.)
    TemplateParity_test.cpp
    # S369 (dep:S368) — VIEWER-GROWTH: live re-skin on template/style/brush edit.
    # The S9 anti-grave-whistle gate token. Compiles the REAL viewer seam
    # (vaml_viewer/viewer_restyle.h, ADR-021) into the test target: the pure
    # re-skin decision table + the plan runner that re-Loads a styled .vaml and
    # applies an EDITED brush through the S364 state/brush-DP engine — the
    # rendered fill re-skis live (edited red -> green). Missing target readable,
    # bad markup fails with structured detail.
    ViewerRestylePlan_test.cpp
    # S455 (dep:S454) — VIEWER-GROWTH(11a): the RESOURCE/STYLE authoring grammar
    # (S453 + S454) driving a LIVE re-skin. Extends the S369 viewer_restyle.h seam
    # with run_viewer_style_restyle_plan: a styled .vaml (authored ResourceDictionary
    # + implicit Style) is re-Loaded + the authored implicit Style re-applied by
    # TARGET TYPE (apply_implicit_style) — the re-skin headline driven from the
    # fresh authoring grammar. Proves the authored <Setter> lands on the target,
    # an authored-Background edit re-skis red->green, an EXPLICIT-only style does
    # NOT auto-re-skin (implicit only, never silent), missing target + bad markup
    # are readable (never silent).
    ViewerRestyleS11a_s455_test.cpp
    # S460 (dep:S456) — BRUSH AUTHORING: LinearGradientBrush + GradientStop (11b).
    # The S2 text reader authors a gradient brush from real .vaml: an authored
    # <LinearGradientBrush x:Key> (StartPoint/EndPoint + an authored
    # <LinearGradientBrush.GradientStops> list of <GradientStop Color Offset>)
    # is captured BY its x:Key as an S360 Object resource, the authored stops +
    # start/end settle into the brush's data model, and the gradient registers +
    # resolves by id through the S460 "Brush:<id>" convention
    # (resolve_foreground_color recognizes a gradient's scalar representative
    # color — the same BrushId path a SolidColorBrush rides). The element registry
    # gate grows 14 -> 16. [MINIMAL REAL LinearGradientBrush — RESOLVED BY S465.]
    BrushAuthoring_s460_test.cpp
    # S461 (dep:S460) — MARKUP EXTENSIONS x:Static + x:Type (11b; the S2-tag
    # deferral CLOSED). The {Binding} markup parser recognizes the Static/Type
    # kinds; the reader resolves an app-registered static VALUE (`{x:Static
    # local:Constants.AppName}`, WPF tail-token lookup, S250 no-reflection) + a
    # type OBJECT (`{x:Type Button}`, Value::String for TargetType/ContentControl)
    # and pushes them onto the authored target DPs; an unresolved / malformed
    # static or type is a Class A structured reader error (never silent).
    MarkupStaticType_s461_test.cpp
    # S462 (dep:S461) — ATTACHED-PROPERTY AUTHORING + FrameworkElement Name (11b).
    # The generic dotted-key reader path authors attached DPs (Canvas.Left/Top
    # prove the path; Grid.Row/Grid.Column already worked), and a plain
    # `Name="submitButton"` attribute registers the object in the S092 name
    # registry ON PAR with x:Name (named() resolves; a duplicate -> the
    # DuplicateName authoring error, never silent). DockPanel.Dock is recorded
    # NO-GAP -> S470. ADR-018 zero locks.
    AttachedAuthoring_s462_test.cpp
    # S463 (dep:S462) — EVENT-ATTRIBUTE wiring for the authored set (11b): the
    # S322 markup-event wiring extends to Window Loaded/Closing (raised by the
    # Window), TextBox TextChanged (raised on the S402 edit commit), and the
    # RAISED-ATTACHED form StackPanel.Button.Click (a dotted event key whose
    # event TAIL "Click" routes + bubbles to the authored-on panel over the
    # Sprint-8 engine) — completing the S322 event-hook resolution for the
    # authored surface.
    EventAttr_s463_test.cpp
    # S464 (dep:S463) — COMMAND + CommandParameter attributes (11b): the S253
    # {Command} surface extended to a PARAMETERIZED execute. `Command="{Binding
    # SaveCommand}"` resolves the command BY NAME (the app-registered S253
    # registry); `CommandParameter="{Binding SelectedItem}"` provides a parameter
    # VALUE; VamlReader::ExecuteCommand(name, value) gates on S246 CanExecute then
    # invokes ICommand::Execute(Value) — the reader seam a Button/MenuItem command
    # drives. MenuItem.Header/Command/CommandParameter ride the same attribute
    # surface (element = S491/11e, recorded forward). ADR-018 zero locks.
    CommandParam_s464_test.cpp
    # S465 (dep:S464) — VIEWER-GROWTH(11b): the remaining-attribute surface rendered.
    # A fully-authored S11b sample (gradient brush S460 + x:Static/x:Type S461 +
    # attached props + Name S462 + event attrs S463 + Command/CommandParameter S464)
    # LOADS cleanly; resolve_gradient_fill() samples the authored gradient along
    # its stops (the vertex-sampled tint over the S206 solid-rect path — RESOLVING
    # the S460 LinearGradientBrush MINIMAL REAL seed at its own step, sentinel
    # removed); a wired Click + a parameterized Command execute visibly. Headless
    # Rail 1 (the [both-apps] window display stays the local gate). ADR-018.
    ViewerGrowth_s465_test.cpp
    # S293 (dep:S288) — VIEWER-GROWTH: vaml_viewer opens a COMPILED `.vbaml`
    # (the S280→S289 path visible). Compiles the REAL viewer seam
    # (vaml_viewer/compiled_open.h + the shared app.h) into the TOOLS test target
    # (it links vaml-tools: the compiled_open seam consumes vamlcc compile_to_bytes
    # + the S285 VBamlReader). Drives load_compiled_bytes over the REAL compiled
    # pipeline (malformed → typed failure; retained reader keeps named()/retained
    # alive), compile_to_vbaml → VBamlReader round-trip, load_compiled_file
    # (.vaml compiles-first vs .vbaml direct-load parity), and the
    # recompile-then-reopen contract (an edited source recompiles to a NEW tree).
    ViewerCompiledOpen_s293_test.cpp
    # S444 (dep:S443) — the vamlcc compile step for the app-shell's MainView.vaml
    # (release path). Compiles the REAL viewer seam (vaml_viewer/app_shell_compiled.h)
    # into the TOOLS test target (links vaml-tools: the S288 comparator + the S285
    # reader + the S289 pack). Proves .vbaml→VBamlReader decodes to the SAME live
    # tree as the text path (S288 parity), the on-disk MainView.vaml compiles +
    # decodes to the shell, the embedded span == the build sidecar (S287), the
    # sidecar loads (S285/S440 release file path), the embedded twin initializes
    # via InitializeComponentFrom (S289 single-exe path), and malformed bytes →
    # typed never-silent failure. Compiles the ACTUAL CMake-generated embed .cpp.
    AppShellCompile_test.cpp
    # S447 (dep:S446) — IN-REPO E2E INTEGRATION of the app-shell (lives in
    # vaml-tools-tests — it links vaml-tools so leg (D) can load the release
    # compiled sidecar, and it already hosts the S444 suite + the vaml_viewer
    # include). One coherent narrative across all FIVE surfaces: (A) text parse →
    # live Window tree (S440), (B) VM/binding/command wiring (S443), (C) each
    # interaction → VM props + bound target DPs (S445), (D) release-compiled +
    # dev-text serving the SAME named shell in ONE scene (S444 single-scene
    # contraction — NOT S444's per-path gold), (E) the LiveReload re-wire (S222_1:
    # edit → reload → fresh tree → binding plan re-run → S243/S244 wires re-arm).
    # Necessarily compiles the binding-plan + reload seam TUs (app_shell_vm.cpp +
    # load_file.cpp + file_watch.cpp + live_reload.cpp — the ADR-021 single source
    # of truth, per the S443/S445/S221/S222_1 precedent in the other targets).
    AppShellIntegration_test.cpp
    ../../vaml_viewer/app_shell_vm.cpp      # S447: run_app_shell_binding_plan + the VM/composition impls
    ../../vaml_viewer/load_file.cpp         # S447/S221: the reload load path (vaml::load_file)
    ../../vaml_viewer/file_watch.cpp        # S447/S222_1: the file watcher (LiveReload core)
    ../../vaml_viewer/live_reload.cpp       # S447/S222_1: the reload coordinator
)

# Link the S287 test against the CMake-generated embed source (compiles the
# ACTUAL generated code — ADR-021 single source of truth) + the sidecar path.
# The generated .vbaml/.h/.cpp are produced by the vamlcc_demo_main custom
# target; the test must DEPEND on it so the files exist before the test
# compiles and includes the generated header.
if(VAML_S287_EMBED_CPP AND VAML_S287_EMBED_HDR)
    target_sources(vaml-tools-tests PRIVATE "${VAML_S287_EMBED_CPP}")
    target_include_directories(vaml-tools-tests PRIVATE "${VAML_S287_EMBED_INC}")
    target_compile_definitions(vaml-tools-tests PRIVATE
        S287_DEMO_VBAML="${VAML_S287_EMBED_SIDECAR}"
        S287_DEMO_EMBED_H="${VAML_S287_EMBED_HDR}"
    )
    add_dependencies(vaml-tools-tests vamlcc_demo_main)
endif()

# S444 (dep:S443): compile the ACTUAL CMake-generated app-shell embed source +
# feed the sidecar + the on-disk MainView.vaml (the vamlcc INPUT) to the S444
# test. The generated files are produced by the vamlcc_app_shell custom target;
# the test must DEPEND on it so they exist before AppShellCompile_test.cpp
# compiles + includes the generated header (ADR-021 single source of truth).
if(VAML_S444_EMBED_CPP AND VAML_S444_EMBED_HDR)
    target_sources(vaml-tools-tests PRIVATE "${VAML_S444_EMBED_CPP}")
    target_include_directories(vaml-tools-tests PRIVATE "${VAML_S444_EMBED_INC}")
    target_compile_definitions(vaml-tools-tests PRIVATE
        VAML_S444_EMBED_SIDECAR="${VAML_S444_EMBED_SIDECAR}"
        VAML_S444_EMBED_H="${VAML_S444_EMBED_HDR}"
        VAML_S444_EMBED_INPUT_VAML="${VAML_S444_EMBED_INPUT_VAML}"
    )
    add_dependencies(vaml-tools-tests vamlcc_app_shell)
endif()

vaml_apply_compiler_policy(vaml-tools-tests)

target_include_directories(vaml-tools-tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/core/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/tools/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../vaml_viewer  # S221 precedent: consumer seams
)
target_include_directories(vaml-tools-tests SYSTEM PRIVATE
    ${VAML_DEPS_DIR}
)

if(MSVC)
    target_compile_options(vaml-tools-tests PRIVATE /external:W0)
else()
    target_compile_options(vaml-tools-tests PRIVATE "-Wno-#warnings")
endif()

target_link_libraries(vaml-tools-tests PRIVATE vaml-tools)

add_test(NAME vaml-tools-tests COMMAND vaml-tools-tests)

# ============================================================================
# vaml-vulkan-tests — S160+ headless tests of the vaml-vulkan surface.
# Links the real vaml-vulkan library (which transitively exposes the vendored
# GLFW include dir via vaml::glfw PUBLIC) so the S160 callback-surface tests can
# reference GLFW constants without their own include setup. Like vaml-core-tests,
# this is an EXECUTABLE (not a library), so the artifact model + ADR-011 layer
# tags do not apply — it links vaml-vulkan as an external consumer would.
# ============================================================================
add_executable(vaml-vulkan-tests
    PlatformWindow_test.cpp
    VulkanInit_test.cpp
    VulkanQueueFamily_test.cpp
    BestGpu_test.cpp
    Swapchain_test.cpp
    ResizeRecreate_test.cpp
    SwapchainGeneration_test.cpp
    MockIcd_test.cpp
    Pipeline_test.cpp
    CommandSync_test.cpp
    Msaa_test.cpp
    Device_test.cpp
    TeardownOrder_test.cpp
    Quad_test.cpp
    QuadScene_test.cpp
    TextureAtlas_test.cpp
    IconPipeline_test.cpp
    # S213_1 (dep:S213) — the DPI-aware icon best-fit SELECTION: the scaling policy
    # { none | down-only | both }, default none, computed once per (IconKey, logical
    # size) against framebufferScale then cached. Headless Rail 1 (select_best_fit /
    # physical_n_for / the cache invalidation contract).
    IconBestFit_test.cpp
    FontAtlas_test.cpp
    SdfAtlas_test.cpp
    UiPipeline_test.cpp
    MonochromeTint_test.cpp
    UiScene_test.cpp
    # S209 — the fence-aware retired-buffer pool lifetime decision (should_free_generation)
    # + the texture-aware batching tests live in UiScene_test.cpp (the S209 batching
    # half) + RetainedBufferPool_test.cpp (the pool-half).
    RetainedBufferPool_test.cpp
    UiSceneEncoder_test.cpp
    UiSceneEncoder_transform_test.cpp
    # S511 — the EFFECT render seam (headless VERTICAL-SLICE): the encoder emits a
    # DropShadowEffect's offset translucent shadow BEHIND the element, BlurEffect
    # passes through. The offscreen blur shader is the NO-GAP forward token.
    UiSceneEncoder_effect_test.cpp
    # S210 — the render-thread loop contract (render_loop_steps, should_reencode) +
    # the retained-scene owner structure. Device-backed record/recycle is [s210-live].
    SceneRenderer_test.cpp
    # S211 — the marshalled-change consumption per frame FIRST WIRE: the lock-free
    # scene-change postbox (coalescing producer / consume-once-per-frame gate /
    # backpressure) + the S211 loop-plan (ConsumeMarshalled + should_consume) + a
    # REAL two-thread handoff (UI mutates, render drains once per frame). Headless.
    MarshalledScene_test.cpp
    # S400 (dep:S368) — the RENDER side of the Text control (vaml::vulkan::ui):
    # text_glyph_uv (the S202 exact-grid UV derivation) + build_text_glyph_items
    # (one S206 text_glyph quad per rendered glyph, atlas-cell sized + titled) +
    # classify_element -> MaterialKind::Text for a real Text. Pure + headless.
    TextGlyphPlan_test.cpp
    # S400_1 (dep:S400) — the Icon control (per ADR-015): the DP surface +
    # the S400_1 render seam (IconGlyphPlan) — the S213_1 best-fit quad +
    # the S205_1 Monochrome tint path + the DELIBERATE fallback glyph + the
    # structured diagnostic (ADR-015 NO-silent). Pure + headless.
    IconGlyphPlan_test.cpp
    # S640 (dep:S622) — Sprint 11r IMAGE + SOURCE (the driver's FIRST step): the
    # BARE Source DP surface (the S640 headline — pre-S640 only dotted
    # "Image.Source" was registered, so authored `Source="..."` threw
    # `unknown property 'Source'`) + the ImageGlyphPlan render seam (the
    # S400_1 PreserveQuad path for the Image control, which rides the
    # S483/S202_1 icon-asset pipeline): the S213_1 best-fit full-color quad +
    # the DELIBERATE fallback glyph + the structured diagnostic (ADR-015
    # NO-silent), the degenerate-box no-crash. Pure + headless.
    ImageGlyphPlan_test.cpp
    # 11k-4 (dep:11k-3/S453/S460) — BRUSHES + VECTOR-DRAWING RESOURCES (the
    # corpus's largest omitted volume — the Icons/*.xaml family): the authored
    # Geometry/Drawing/brush resource authoring round-trip via x:Key + the
    # parse_path_geometry WPF MiniLanguage matrix + S360 three-scope resolution +
    # the vulkan vector raster seam (drawing/geometry -> S202 RGBA8 tile ->
    # textured-quad material). Pure + headless (no live device atlas; the upload
    # is the [both-apps, not CI] path, mirrors S400_1).
    11k4_vectorResources_test.cpp
    # 11n-5 (dep:11n-2/11k-4) — the 3D SURFACE + the HEADLESS SOFTWARE
    # RASTERIZER (vaml::vulkan::media3d): value/projection spine + the
    # Animatable:Freezable base + the authored object model round-trip + the
    # corpus-shaped Viewport3D load + the HEADLINE geometry->tile raster proof +
    # degenerate (empty->ok=false) cases. Pure + headless (no GPU; the DEVICE
    # upload + a real 3D GPU pipeline are the [both-apps, not CI] lane).
    Viewport3D_s11n5_test.cpp
)

vaml_apply_compiler_policy(vaml-vulkan-tests)

target_include_directories(vaml-vulkan-tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/vulkan/include
)
target_include_directories(vaml-vulkan-tests SYSTEM PRIVATE
    ${VAML_DEPS_DIR}
)

if(MSVC)
    target_compile_options(vaml-vulkan-tests PRIVATE /external:W0)
else()
    target_compile_options(vaml-vulkan-tests PRIVATE "-Wno-#warnings")
endif()

target_link_libraries(vaml-vulkan-tests PRIVATE vaml-vulkan)

add_test(NAME vaml-vulkan-tests COMMAND vaml-vulkan-tests)

# ============================================================================
# vaml-presentation-tests — Sprint 4B (S173-S175) headless tests of the OPTIONAL
# vaml-presentation framework.
# Links the real vaml-presentation library (which PUBLIC-links vaml-vulkan) so the
# Presenter + CompositionEngine pure decision seams (S173 loop/state/recovery +
# S174 viewport/scissor/reserve/clip math) are proven headlessly, mirroring the
# S160+ vaml-vulkan-tests precedent.
# ============================================================================
add_executable(vaml-presentation-tests
    PresentationTestMain.cpp
    Presenter_test.cpp
    Composition_test.cpp
    # S212 (dep:S211) — the MERGE POINT: the first real vertical slice (headless
    # Rail 1) through the vaml::presentation::VamlRenderer host — VAML disk ->
    # VamlReader::Load -> UIElement root -> arrange -> encode -> publish/consume.
    VamlRenderer_vertical_test.cpp
    # S213 (dep:S212_1) — DPI + framebuffer scale: logical px layout, render scales
    # by framebufferScale; high-DPI crisp. The PURE dpi:: seams (framebuffer_scale_for,
    # canvas_projection, dpi_render_plan, logical_to_physical crisp invariant) + the
    # S213_1 dpiScale input (last_framebuffer_scale). Headless, no Vulkan runtime.
    Dpi_test.cpp
    # S222 (dep:S221) — the "soup-to-nuts" viewer render-PLAN seam, headless:
    # the pure S222 wiring contract (viewer_stack_steps = the LIFETIMES build
    # order with VamlRenderer last / viewer_setup_ready = the S173+S200+S206
    # precondition gate / viewer_deadline_elapsed = the auto-close pure seam /
    # ViewerApp move-only RAII). Compiles the ACTUAL shared host source
    # (vaml_viewer/app.cpp) into the test target so the headless suite exercises
    # the exact code both apps run (single source of truth, ADR-021 consumer).
    # The LIVE create()/run_loop() (window + Vulkan stack + create_device) is
    # [both apps, not CI] — the DISPLAY proof, verified live on this box.
    ViewerRenderPlan_test.cpp
    ../../vaml_viewer/app.cpp
    ../../vaml_viewer/app_shell_vm.cpp  # S443/S445: the app-shell VM + composition (run_app_shell_binding_plan — app.cpp now uses it)
    ../../vaml_viewer/load_file.cpp  # S221 seam (live_reload.cpp below calls vaml::load_file)
    # S222_1 (dep:S222) — the viewer LIVE-RELOAD plan seam + the reload coordinator
    # sources. Compiles the ACTUAL shared host sources (app.cpp + the file-watch +
    # live-reload seams) into the presentation test target so the headless suite
    # exercises the exact code both apps run (ADR-021, single source of truth).
    # The goldens (edit → reload → same tree) live in vaml-core-tests.
    ViewerReloadPlan_test.cpp
    ../../vaml_viewer/file_watch.cpp
    ../../vaml_viewer/live_reload.cpp
    # S224 (dep:S223) — the RENDERED-VIEW PAN & ZOOM at the LIBRARY surface: the
    # pure `compose_view_into_render_plan` seam (S208 Matrix2D -> S213 RenderPlan
    # mvp, DPI uiScale untouched) + the host's set_view_transform/view_transform
    # (headless-observable via the S212 create() path). Links vaml-presentation,
    # so the S208 transform compose into the S213 render-plan surface is proven.
    ViewerPanZoom_test.cpp
    # S293 (dep:S288) — VIEWER-GROWTH compiled-path PLAN: the app COMPILED-mode
    # decision table (--compiled / .vbaml auto-detect) + the compiled-open factory
    # contract (ViewerApp::create_compiled accepts a UIElement-rooted compiled
    # result, rejects a non-ok / no-root one — never a blank window). Links
    # vaml-tools + app.cpp (the shared host) + the cli_seam + compiled_open seam.
    ViewerCompiledPlan_s293_test.cpp
    # S400 (dep:S368) — the Text material at the presentation vertical-slice
    # boundary: classify_merge_element maps a real Text to MaterialKind::Text +
    # a TextGlyph DrawItem at the arranged origin (the S409_1 consumer seam's
    # default). Headless.
    ViewerTextMaterial_test.cpp
    # 11k-1 (dep:S400) — the CORPUS-SHAPED TextBlock load proof: a
    # `<TextBlock Foreground=... FontSize=...>label</TextBlock>` authored leaf
    # resolves to a TextBlock, its inline content lands on the Text DP (the
    # WPF IAddChild routing), FontSize round-trips, Measure gives the wrapped
    # extent, and classify_merge_element -> MaterialKind::Text. This resolves
    # the corpus dump's #1 blocker (`unknown element type '<TextBlock>'`).
    # Headless.
    TextBlock_s11k1_test.cpp
    # 11k-2 — the missing WPF controls the corpus consumes that the roadmap
    # never authored (RepeatButton / ScrollBar / Viewbox / ToolBar / ToolBarTray):
    # each is a REAL UIElement re-base registered as a built-in + classified
    # (RepeatButton/ScrollBar/ToolBar/ToolBarTray -> Solid; Viewbox -> None, "its
    # content"). Corpus-shaped load + DP round-trip + the Scroll/Click routed
    # events + the ToolBar/ToolBarTray strip layout + the Viewbox content-child
    # measure. Links vaml-presentation so the classifier arms are proven.
    11k2_addedControls_test.cpp
    # S550 (Sprint 11m) — the derived-base + scaffolding surface (item-container/
    # header/presenter/panel + collection-value types). Dictionary-registration +
    # factory resolution + single-content hosting + DPs + the GridView column
    # collection chrome + ItemsPanelTemplate freshness + the VirtualizingPanel
    # lineage + end-to-end authored load. Links vaml-presentation (classifier
    # arms). Links vaml-core (clone_element for ItemsPanelTemplate freshness).
    TailScaffolding_s550_test.cpp
    PanelFamily_s1501_test.cpp
    # S551 (Sprint 11m) — SHAPE + CHANNEL TAIL (DAG `PLANNED`, WPF-real names):
    # Path (Data geometry authoring), Polygon/Polyline (Points/FillRule) + the
    # Shape base consolidation; Track + TickBar (the slider/scrollbar chrome
    # surface); Image's full DAG surface (DpiChanged/ImageFailed routed
    # identities). Registration + Data/Points authoring + DPs + classifier arms +
    # end-to-end authored load. Links vaml-presentation (classifier).
    TailShape_s551_test.cpp
    # S552 (Sprint 11m) — TREE VIEW CONTROLS (dep:S551): TreeView + TreeViewItem
    # (ItemsControl/HeaderedItemsControl branch) — ItemsSource/child loading,
    # IsExpanded/IsSelected + SelectedItem/SelectedValue/SelectedValuePath, the
    # routed Expanded/Collapsed/Selected/Unselected/SelectedItemChanged. Links
    # vaml-presentation (classifier).
    TreeView_s552_test.cpp
    # S553 (Sprint 11m) — DATE & CALENDAR CONTROLS (dep:S552): DatePicker (+
    # DatePickerTextBox) + Calendar + the Calendar family (CalendarDayButton/
    # CalendarButton/CalendarItem) + the pure date-range data types
    # (CalendarDateRange/CalendarBlackoutDatesCollection) + the routed
    # SelectedDatesChanged/SelectedDateChanged. Links vaml-presentation.
    DateCalendar_s553_test.cpp
    # S554 (Sprint 11m) — DRAWING/MEDIA/EMBEDDED TAIL (dep:S553): InkCanvas/
    # InkPresenter (DONE-classified strokes surface + Strokes DP), MediaElement
    # (Source/Volume/Muted + Media* events). WebBrowser/ViewPort3D re-affirmed
    # OUT-OF-SCOPE(11m) (the S520 seam, reclassified at S559). Links
    # vaml-presentation.
    TailMedia_s554_test.cpp
    # S555 (Sprint 11m) — DOCUMENT/FRAME CONTROLS (dep:S554): Page, Frame
    # (ContentControl source/navigation, closing the 11j-6 StartupUri navigation
    # NO-GAP), DocumentViewer/DocumentViewerBase + FlowDocumentReader/
    # FlowDocumentScrollViewer (+ SinglePageViewer). Links vaml-presentation.
    TailDocument_s555_test.cpp
    # S556 (Sprint 11m) — SERVICE/MECHANISM + U+ support types (the DAG
    # `PLANNED` data-mechanism rows): the remaining five framework IValueConverter
    # concretes + the service/collection/validation/item-container contract types.
    # Links vaml-core only (no classifier). ZERO MINIMAL REAL.
    TailMechanism_s556_test.cpp
    # S557 (Sprint 11m) — PURE VALUE/ENUM/ARG-ONLY DATA TYPES (System-level,
    # DAG `PLANNED`): filed CONSUMED-BY-THE-CLOSED-SURFACES (no standalone
    # behavior token) — each enum/event-arg/data type accounted, none omitted.
    # Header value types (no vaml-core .cpp needed). Links vaml-core.
    TailValueTypes_s557_test.cpp
    # S558 (Sprint 11m) — VIEWER-GROWTH(11m): a corpus-tail-shaped sample
    # (sample.tail.xaml) authors the DAG tail set (TreeView/DatePicker/Calendar/
    # DataGrid/Polyline/Menu + the item/header scaffolding) and the LIVE viewer
    # loads + renders it (the generic renderer via classify_element). ADR-021
    # consumer (viewer_growth_11m.h). Links vaml-presentation.
    ViewerGrowth11m_test.cpp
    # 11k-3 — AUTHORABLE VALUE-TYPE RESOURCE ELEMENTS. The existing value parsers
    # (S089 parse_color/parse_thickness, S440 Double converter, 11j-3
    # parse_grid_length) promoted to authorable ELEMENT types inside a
    # ResourceDictionary — authored by x:Key from inline content into a TYPED
    # Value stored as a PLAIN resource (Required for S361 {StaticResource} on a
    # value DP). Typed storage matching WPF (validated against the real WPF
    # source); <Geometry> deliberately deferred to 11k-4 (WPF abstract, recorded
    # OUT-OF-SCOPE in the spine docs — NOT silent). Coverage: per-type Plain
    # resolution + {StaticResource} application + dedupe + no-key error +
    # malformed fail-loud + find_for_element three-scope + public
    # parse_grid_length round-trip + 11j-9 Grid-track regression. + Value
    # roundtrip extended with GridLength. Headless.
    11k3_valueElems_test.cpp
    # S400_1 (dep:S400) — the Icon material at the presentation vertical-slice
    # boundary: classify_merge_element maps a real Icon to MaterialKind::
    # Monochrome + the S400_1 fallback glyph at the arranged origin (the honest
    # headless render without a live device atlas; the real atlas quad is the
    # [s400_1-live]/S409_1 path). Headless.
    ViewerIconMaterial_test.cpp
    # S401 (dep:S400) — the Button material at the presentation vertical-slice
    # boundary: classify_merge_element maps a real Button to MaterialKind::Solid
    # at its arranged rect, honoring the visual-state Background + IsEnabled (a
    # disabled Button's fill is faded). Headless.
    ViewerButtonMaterial_test.cpp
    # S402 (dep:S401) — the TextBox material at the presentation vertical-slice
    # boundary: classify_merge_element maps a real TextBox to MaterialKind::Solid
    # (the S402 edit-field fill box) at its arranged rect. Headless.
    ViewerTextBoxMaterial_test.cpp
    # S403/S404/S405 — the Slider / CheckBox / ScrollViewer materials at the
    # presentation vertical-slice boundary (Solid material + the enabled/checked/
    # viewport default draws). Headless.
    ViewerControlsMaterial_test.cpp
    # S409_1 (dep:S408) — VIEWER-GROWTH: the live viewer hosts the REAL S10
    # control set render + interactive via the generic renderer (the "same for
    # S10+" commitment). Headless proof that the viewer's generic classifier
    # renders EVERY S10 control to a real material (the sample.vaml is the
    # [both-apps] live-display proof).
    ViewerControlsPlan_s409_1_test.cpp
    # S475 (dep:S474) — VIEWER-GROWTH(11c): the sample .vaml authors the DockPanel
    # layout + the selection controls; the LIVE viewer renders the DockPanel
    # layout + each selection control interactively (RadioButton exclusive group,
    # ComboBox dropdown selection). Headless proof of the [both-apps] sample.
    ViewerGrowth_s475_test.cpp
    # S486 (dep:S485) — VIEWER-GROWTH(11d): the sample .vaml authors the core
    # display + input controls (Label/Border/shapes/Image/ProgressBar/
    # PasswordBox/GroupBox/Expander/Separator/StatusBar); the LIVE viewer
    # renders the full breadth. Headless proof of the [both-apps] sample:
    # the 11d sample loads cleanly (no unknown-prop/type/event) + the
    # classifier emits the right materials (Border -> Border — the first live
    # BorderRect; Image -> Monochrome; the rest -> Solid).
    ViewerGrowth_s486_test.cpp
    # S490–S494 (Sprint 11e) — the container + menu controls at the vertical-
    # slice boundary: each of TabControl/TabItem/Menu/MenuItem/ContextMenu/
    # ToolTip/Popup/GridSplitter/DataGrid is a REAL re-based UIElement + a
    # registered built-in, classified to MaterialKind::Solid, with its DP/
    # routed-surface round-trip + interaction (selection/click/open/drag).
    # Headless.
    ContainerMenu_s11e_test.cpp
    # S495 (dep:S494) — VIEWER-GROWTH(11e): the sample .vaml authors TabControl
    # + Menu + ContextMenu + ToolTip + Popup + GridSplitter + DataGrid; the LIVE
    # viewer renders + interacts end-to-end. Headless proof of the [both-apps]
    # sample: the 11e sample loads cleanly + the classifier emits Solid for
    # every authored 11e control + the interaction surfaces interoperate.
    ViewerGrowth_s495_test.cpp
    # S503 (dep:S502) — VIEWER-GROWTH(11f): the sample AUTHORS a DataTemplate
    # + a converter + a behavior; the LIVE viewer renders templated items +
    # the converter output, and the behavior fires the command on the routed
    # event. Compiles the S503 seam viewer_growth_11f.h (ADR-021) + links
    # vaml-presentation so the S212 encode_visual_slice render-plan is provable.
    ViewerGrowth11f_test.cpp
    # S512 (dep:S511/S510) — VIEWER-GROWTH(11g): the sample AUTHORS a Storyboard
    # (a transform animation + an opacity fade) + a DropShadowEffect; the LIVE
    # viewer animates visibly (translate + fade + blurred shadow). Compiles the
    # S512 seam viewer_growth_11g.h (ADR-021) + links vaml-presentation so the
    # S212 encode_visual_slice render-plan + the S511 effect arm are provable.
    ViewerGrowth11g_test.cpp
    # 11k-6 (dep:S11k1+2+3+4+5) — VIEWER-GROWTH(11k): the corpus-shaped
    # sample.corpus.xaml authors TextBlock (a real glyph via the S409_1/S400 SDF
    # path) + the 11k-2 added controls + a vector resource (the 11k-4 DrawingBrush
    # resolved + rasterized via the vaml::vulkan::vector S202 atlas-mesh seam to an
    # S206 textured-quad) + an EventTrigger (element-level, parsed as
    # TriggerKind::Event). The LIVE viewer loads + renders; the vector raster seam
    # is the "drawn via the S202 atlas mesh" proof. Compiles the seam
    # viewer_growth_11k.h (ADR-021) + links vaml-presentation (which PUBLIC-links
    # vaml-vulkan, so the vaml::vulkan::vector raster seam + UiScene are provable).
    ViewerGrowth11k_test.cpp
    # 11s (dep:S803) — VIEWER-GROWTH(11s): THE COEXISTENCE LIVE PROOF (S804) +
    # the un-revert re-addition (S805) headless half. sample.s11s.vaml authors
    # THREE same-name/different-owner DP pairs (Slider.Delay/RepeatButton.Delay;
    # Popup.AllowsTransparency/Window.AllowsTransparency; TextBlock.FontSize/
    # Control.FontSize) + the re-addition surface (Image/Viewbox StretchDirection;
    # Border/Control Padding). Each must RESOLVE + RENDER independently via the
    # generic renderer (the S222_1/11k-6 RELOAD re-demonstration against the
    # composite (name, owner) key) — the on-screen proof the name-only hosting is
    # abolished. Compiles the seam viewer_growth_s11s.h (ADR-021) + links
    # vaml-presentation (which PUBLIC-links vaml-vulkan, so the S212 encode_visual
    # slice render-plan + UiScene are provable).
    # [both-apps, not CI]: the LIVE WINDOW display of the coexistence sample
    # stays the on-machine local gate (recorded NO-GAP).
    ViewerGrowthS11s_test.cpp
    # 11k-A (S-kA-5, dep:S-kA-1..4 + 11n-6 + 11k_12/S554) — VIEWER-GROWTH
    # (StickyNote): the ADR-021 consumer seam viewer_growth_s11ka.h runs the
    # exact code the live viewer uses to render an ADORNER-ANCHORED StickyNote
    # PREVIEW above a rendered element + exercises the CAF store headlessly.
    # Compiles the seam + links vaml-presentation (which PUBLIC-links vaml-vulkan,
    # so the S212 encode_visual_slice render-plan + UiScene are provable).
    # [both-apps, not CI]: the LIVE WINDOW display of the anchored StickyNote
    # preview stays the on-machine local gate (recorded NO-GAP).
    ViewerGrowthS11ka_test.cpp
    # S11c (S470–S473) — the DockPanel + selection controls (RadioButton/
    # ComboBox/ListBox/ListView) materials at the vertical-slice boundary:
    # classify_merge_element -> MaterialKind::Solid for each (DockPanel fill /
    # RadioButton check-glyph / ComboBox field / ListBox-ListView fill), + the
    # checked-vs-unchecked RadioButton alpha. Headless.
    ViewerSelectionMaterial_test.cpp
    # 11ab (dep:S824) — VIEWER-GROWTH(11ab): THE CLOSED SURFACES RENDERED LIVE.
    # sample.s11ab.vaml authors ALL FOUR S821/S822/S823/S824 closures
    # (Visibility=Collapsed + a visible sibling; a panel Opacity=0.75 with a
    # child Opacity=0.8 — the compositor subtree product; RenderTransformOrigin=
    # 0.5,0.5 + an authored RotateTransform Angle=45; FE-branch alignment/Width/
    # Height on a FrameworkElement-branch control). Each must RESOLVE + RENDER
    # via the generic renderer (the S222_1/11k-6 RELOAD re-demonstration — prove
    # NO regression from the S824 re-base). Compiles the seam
    # viewer_growth_11ab.h (ADR-021) + links vaml-presentation (which PUBLIC-
    # links vaml-vulkan, so the S212 encode_visual_slice render-plan + the S207
    # effective_opacity + UiScene are provable).
    # [both-apps, not CI]: the LIVE WINDOW display of the closure sample stays
    # the on-machine local gate (recorded NO-GAP).
    ViewerGrowth11ab_test.cpp
    # 11ac (dep:S829) — VIEWER-GROWTH(11ac): THE CORRECTED MEASURE SEMANTICS
    # RENDERED LIVE. sample.s11ac.vaml authors the THREE S827/S828/S829 closures
    # (a 40-glyph unbreakable token whose CONTENT exceeds its 120-DIP offer — the
    # S827 DesiredSize-bounds; a default-Stretch Rectangle that measures 0 wide
    # yet fills the panel's bounded 300-wide cross-axis at ARRANGE while a
    # Left-aligned sibling keeps its 80-wide desired extent — the S828
    # stretch-pass; a Collapsed sibling SKIPPED with its dirty bit kept and
    # re-measured on reveal through WPF's own Visibility-transition →
    # OnChildDesiredSizeChanged signal path — the S829 measure-entry). Each must
    # RESOLVE + RENDER via the generic renderer (the S222_1/11k-6 RELOAD
    # re-demonstration — prove NO regression from the S827/S828/S829 math
    # changes). Compiles the seam viewer_growth_11ac.h (ADR-021) + links
    # vaml-presentation (which PUBLIC-links vaml-vulkan, so the S212
    # encode_visual_slice render-plan + UiScene are provable).
    # [both-apps, not CI]: the LIVE WINDOW display of the closure sample stays
    # the on-machine local gate (recorded NO-GAP). The clamp/clip half of the WPF
    # DesiredSize pair is a recorded [WPF DIVERGENCE] RESOLVED BY S832 — asserted
    # nowhere as already-true.
    ViewerGrowth11ac_test.cpp
    # 11ad (dep:S835) — VIEWER-GROWTH(11ad): ARRANGE-SQUEEZE + CLIPTOBOUNDS +
    # ARRANGE-GUARDS RENDERED LIVE. sample.s11ad.vaml authors the 11ad closures
    # (a Rectangle Width=200 squeezed into a 120-wide panel — S832 child-wins +
    # needs_clip; a fitting ClipToBounds="True" panel vs a fitting
    # ClipToBounds="False" panel — S833/S834 forced vs absent clip; a
    # Visibility="Collapsed" sibling skipped at arrange — S835). Each must
    # RESOLVE + RENDER via the generic renderer (the S222_1/11k-6 RELOAD
    # re-demonstration). Compiles the seam viewer_growth_11ad.h (ADR-021) + links
    # vaml-presentation (S212 encode_visual_slice render-plan + UiScene).
    # [both-apps, not CI]: the LIVE WINDOW display is the on-machine local gate.
    ViewerGrowth11ad_test.cpp
    # S440 (dep:S408) — the APP-SHELL: the authored MainView.vaml + the REAL
    # Window (re-based onto UIElement) + run_app_shell_plan, which Loads the
    # shell through a RETAINED VamlReader and calls finalize_visual_tree() — the
    # S120/S121 hand-off that TRANSFERS every declared child into its parent's
    # S121 visual-children list, so the Window RENDERS its declared
    # Grid/StackPanel/Text/TextBox/Button/Slider/CheckBox subtree (NOT just the
    # root). This closes the Sprint-10 S120/S121 gap at its real home (the core
    # reader) — the "make all S10 controls functional with children defined in a
    # running app" directive of Sprint 11. Header-only seam (app_shell.h).
    AppShellPlan_s440_test.cpp
    # S446 (dep:S445) — the app-shell HARDENING/VERIFICATION suite (headless Rail
    # 1, vaml-presentation-tests — it links vaml-presentation so it can drive the
    # S212 headless VamlRenderer host + the REAL app-shell tree + the S146 funnel).
    # PROVES the three S446 title claims against the REAL app-shell through the
    # REAL library surfaces. (a) NO LAYOUT THRASH: the S146 heap-churn contract
    # (heap_allocation_count/bytes) elevated to the app-shell arrange+encode+
    # publish steady state (FLAT after warmup across repeated passes). (b) NO LEAK
    # OVER 10K FRAMES (headless equivalent): 10,000 repeated producer passes stay
    # heap-flat AND the retained-reader reachability (RunButton/InputBox/DimSlider/
    # EnabledCheck/StatusText) stays intact. (c) RETAINED-STABLE AFTER 10K: the
    # S443/S445 TwoWay wires still write back to the VM store. The authoritative
    # zero-leak on BOTH compilers is the ASan/LSan lane (verify_s446_asan.cmd)
    # running THIS suite under ASan.
    AppShellChurn_test.cpp
    # S592 (dep:S591) — PER-WINDOW CLEAR ALPHA + BACKGROUND COMPOSITION (headless
    # Rail 1): the PURE `clear::decide_clear(allowsTransparency, resolvedBackground)`
    # seam (the 2-branch WPF HwndTarget.SetBackgroundColor mirror) + the REAL Window
    # tree read path (AllowsTransparency Bool + Background Color DP resolution ->
    # the decided clear). Transparent -> alpha 0; opaque+Background -> the color at
    # alpha 1.0; opaque no-Background -> alpha 0 (WPF null-Background mirror);
    # non-Window root -> alpha 0, no crash.
    VamlRenderer_clear_test.cpp
    # S593 (dep:S592) — ELEMENT ALPHA COMPOSITION (headless Rail 1): the alpha
    # single-fold fix (the classifier does NOT fold effective_opacity — the encoder
    # folds it ONCE) + the Label Option A realignment (neutral alpha-1.0 backdrop,
    # Foreground on the glyph/content). Proves the base panel's item.a == bg.a ×
    # Opacity (SINGLE fold, the old opacity^2 regression tripwire), the
    # Background=Transparent -> 0 case, the Text/Image alpha pass-through, and the
    # Label neutral backdrop + single Opacity multiplier.
    VamlRenderer_alpha_test.cpp
    # S595 (dep:S594) — `Window.AllowsTransparency` BECOMES LIVE CONSUMED SURFACE +
    # VIEWER-GROWTH. Headless Rail 1 through the REAL viewer seam (vaml_viewer/
    # viewer_transparency.h, ADR-021): the SplashWindow-shaped transparent sample
    # loads + resolves AllowsTransparency=true; its clear decision (S592) is alpha 0
    # (see-through); its OS-window hint (S594) is featureOn + the per-pixel DWM hints;
    # a half-alpha panel keeps partial alpha through the S593 single-fold. Links
    # vaml-presentation (PUBLIC-links vaml-vulkan so the S594 seam + GLFW macros
    # resolve) + the vaml_viewer include path.
    ViewerTransparency_s595_test.cpp
    # S595a (dep:S595) — VIEWER-GROWTH: `IsHitTestVisible` renders the
    # ScreenCaptureOverlay-shaped click-pass-through surface. Headless Rail 1
    # through the REAL viewer seam (vaml_viewer/viewer_growth_s595a.h, ADR-021):
    # LOAD (overlay loads + finalizes; the DimLayer reads is_hit_test_visible()
    # == false) + RENDER-PLAN (the S212 encoder emits the overlay items — still
    # RENDERED while non-hit-test-visible) + the PASS-THROUGH/CAPTURE toggle
    # (idle -> HitTestAt returns the underlying element; active -> the overlay
    # captures). The LIVE window display is [both apps, not CI] RAIL 3. (The
    # CORE surface TU of the same name lives in vaml-core-tests.)
    ViewerHitTest_s595a_pres_test.cpp
    # S622 (dep:S621) — VIEWER-GROWTH(11q): Sprint 11q's SEED-context (S620+S621)
    # is exercised on an IN-REPO doc that reproduces the EXACT failure class of
    # the previously-black external corpus files (Splash/OverlayWindow/
    # ShadowLocationIndicator/SignalDisplayView/ReadingControl/…): bound-but-
    # DATA-EMPTY text + background/foreground bound to {Binding} with NO VM.
    # Compiles the S622 seam viewer_growth_s11q.h (ADR-021) + links
    # vaml-presentation so the S212 encode_visual_slice render-plan is provable:
    # the seeded doc loads + binds + finalizes, and the render slice emits
    # NON-DEGENERATE DrawItems (visible placeholder text + opaque Background fill)
    # — the DISCERNIBLE-LAYOUT proof. Closes Sprint 11q with ZERO new locks
    # (ADR-018) + the SURVIVOR gate. [both-apps, not CI]: the LIVE window display
    # stays the on-machine local gate (recorded NO-GAP).
    ViewerGrowthS11q_test.cpp
    ViewerGrowth11ae_test.cpp   # S844 - S839/S840+S841+S842 closures via UpdateLayout
    # S1576 (dep:S1575) - D4 VIEWER-GROWTH(11df): THE NUMERIC-PropertyId NON-FRAGMENTATION
    # PROOF. The uint32_t (owner16<<16)|slot16 numeric PropertyId (S1574) does not fragment the
    # 11s composite (name, owner) identity: three same-name/different-owner Widths (Rectangle
    # FrameworkElement.Width / Icon Icon.Width / StickyNote StickyNote.Width) resolve to three
    # DISTINCT numeric ids through the single u32 SIMD store, each reading its OWN owner's value
    # (no collision, no string lookup, no black screen). Proves LOAD (distinct ids) + RENDER
    # (non-degenerate) + the S222_1 RELOAD re-demonstrated + the S293 --compiled parity on the
    # SAME doc via the S288 DualPathParity. Compiles the seam viewer_growth_11df.h (ADR-021) +
    # links vaml-presentation (encode_visual_slice) + vaml-tools (compiled path).
    # [both-apps, not CI]: the LIVE WINDOW display stays the on-machine local gate (NO-GAP).
    ViewerGrowth11df_test.cpp
    # S640 (dep:S622) — Sprint 11r IMAGE + SOURCE (the driver's explicit FIRST
    # step — the exact thing that keeps failing transparent/black in the live
    # viewer): an authored `<Image Source="..."/>` loads through the REAL
    # retained VamlReader (the BARE `Source` DP resolution — no more
    # `unknown property 'Source'`), reaches the S121 tree + the S212 render
    # slice, and the S640 Image->atlas->quad render seam (build_image_draw_item)
    # emits a NON-degenerate full-color image quad at the image's box. Compiles
    # the ADR-021 seam viewer_growth_s640.h. [both-apps, not CI]: the LIVE window
    # + the S209 texture-binding stay the on-machine gate; the S641 scanner
    # confirms the image's rect + non-default pixels (recorded NO-GAP).
    ViewerImage_s640_test.cpp
    # S640a (dep:S640) — OFFSCREEN RENDER HOST (headless Rail 1): the pure decision
    # seams of the vaml::presentation::RenderTarget (the S641 compliance scanner's
    # authoritative GPU-emitted scrape source) — ImageBuffer + image_buffer_bytes,
    # offscreen_format_for (the SRGB zero-drift pairing), offscreen_extent_at (the
    # oversized-buffer clamp/guard), resize_buffer_decision (reuse-within-capacity vs
    # grow-on-exceed), image_buffer_ensure_capacity (the external-app RESIZE-BUFFER
    # reuse-never-shrink contract), offscreen_copy_region (the rowPitch-faithful copy),
    # render_target_loop_steps. Headless, NO Vulkan runtime — both CI lanes. The REAL
    # GPU render_to (record -> copy_image_to_buffer -> ImageBuffer) is the S641
    # script-driven [both apps, not CI] lane, recorded NO-GAP.
    # S641 (dep:S640b) — THE UI-COMPLIANCE SCANNER (headless Rail 1, vaml-presentation-tests):
    # the S641 scanner decision layer, proven headlessly on BOTH CI lanes (PURE, no Vulkan
    # runtime). The in-XAML SCAN DECLARATION parser (ScanDeclaration), the scrape+compare
    # (Scanner/ComplianceCompare — per-datum PASS/FAIL + the tolerance scaffold incl. the
    # emitter-sidecar merge + the full-missing-content catch), the forward-compatible
    # emitter sidecar JSON reader (EmitterMetadata), and the GIMP-style per-pixel diff +
    # tolerance band + PNG write (PixelDiff). The REAL GPU render that FILLS the pixel
    # buffer is S640a's RenderTarget [both apps, not CI].
    RenderTarget_s640a_test.cpp
    ScanDeclaration_s641_test.cpp
    Scanner_s641_test.cpp
    ComplianceCompare_s641_test.cpp
    EmitterMetadata_s641_test.cpp
    PixelDiff_s641_test.cpp
    # S642 (dep:S641) — GENERIC CAPABILITY PARITY (headless Rail 1): the LIB side of
    # the typed capability catalogue (the SINGLE-SOURCE-OF-TRUTH
    # tools/capability_catalogue.json embedded at compile time) — the soft-start
    # families (10 int / 10 bool / 10 string / 10 double / 10 icon / 10 text) + the
    # per-capability kind + tolerance + the SYNC-TOKEN parity assertion (every
    # capability: our-side == WPF-side == matrix, parity yes or a NAMED gap, never
    # silent) + the catalogue-driven tolerance resolve + the catalogue-driven compare
    # overload (which honors the emitter sidecar's Capability/Tolerance fields).
    # The WPF-emitter side commits to the SAME committed JSON (its CI-half is the
    # committed fixture + this C++ reader test).
    CapabilityCatalogue_s642_test.cpp
    CapabilityCompare_s642_test.cpp
    # S643 (dep:S642) — TOOL SMOKE TEST (headless Rail 1): the enforceable half of the
    # run → scan → compare proof. READS the COMMITTED vaml_ui_tester/sample.smoke.xaml,
    # parses its in-XAML SCAN DECLARATION (the primary oracle), and drives the compare over
    # a synthetic ScrapeGrid that mirrors BOTH regimes — the FUZZY floor (int/bool/string →
    # text glyph labels + icon → presence, "non-empty == non-empty") and the EXACT
    # fails-loud geometry sentinels (a no-text Rectangle + a Border at tight rects). Asserts
    # the loop PASSES when everything renders and FAILS LOUDLY on a blank geometry/text quad.
    # Also the REVISIT S640b/S641 closure: the smoke's declared capability ids + tolerances
    # round-trip through the compare (the declaration is the authoritative oracle).
    ToolSmoke_s643_test.cpp)

vaml_apply_compiler_policy(vaml-presentation-tests)

target_include_directories(vaml-presentation-tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/presentation/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/tools/include   # S293: app.cpp includes <vaml/tools/VBamlReader.h>
    ${CMAKE_CURRENT_SOURCE_DIR}/../../vaml_viewer   # S222: the shared host's header (app.h)
)
# S642 (committed sidecar fixture): the emitter-sidecar sample the C++ headless test
# validates against (the committed fixture half of the sync token — the WPF side commits
# to a COMITTED fixture the C++ side reads, so a drift is enforced, not assumed).
target_compile_definitions(vaml-presentation-tests PRIVATE
    VAML_TEST_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../fixtures"
    # S643: the committed smoke `.xaml` (vaml_ui_tester/sample.smoke.xaml) the headless
    # S643 suite parses — the repo root is CMAKE_SOURCE_DIR.
    VAML_UI_TESTER_DIR="${CMAKE_SOURCE_DIR}/vaml_ui_tester"
)
target_include_directories(vaml-presentation-tests SYSTEM PRIVATE
    ${VAML_DEPS_DIR}
)

if(MSVC)
    target_compile_options(vaml-presentation-tests PRIVATE /external:W0)
else()
    target_compile_options(vaml-presentation-tests PRIVATE "-Wno-#warnings")
endif()

target_link_libraries(vaml-presentation-tests PRIVATE vaml-presentation vaml-tools)

add_test(NAME vaml-presentation-tests COMMAND vaml-presentation-tests)
