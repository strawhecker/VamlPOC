# S1505 session-context

last_command: implementit (uninterrupted) — STEP 2: ITextView interface + TextContainer.TextView seam.
Authored src/core/include/vaml/core/ITextView.h as a 1:1 translation of the WPF internal
ITextView.cs (901 lines) interface declaration proper (methods :59-481, properties :496-521,
events :534-556). Header-only pure interface (exactly like ITextContainer.h / ITextSelection.h —
an internal interface carries no .cpp). The TextContainer.TextView() / set_TextView() accessor
seam was already present from step 1 and is confirmed faithful.
  - Synchronous surface translated: GetTextPositionFromPoint/GetRectangleFromTextPosition/
    GetRawRectangleFromTextPosition(out Transform)/GetTightBoundingGeometryFromTextPositions/
    GetPositionAtNextLine/GetPositionAtNextPage/IsAtCaretUnitBoundary/GetNextCaretUnitPosition/
    GetBackspaceCaretUnitPosition/GetLineRange/GetGlyphRuns/Contains/Validate()/Validate(Point)/
    Validate(ITextPointer)/ThrottleBackgroundTasksForUserInput + properties RenderScope/
    TextContainer/IsValid/RendersOwnSelection/TextSegments + Updated event.
  - OMITTED-THREADING (deliberate strip, recorded in the header banner, NOT invented-over):
    Bring{Position,Point,Line,Page}IntoViewAsync(:394/400/411/422), CancelAsync(:429), the four
    Bring*IntoViewCompleted events + their four EventArgs (AsyncCompletedEventArgs) + four delegate
    companions — all dispatcher-async machinery. Observable contract (bring-into-view) owned by the
    concrete TextView's synchronous logic at its own step; async scheduling is host-injected.
  - C++ type mappings match the sibling text interfaces exactly: Point/Rect from Geometry.h;
    out Transform -> std::shared_ptr<Transform>&; Geometry return -> std::shared_ptr<Geometry>;
    ReadOnlyCollection<GlyphRun> -> std::vector<std::shared_ptr<GlyphRun>>; TextSegment by value
    (forward-declared) for GetLineRange, std::vector<std::shared_ptr<TextSegment>> for TextSegments
    (matching ITextRange.h's existing mapping); double kept WPF-exact.
plan_digest: >-
  S1505 one-shot rebuild of TextBoxBase + WPF text family, 1:1 from E:\GitRepos\wpf.
  DP identity = (name, owner), numeric PropertyId (id<<16|slot), appended via --append
  (never --manifest). Engine core depth-first:
  SplayTreeNode -> TextTreeNode -> {TextTreeTextNode, TextTreeRootNode, TextTreeObjectNode,
  TextTreeTextElementNode} -> TextTreeTextBlock -> TextTreeRootTextBlock -> TextTreeText ->
  [change-notification leaf cluster] -> [STEP 1: TextContainer node-layer seams] ->
  [STEP 2: ITextView interface (DONE)] -> STEP 3 TextSchema predicate subset -> STEP 4a/4b/4c
  TextPointerBase -> STEP 5 TextSchema remainder -> STEP 6 TextRangeEdit(+Tables) ->
  STEP 7 TextPointer concrete -> STEP 8 TextContainer full bodies ->
  STEP 9 TextRange/TextSelection/TextEditor -> facades.
files_touched:
  - src/core/include/vaml/core/ITextView.h      # NEW: 1:1 internal ITextView interface (header-only). Full sync member surface pinned; async bring-into-view cluster recorded OMITTED-THREADING. Includes Geometry.h (Point/Rect) + LogicalDirection.h; forward-declares ITextPointer/ITextContainer/UIElement/Transform/Geometry/GlyphRun/TextSegment.
  - test/unit/ITextViewInterface_test.cpp       # NEW: compile-time member-surface pin. static_assert(std::is_abstract_v) + one decltype(static_cast<&...>) static_assert per member pinning exact signature (names/param types/order/return/constness) incl. the 3 Validate overloads + the Updated data member. No implementer instantiated (TextSegment still forward-declared; PMF to incomplete-return fn is well-formed). Bring*Async asserted absent.
  - test/unit/CMakeLists.txt                    # WIRED ITextViewInterface_test.cpp into vaml-core-tests (after TextContainerSeams_test.cpp).
build_status: >-
  windows-msvc: build\_chk.cmd -> GREEN (msvc-debug build warnings-as-errors clean + ctest PASS).
  ubuntu-clang (VM, /mnt/hgfs/VamlPOC): cmake --preset clang-debug + build + ctest -> LINUX_GREEN.
next_step: >-
  STEP 3 — TextSchema predicate subset: IsFormattingType, IsMergeableInline, IsValidChild,
  IsNonFormattingInline, IsParagraphOrBlockUIContainer (WPF System/Windows/Documents/TextSchema.cs,
  1,221 lines). Rests only on the node layer + type introspection. PRECEDES step 4b (the
  TextPointerBase insertion helpers) — the corrected dependency inversion. Remainder of TextSchema
  at step 5. Then STEP 4a (TextPointerBase tree-only/navigation helpers), then 4b (after schema
  predicates), then 4c (layout helpers; uses ITextView landed here at step 2).
notes: >-
  SELF-AUDIT: authored ONLY from ITextView.cs. Every sync member present in source order
  (methods → properties → events). OMITTED rows are the dispatch-async cluster ONLY (Bring*Async,
  CancelAsync, the four *IntoViewCompleted events + their AsyncCompletedEventArgs types + four
  delegates) — each is dispatcher-only, stripped per the translation contract, NOT silent.
  DECISIVE: ITextView is header-only (pure internal interface) — no .cpp, matching ITextContainer/
  ITextRange/ITextSelection/ITextPointer. No phantom fields, no placeholder bodies. The step-1
  TextContainer.TextView()/set_TextView() seam already backed the ITextView* member. Step 4c
  (TextPointerBase layout helpers) is the first consumer of this interface: GetLineRange,
  GetPositionAtNextLine, GetRectangleFromTextPosition, RenderScope, Validate(ITextPointer),
  IsAtCaretUnitBoundary — all present here.
