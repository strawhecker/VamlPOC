#pragma once
// S207 (dep:S206) — the Scene→command-buffer encoder (vaml::vulkan::ui):
// walks the REAL core visual tree (vaml::core::UIElement) and produces the
// S206 DrawItem list the UiScene batcher consumes — draw list BY MATERIAL,
// z-order VIA TREE ORDER.
//
// S206 is the named consumer's BATcher: it takes a flat std::vector<DrawItem>,
// groups CONTIGUOUS same-key runs via batch_plan (one vkCmdDrawIndexed each),
// then records the indexed draws. S207 is the missing FEED: it walks the core
// visual tree and emits DrawItem items in the exact order UiScene::set_items
// expects:
//
//   * Z-ORDER VIA TREE ORDER (the S207 headline): a depth-first PRE-ORDER walk
//     (this element, then its children in index/visual order) emits later
//     children AFTER earlier ones — so a later sibling, drawn later, paints ON
//     TOP of an earlier one. The emitted list is already z-ordered; no sorting
//     pass, no z-index field.
//
//   * DRAW LIST BY MATERIAL: each visited element classifies to a MaterialKind
//     (the material vocabulary below), and only NON-None visuals are appended.
//     Because the walk is in tree order, same-material elements that are
//     ADJACENT in the tree collapse into CONTIGUOUS runs — exactly the input
//     batch_plan turns into a single draw per run. An element whose material
//     differs from its neighbor starts a NEW run (separate draw), preserving
//     z/insertion order (the batching never reorders — the S206 guarantee).
//
// SPLIT (the S162/S200/S206 precedent):
//   * PURE DECISION SEAMS (headless-testable, no Vulkan runtime) —
//       MaterialKind { None, Solid, Border, Text, Monochrome }
//       ElementVisual  (MaterialKind + the DrawItem it contributes)
//       classify_element(UIElement&)  (default classifier -> None for base)
//       MaterialGroupCount(items)     (contiguous same-material-run count)
//       VisualWalkStep / visual_walk_steps()  (the fixed ordered walk contract)
//     These are the S207 proof surface proven in ctest WITHOUT a live runtime.
//   * encode_visual_tree(...) — the headline encoder: a depth-first pre-order
//     walk over the REAL core tree that appends each visited element's DrawItem
//     (via the caller's `visualOf` → ElementVisual) into `out`, honoring the
//     skip rules (None material, degenerate geometry, Collapsed visibility).
//     It is a PURE WALKER over a BORROWED tree — no RAII owner, no resource.
//
// S207 does NOT own a second "render model": it BORROWS the core tree (const
// UIElement&) and emits S206 DrawItems directly. No per-element instancing/
// secondary buffers here — S209 GPU instanced/indirect batching is recorded
// NO-GAP, not silent. ADR-018: zero new locks (single-threaded walk + encode,
// the Sprint-5 per-frame CPU model stated in S206/S201). ADR-011 maintained:
// the encoder lives in vaml-vulkan (core gains no render surface); vaml-vulkan
// links vaml-core (a legitimate Vulkan→core edge, matching the PUBLIC
// glfw/vulkan/vma/image edges).
//
// NO-GAP (recorded, not silent):
//   - S208 (dep:S207) honors Opacity + Clip + RenderTransform + composes the
//     per-element Model into UiPushConstants.mvp. S207 delivers the structural
//     walk + material grouping BASE; transforms/clip/opacity are S208's named
//     step. The transform-owner sentinel in UIElement.h resolves at S208.
//   - S400 (Text control) / S364 (templates) supply REAL per-control materials
//     + glyph UVs; until then classify_element's default returns None for base
//     elements (the forward seam real controls replace, kept-and-extended).
//   - TextGlyph UV assignment (glyph atlas sub-rects per glyph) is S400; S207
//     emits positioned rects only.
//   - Monochrome MaterialKind is CARRIED (mirrors UiShaderKind::Monochrome) but
//     not exercised here — S400_1/S528_1 own it (recorded).

#include <vaml/vulkan/ui/UiScene.h>   // DrawItem, solid_rect/border_rect/text_glyph, ui_item_degenerate
#include <vaml/vulkan/ui/UiPipeline.h> // Color4
#include <vaml/vulkan/ui/GroupComposite.h> // S1591 D7 — CompositeNode (composition-node TREE builder)

#include <vaml/core/Element.h>        // Text (S400 — real per-control material THROUGH the default classifier)
#include <vaml/core/UIElement.h>      // vaml::UIElement, Visibility (the REAL core visual tree)
#include <vaml/core/Effect.h>         // S511 — DropShadowEffect/BlurEffect (the effect model + seams)

#include <cstdint>
#include <cstddef>
#include <functional>
#include <span>
#include <vector>

#ifndef VAML_VULKAN_EXPORT
#  define VAML_VULKAN_EXPORT
#endif

namespace vaml::vulkan::ui {

// ---------------------------------------------------------------------------
// PURE DECISION SEAMS (headless-testable; no Vulkan runtime required)
// ---------------------------------------------------------------------------

// The material vocabulary for S207's "draw list by material" grouping. Mirrors
// UiShaderKind (Solid/Border/Text/Monochrome) plus None for a visited element
// that contributes NO visual (a base/container element with no control render).
// Two ADJACENT elements of the SAME material collapse into one contiguous run
// (one batched draw via S206); a material CHANGE starts a new run (new draw,
// z/insertion order preserved). Monochrome is CARRIED for S205_1/S400_1 but
// deliberately not exercised by S207's default classifier (recorded NO-GAP).
enum class MaterialKind
{
    None = 0,        // contributes no draw (base/container; no control render yet)
    Solid = 1,       // a flat straight-alpha rectangle      -> DrawItemKind::SolidRect
    Border = 2,      // a rectangular stroke                  -> DrawItemKind::BorderRect
    Text = 3,        // a positioned glyph quad               -> DrawItemKind::TextGlyph
    Monochrome = 4,  // monochrome-tint mask (S205_1; carried, unexercised here)
};

// One visited element's contribution to the draw list: the material the element
// classifies to + the S206 DrawItem that material renders. `kind == None` means
// "contribute nothing" (the element still walks its children — a container
// contributes no draw but its subtree does).
struct ElementVisual
{
    MaterialKind kind = MaterialKind::None;
    // The element's SINGLE DrawItem (the standing contract). Meaningful only
    // when kind != None AND `glyphs` is empty. The S206/S207 single-item arms
    // (Solid/Border/Monochrome + the default) fill this.
    DrawItem     item{};
    // S409_1 — MULTI-GLYPH text: when non-empty, this REPLACES `item` — the
    // encoder appends EVERY entry (in order) instead of `item`. A real
    // TextBlock (whose text renders as N SDF glyph quads, one per placed +
    // renderable codepoint) fills this via the live atlas-aware classifier
    // (build_text_glyph_items over the real SdfAtlas metrics). All existing
    // single-item arms leave it EMPTY — fully backward compatible.
    std::vector<DrawItem> glyphs{};
};

// S1591 / D7 — the type-switch classifier `classify_element(UIElement&)` is
// DELETED. The live render authority is now `UIElement::OnRender` (§7): the
// production seam `default_visual_of()` (VamlRenderer.cpp) drives
// `render_element_to_items` so every draw ORIGINATES from an element's own
// `OnRender` (WPF-faithful). No closed-enum type-id dispatch remains on the
// render path (gate 4). See UiSceneEncoder.cpp for the removal record.

// The S208 effective-Opacity seam: the WPF compositor-subtree model (S822 dep:
// S821) — the render alpha the encoder multiplies into the emitted item. WPF
// reaches a subtree's alpha by COMPOSITION (`base.VisualOpacity`,
// UIElement.cs:2689-2691): a child under an Opacity=0.5 panel renders at
// 0.5 × its own opacity. Opacity is registered with PropertyFlags::None (NOT
// inherited — S822), so each opacity() reads ONLY its own local (default 1.0);
// there is no inheritance cascade to double-count, and the genuine observable
// result is the render-tree ancestor-chain PRODUCT at encode time:
//     effective_opacity(e) = Π opacity(x) over the visual-ancestor chain incl. e.
// A child's OWN local opacity multiplies in under its ancestors (0.8 under a
// 0.5 parent → 0.4, WPF-observable). The encoder folds the result into the
// item alpha. Pure + headless-testable.
//
// S1590b: this standalone function is RETAINED COLD (external/test callers; it
// intrinsically needs an ancestor up-walk). It is NO LONGER called per element
// in the encoder hot loop — `encode_visual_tree` now THREADS the same product
// down the DFS walk (O(1) per element). Retained for the parity-oracle test +
// any cold caller; kept-and-extended, never silently dropped.
VAML_VULKAN_EXPORT double effective_opacity(const vaml::UIElement& element) noexcept;

// Counts the number of CONTIGUOUS same-material runs in a draw list — the
// "draw list by material" proof (and the exact number of batched draws S206's
// batch_plan will produce for a fully encoded list, since each contiguous
// same-material run batches into one draw). Degenerate items are SKIPPED
// (mirroring batch_plan, so the count matches the scene's batch_count()).
// Emits in LIST ORDER, never reorders. Pure + headless-testable.
VAML_VULKAN_EXPORT std::uint32_t MaterialGroupCount(std::span<const DrawItem> items) noexcept;

// The S207 record/walk contract (the S166/S201/S206 record-plan precedent):
// the fixed ordered steps encode_visual_tree runs per visited element.
enum class VisualWalkStep
{
    Classify,        // classify the element -> MaterialKind (classify_element default)
    SkipNone,        // MaterialKind::None -> contribute nothing (children still walk)
    SkipCollapsed,   // Visibility::Collapsed -> contribute nothing (children still walk)
    SkipDegenerate,  // zero/negative extent -> ui_item_degenerate skip (children still walk)
    Append,          // else append the element's ElementVisual.item to the draw list
};

VAML_VULKAN_EXPORT const std::vector<VisualWalkStep>& visual_walk_steps() noexcept;

// Maps a MaterialKind to the S206 draw item kind it renders (the S206
// draw_kind_to_shader precedent): Solid->SolidRect, Border->BorderRect,
// Text->TextGlyph, Monochrome->SolidRect (a mask quad; the mono fragment
// consumes it — carried, unexercised), None->SolidRect (unreachable — a None
// visual is skipped before append). Pure + headless-testable.
VAML_VULKAN_EXPORT DrawItemKind material_to_draw_kind(MaterialKind kind) noexcept;

// ---------------------------------------------------------------------------
// S511 — the effect render seam (headless VERTICAL-SLICE).
// ---------------------------------------------------------------------------

// Appends the S511 effect draws for `element`'s (already-classified) `visual`
// into `out`, honoring the element's own Effect (from its out-of-line slot):
//   * DropShadowEffect -> an OFFSET translucent shadow quad is appended FIRST
//     (BEHIND, via z-order), from the core drop_shadow_offset/drop_shadow_color
//     seams, then the element's own quad follows (the caller appends it). The
//     sharp (unblurred) shadow is the honest VERTICAL-SLICE default; the REAL
//     offscreen separable-Gaussian blur/blit is the recorded NO-GAP forward
//     token (see RENDER_SURFACE.md "Effects").
//   * BlurEffect -> pass-through (renders as-is; the blur is the NO-GAP token).
//   * nullptr / a None visual -> no effect draw.
// Pure + headless-testable. Called BY encode_visual_tree (below) between the
// element's own Skip/Append decision and its append, so the shadow precedes the
// element's quad in z-order.
VAML_VULKAN_EXPORT void
append_effect_draws(const vaml::Effect* effect, const vaml::UIElement& element,
                    const ElementVisual& visual, std::vector<DrawItem>& out,
                    bool bake_render_state = true) noexcept;

// ---------------------------------------------------------------------------
// The headline encoder (the REAL S207 surface; walks the REAL core visual tree)
// ---------------------------------------------------------------------------

// Encodes the core visual tree rooted at `root` into the S206 draw list `out`
// as a depth-first PRE-ORDER walk (this, then children in index/visual order):
//
//   * Z-ORDER VIA TREE ORDER: the emitted sequence IS the z-order — a later
//     sibling paints ON TOP of an earlier one because it is appended later.
//   * DRAW LIST BY MATERIAL: `visualOf(element)` returns the element's
//     ElementVisual (material + draw); non-None visuals append their item.
//   * SKIP RULES (per visited element, in visual_walk_steps order):
//       Hidden/Collapsed (self OR any visual ancestor) -> contributed nothing
//           AND its SUBTREE is PRUNED (WPF VisualOpacity-0 composition,
//           UIElement.cs:3023; pushOpacity only when Visible, :2687-2689) —
//           realized by the S1590b threaded walk's `hiddenAncestor` flag.
//       MaterialKind::None  -> contributed nothing (its subtree still walks)
//       ui_item_degenerate(item) (zero/negative extent) -> skipped (no draw)
//   * OPACITY: the effective subtree alpha (Π opacity over the visual-ancestor
//     chain incl. this element) is THREADED down the S1590b walk as
//     `effectiveOpacity` — O(1) per element, no per-ancestor up-walk, no cast.
//     (`effective_opacity(...)` is retained COLD for external/test callers and
//     is no longer called per element in the hot loop.)
//   * `out` is APPENDED to in tree order (the caller may feed a scratch vector);
//     it is z-ordered AND naturally material-grouped (adjacent same-material
//     elements are contiguous) — the exact input S206's batch_plan turns into
//     one vkCmdDrawIndexed per contiguous same-material run.
//
// `visualOf` is a non-owning, read-only classifier over the BORROWED tree (the
// element outlive this call). Default: pass classify_element-wrapping lambdas
// until real control materials land (S400/S364 replace the seam, not a backfill).
//
// FEED CONTRACT (completes "visual tree → UiScene"): a consumer calls
//     encode_visual_tree(root, visualOf, items);
//     scene->set_items(items);      // compacts + encodes buffers + batch_plan
//     scene->record_draw(cmd);      // the batched indexed draws
// The emitted list is directly consumable: scene->batch_count() equals
// MaterialGroupCount(items) (for a fully-encoded list; the live [s207-live]
// POC block asserts exactly this on a real driver). This function is a PURE
// WALKER — it owns nothing, allocates transiently into `out`, and adds zero
// locks (ADR-018).
VAML_VULKAN_EXPORT void
encode_visual_tree(const vaml::UIElement& root,
                   const std::function<ElementVisual(const vaml::UIElement&)>& visualOf,
                   std::vector<DrawItem>& out);

// ---------------------------------------------------------------------------
// S1591 / D7 §5 — build the faithful WPF composition-node TREE from the REAL
// core visual tree (the boundary-carrying the GPU offscreen pass S482/S483
// consumes; the flat `encode_visual_tree` above is the PER-PRIMITIVE model).
// ---------------------------------------------------------------------------
// WPF's compositor is a TREE of `DUCE.CompositionNode`s, one per `Visual`
// (Visual.cs RenderRecursive): a Visual's OWN content is attached to its node
// (`UpdateContent -> RenderContent`), each child Visual is a nested node
// (`UpdateChildren -> CompositionNode.InsertChildAt`), and the node's alpha is
// set from that Visual's OWN `VisualOpacity` (`UpdateOpacity -> SetAlpha`,
// Visual.cs:1301-1319). The node's alpha therefore fades its ENTIRE flattened
// sub-tree — its content AND every descendant node — applied ONCE, recursively
// (a GROUP composite), NOT folded into each primitive.
//
// This function produces exactly that tree for the BORROWED core visual tree
// rooted at `root`: for each element it emits ONE `CompositeNode` with
//   * `alpha`    = the element's OWN local `opacity()` (VisualOpacity ->
//                  CompositionNode.SetAlpha). Ancestors are NOT folded into it —
//                  the TREE NESTING composes the product at composite time
//                  (`composite_tree`, GroupComposite.h), so the per-node alpha
//                  is applied ONCE per visual. This is the divergence closed:
//                  the flat encoder folds the ancestor product into every item
//                  (per-primitive), this carries the boundaries faithfully.
//   * `transform` = the element's resolved `VisualTransform` — the
//                  `CompositionNode.SetTransform` node property (Visual.cs:1396),
//                  mapping this node's local space into its parent's; composed
//                  down by `composite_tree` so it moves the WHOLE sub-tree.
//   * `offset`    = the element's layout anchor RELATIVE to its parent (WPF
//                  `VisualOffset = ar.rect.topLeft`) — the `CompositionNode.
//                  SetOffset` node property (Visual.cs:1587), a parent-space
//                  translation applied AFTER SetTransform, reconstructing the
//                  world position from the LOCAL content.
//   * `clip`      = the element's resolved `VisualClip`/layout clip — the
//                  `CompositionNode.SetClip` node property (Visual.cs:1520), a
//                  root-space hard scissor over the whole sub-tree.
//   * `scrollClip`= the element's `VisualScrollableAreaClip` (`Rect?`) — the
//                  `CompositionNode.SetScrollableAreaClip` node property
//                  (Visual.cs:1555), an outer/root-space hard scissor over the
//                  whole sub-tree.
//   * `alphaMask`/`cacheMode`/`guidelines`/`renderOptions`/`effect` — the
//                  remaining `DUCE.CompositionNode` node properties from the same
//                  Visual register: `SetAlphaMask` (VisualOpacityMask, :1353),
//                  `SetCacheMode` (VisualCacheMode, :1477), `SetGuidelineCollection`
//                  (X/YSnappingGuidelines, :1622), `SetRenderOptions`
//                  (EdgeMode/BitmapScalingMode/ClearTypeHint/TextRenderingMode/
//                  TextHintingMode, :1697), `SetEffect` (VisualEffect, :1438).
//                  Each is a NODE property applied ONCE to the whole flattened
//                  sub-tree by `composite_tree` (the effect reaches descendants).
//                  The element's Effect is NOT baked into `items` as a per-element
//                  shadow quad here — it lives on the node.
//   * `items`    = the element's OWN content — the DrawItems its `visualOf`
//                  produces (the OnRender seam) LOCALIZED to the element's local
//                  space (world anchor subtracted) at LOCAL alpha, plus its
//                  effect draws (also local). Transform/offset/clip/scrollClip
//                  are NODE properties, NOT baked into the items.
//   * `children` = its child Visual nodes, in visual/ZIndex order
//                  (`visual_child_at`), nested ON TOP of `items`
//                  (content-behind-children, Visual.cs class doc).
// A Hidden/Collapsed element (or a Hidden ancestor's subtree — Visibility
// composes down through `ensureInvisible`, UIElement.cs:3023) is pruned: its
// node alpha is 0 and it carries no content/children (an invisible gallery).
//
// FEED CONTRACT (S482/S483): the GPU per-visual offscreen pass composites this
// exact tree, reproducing `composite_tree`'s math on the device. Until that
// raster lands, the reference `composite_tree` composites this tree headlessly
// (proving the encoder can represent the faithful model) while the LIVE flat
// DrawItem path still folds per-primitive (`encode_visual_tree`). This is the
// authoritative semantic target — NOT a second authority, NOT a silent backfill.
//
// `visualOf` is the same material authority seam `encode_visual_tree` uses (the
// OnRender driver); the element tree is BORROWED (outlives this call). Pure
// walker: owns nothing, allocates the returned tree only.
VAML_VULKAN_EXPORT CompositeNode
build_composition_tree(const vaml::UIElement& root,
                       const std::function<ElementVisual(const vaml::UIElement&)>& visualOf);

} // namespace vaml::vulkan::ui
