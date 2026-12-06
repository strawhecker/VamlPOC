# S1591 (rev 11) — session context

last_command: pedantic-WPF audit -> delete effective_opacity() + composite-authority tests + DP parity (implementit).
plan_digest: Stage 3.4 demolition FINALIZED and WPF-verified. effective_opacity() DELETED — WPF has NO accumulated-opacity helper (findstr EffectiveOpacity over WPF *.cs = 0 hits); opacity is pushOpacity() -> base.VisualOpacity (UIElement.cs:2660/2686), applied per-visual and composed by nesting. Walk stopped threading the product; all fold-asserting tests rerouted to the per-visual composite authority. DP parity confirmed vs UIElement.cs:2660. audit_s1591.py gate updated to assert the demolition.
files_touched:
  - src/core/include/vaml/core/UIElement.h (walk -> (visitor(element,bool), bool); dropped effectiveOpacity)
  - src/core/src/UIElement.cpp (walk: removed inheritedOpacity/effectiveOpacity product; visibility-only prune)
  - src/vulkan/src/ui/UiSceneEncoder.cpp (DELETED effective_opacity(); encode_visual_tree uses (void)effectiveOpacity; no opacity fold)
  - src/vulkan/include/vaml/vulkan/ui/UiSceneEncoder.h (removed effective_opacity decl + stale COLD note)
  - build/audit_s1591.py (gate: effective_opacity MUST be absent — demolition)
  - test/unit/UiSceneEncoder_transform_test.cpp (composite-pixel opacity test replaces helper unit test)
  - test/unit/VisibilitySemanticsS1590a_test.cpp (composite product 0.4 / detached 0.6)
  - test/unit/HotLoopS1590b_test.cpp (base-alpha oracle; product via composite subtree pixels)
  - test/unit/ViewerTransparency_s595_test.cpp (composite pixel (0x80/255)*0.5)
  - test/unit/ViewerGrowth11ab_test.cpp (deepest-node cumulative alpha: child-under-panel 0.6, own 0.8)
  - test/unit/VamlRenderer_alpha_test.cpp (composite_max_alpha up to 0.5)
build_status:
  - windows-msvc: audit OK + /WX clean + ctest 4/4 PASS
  - ubuntu-clang (VM clang 21): CFG=0 BUILD=0 CTEST=0 4/4 PASS
  - gpu-device (RTX A5000): 15 cases / 163 assertions PASS
next_step: named backlog unchanged — Stage 2 (real Push{OpacityMask,Effect,Guideline}); Stage 4 (consume remaining stored Visual register members, incl. routing node.alpha through composition_values().opacity if desired); S482 residuals (16-seg curve flatten, even-odd hole fills, general non-ellipse clip stencil).
notes:
  - Opacity authority is SINGLE: build_composition_node sets node.alpha = element.opacity() (LOCAL); composite_tree/milcore nesting materializes the ancestor product. No item-alpha fold. No effective_opacity helper.
  - DP parity confirmed: VAML Opacity = WithDefault(1.0, PropertyFlags::None), NO ValidateFunc, NO coerce, NOT inherited == WPF UIElement.cs:2660 (UIPropertyMetadata(1.0d, Opacity_Changed), no Validate/Coerce).
  - Softer stale prose comments may still mention effective_opacity in a few test headers — cosmetic only; no code path uses it.
  - No commits. Working tree only. No new md files.
