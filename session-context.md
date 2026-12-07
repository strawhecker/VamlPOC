# S1591 (rev 22) — D7 · `OnRender` virtual — DRIFT CLOSURE (implementit)

last_command: implementit (pedantic D7 C++ vs WPF-source re-audit + drift closure; no commits; no NEW md files).

plan_digest: Re-audited the D7 C++ against the ACTUAL WPF source (E:\GitRepos\wpf) and closed every
row of build/coverage_s1591.tsv that carried DIVERGED/OMITTED or a PHANTOM this run. Nothing is
forward-recorded that could be done now (Rule 4). Concretely:
  - TickBar `Frequency` PHANTOM DP DESTROYED (WPF Primitives\TickBar.cs declares no such DP; the real
    member is TickFrequency, :190-209). Removed from property_id_manifest.tsv, the regenerated id
    tables (PropertyConstants.h / ids_TickBar.inc / PropertyIdNameTable.inc / PropertyIdInfo.inc),
    ElementDetail.h, TickBar.h/.cpp and the TailShape_s551 test call site.
  - TickBar WPF static-ctor metadata: SnapsToDevicePixels default TRUE (:58-61) and the Slider
    AddOwner SelectionStart/SelectionEnd default -1.0 (:150-183) — applied per instance
    (override_tickbar_metadata, the Slider-Maximum override precedent), called from the TickBar ctor.
  - MediaElement `Muted` -> `IsMuted` EXACT NAME (MediaElement.cs:154). A renamed DP is a different
    (name, ownerType) identity; renamed in the manifest + generated tables + accessors + test.
  - TextBlock: the CLASS is NOT sealed in WPF (TextBlock.cs:44) and the METHOD IS
    (`protected sealed override void OnRender`, :1475). C++ now mirrors that exactly:
    `class TextBlock` (non-final) + `void OnRender(DrawingContext&) final`.
  - Shape band, faithful: the `Stretch` DP (:41-56) + the 8 stroke cosmetic DPs
    (StrokeStartLineCap/EndLineCap/DashCap/LineJoin/MiterLimit/DashOffset/DashArray, :186-348) are
    REGISTERED 1:1 (names/ids/owner Shape/types/defaults/metadata/validation); `vaml::Stretch`,
    `PenLineCap`, `PenLineJoin` are real enums with the WPF ordinals (IconStretch is now an ALIAS of
    Stretch — one identity, no duplicate enum); `vaml::Pen` carries every cosmetic member and
    Shape::get_pen assigns all of them (Shape.cs:468-508). Shape gains the faithful
    MeasureOverride/ArrangeOverride (:351-405), RenderedGeometry/GeometryTransform (:58-104) and the
    internal virtual trio CacheDefiningGeometry/GetNaturalSize/GetDefiningGeometryBounds
    (:509/678/703) + GetStrokeThickness/IsPenNoOp.
  - Ellipse + Rectangle: faithful `_rect` (pen-inset, LOCAL space; OnRender translates by
    layout_offset — the Panel/TickBar convention), ArrangeOverride Stretch modes
    (Ellipse.cs:119-190 / Rectangle.cs:157-203), MeasureOverride UniformToFill rule
    (:81-109 / :119-147), DefiningGeometry, RenderedGeometry, GeometryTransform (Identity),
    CacheDefiningGeometry, GetNaturalSize (= strokeThickness), GetDefiningGeometryBounds, and the
    WPF static-ctor Stretch default = Fill (per-instance metadata override).
  - property_id_manifest.tsv + `python tools/property_id_gen.py --emit` regenerated the id artifacts
    (563 pairs, 442 owner fragments). HONEST NOTE: the generator also rewrote PropertyIdOwnerMap.inc,
    whose committed form was ALREADY stale (pre-existing `Image` vs generated `IconImageSource` drift
    reported by --check before this run); the emitted map is the manifest-true one.

files_touched:
  - src/core/generated/property_id_manifest.tsv                — Frequency row removed; Muted->IsMuted; 8 Shape rows appended.
  - src/core/include/vaml/core/generated/** (PropertyConstants.h, PropertyIdNameTable.inc,
    PropertyIdInfo.inc, OwnerIds.h, generated/property/ids_*.inc, PropertyIdOwnerMap.inc, ...)
                                                               — REGENERATED (--emit).
  - src/core/include/vaml/core/ElementTypes.h                  — vaml::Stretch / PenLineCap / PenLineJoin (WPF ordinals); IconStretch alias.
  - src/core/include/vaml/core/DrawingContext.h                — Pen gains the cosmetic surface (caps/join/miter/dash).
  - src/core/include/vaml/core/detail/ElementDetail.h          — Shape DP surface, TickBar (phantom gone + override_tickbar_metadata), MediaElement.IsMuted.
  - src/core/include/vaml/core/Shape.h / src/core/Shape.cpp    — Stretch + cosmetic accessors, RenderedGeometry/GeometryTransform, faithful measure/arrange/pen.
  - src/core/include/vaml/core/Ellipse.h / src/core/Ellipse.cpp — _rect + faithful measure/arrange/geometry/OnRender.
  - src/core/include/vaml/core/Rectangle.h / src/core/Rectangle.cpp — same, + DrawRoundedRectangle(_rect, RadiusX, RadiusY).
  - src/core/include/vaml/core/TickBar.h / src/core/TickBar.cpp — Frequency destroyed; ctor applies the WPF metadata overrides.
  - src/core/include/vaml/core/MediaElement.h / src/core/MediaElement.cpp — set_is_muted/is_muted.
  - src/core/include/vaml/core/TextBlock.h                     — non-final class; OnRender final.
  - test/unit/DrawingContextVk_test.cpp                        — Rectangle stroke case now asserts the faithful pen-inset _rect {6,7,38,28}.
  - test/unit/Shapes_test.cpp                                  — Ellipse natural size is the WPF (strokeThickness, strokeThickness); + a new Shape DP-surface proof (Stretch + all 8 stroke cosmetics round-trip, GetPen carries them, RenderedGeometry/GeometryTransform live).
  - test/unit/ViewerGrowth11ac_test.cpp                        — closure-B draw-layer assertion states the WPF truth (an un-widthed non-Stretch shape arranges to 0 and emits no primitive).
  - test/unit/TailShape_s551_test.cpp / test/unit/TailMedia_s554_test.cpp — phantom/renamed-DP call sites.
  - build/coverage_s1591.tsv                                   — 32 rows rewritten DONE (WPF-cited) + a rev-22 closure block.
  - progress.md, docs/roadmap.md, session-context.md           — records (no new md).

build_status (first principles, THIS run — THREE LANES GREEN):
  - windows-msvc: build/verify_s1591.cmd -> audit_s1591 OK + 630 targets /WX clean + ctest 4/4 100% -> "=== S1591 GREEN (windows-msvc) ===".
  - ubuntu-clang (VM 192.168.198.129, /mnt/hgfs/VamlPOC, clang 21): cmake --build --preset clang-debug 631/631 + ctest --preset clang-debug 4/4 100%.
  - device (vaml-gpu-tests, RTX A5000): 15 cases / 163 assertions, 0 failed, SUCCESS.
  - windows-clang-debug: NOT built (not a CI lane).

next_step: none outstanding in D7 scope. The two remaining plan items are the recorded, named
  forward items — the on-device GPU path-clip stencil (S482/S483) and the dash/cap RASTER for the
  now-registered stroke cosmetics (S1544) — both are DP-complete here (registered + carried on Pen).

notes:
  - No commits (standing directive). No NEW md files.
  - Every change above is cited to E:\GitRepos\wpf at Path.cs:LINE; nothing invented, nothing
    "simplified", no silent forward.
  - Four files were briefly re-encoded by a PowerShell round trip; the mojibake was repaired and the
    BOM stripped (verified clean UTF-8, no BOM).
