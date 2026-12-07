#pragma once
// S1591 (rev 10, dep:S1590b) — GROUP COMPOSITING reference model
// (`vaml::vulkan::ui`). The executable, headless spec of the WPF group-alpha
// contract that the LIVE GPU composer must match.
//
// ---------------------------------------------------------------------------
// WHY THIS EXISTS (Rule 4 / NO-LAZY-LLM / WPF-source ground truth)
// ---------------------------------------------------------------------------
// The S1591 §5 divergence is: the live encoder folds opacity PER PRIMITIVE
// (`UiSceneEncoder.cpp`: `visual.item.a *= effectiveOpacity`; sink
// `push_item`: `item.a *= s.opacity`). WPF does NOT do that. Its ground truth:
//
//   Visual.UpdateOpacity (Visual.cs:1301) ->
//       DUCE.CompositionNode.SetAlpha(handle, opacity, channel) (Visual.cs:1315)
//
// `SetAlpha` sets the alpha on the COMPOSITION NODE — the MilCore compositor
// applies that alpha ONCE to the whole flattened sub-tree of that visual (a
// GROUP composite), it is NOT pushed into each primitive. The two models are
// observably identical for a group whose primitives do not overlap (each pixel
// is covered by exactly one primitive), and they DIVERGE for overlapping
// primitives inside a translucent group: the per-primitive product blends each
// primitive against the destination (double-darkening where they overlap),
// while the group composite flattens the primitives together FIRST and applies
// the alpha ONCE (so overlap blends against the sibling, then fades as a unit).
//
// This module is the REFERENCE IMPLEMENTATION of the group model: a small,
// straight-alpha software rasterizer over the S206 `DrawItem` stream plus the
// two composition entry points (`composite_per_primitive` = the current live
// model; `composite_group` = WPF `SetAlpha`). It is:
//   * HEADLESS — no Vulkan device, no swapchain (pure CPU), so it runs on BOTH
//     CI lanes and closes the previously-ABSENT gate-3 `group != per-primitive`
//     overlap test with a REAL assertion (not a prose claim).
//   * The AUTHORITATIVE semantic target the live GPU offscreen layer must hit:
//     `S482`/`S483` (the real raster substrate) replace the per-primitive fold
//     with a per-visual offscreen pass whose composite is the SAME math proven
//     here (`composite_group`). Not a second authority — one semantic, proven
//     headlessly, landed on the GPU at the named raster step.
//
// SPLIT (ADR-011 held): this TU lives in vaml-vulkan (it consumes the
// vaml-vulkan `DrawItem` and produces pixels); it reaches NO Vulkan type.

#include <vaml/vulkan/ui/UiScene.h> // DrawItem (+ the S206 rect constructors)
#include <vaml/vulkan/ui/UiPipeline.h> // Color4
#include <vaml/core/Transform.h> // vaml::Matrix2D (CompositeNode.transform — SetTransform)
#include <vaml/core/Geometry.h>  // vaml::Point (the S482b clip-path contour vertex)

#include <cstdint>
#include <vector>

#ifndef VAML_VULKAN_EXPORT
#  define VAML_VULKAN_EXPORT
#endif

namespace vaml::vulkan::ui {

// Forward declaration — the composition-node tree the `composite_tree` entry
// point consumes (defined below, once the buffer it composites into exists).
struct CompositeNode;

// One straight-alpha 8-bit RGBA pixel (the composite result surface).
struct Rgba8
{
    std::uint8_t r = 0, g = 0, b = 0, a = 0;
};

// A CPU pixel buffer the reference compositor rasterizes into / composites
// onto. Internally it stores PREMULTIPLIED float RGBA per pixel (the standard
// straight-alpha-over accumulation representation); `pixel()` returns the
// un-premultiplied straight-alpha 8-bit result for assertions/inspection.
class VAML_VULKAN_EXPORT CompositeBuffer
{
public:
    CompositeBuffer(int width, int height);

    [[nodiscard]] int width()  const noexcept { return w_; }
    [[nodiscard]] int height() const noexcept { return h_; }

    // Resets every pixel to `c` (default: fully transparent).
    void clear(Rgba8 c = Rgba8{ 0, 0, 0, 0 }) noexcept;

    // The straight-alpha 8-bit color at (x,y). Returns transparent for an
    // out-of-range coordinate (never reads out of bounds).
    [[nodiscard]] Rgba8 pixel(int x, int y) const noexcept;

private:
    int w_ = 0, h_ = 0;
    // Premultiplied float RGBA, 4 floats per pixel (r,g,b,a) in [0,1].
    std::vector<float> px_;

    // The two composition entry points are members of the free-function family
    // below; they need direct premultiplied access.
    friend void rasterize_items(const std::vector<DrawItem>& items, CompositeBuffer& out);
    friend void composite_per_primitive(const std::vector<DrawItem>& items, double groupAlpha,
                                        CompositeBuffer& out);
    friend void composite_group(const std::vector<DrawItem>& items, double groupAlpha,
                                CompositeBuffer& out);
    friend void composite_tree(const CompositeNode& root, CompositeBuffer& out);
};

// Rasterizes `items` into `out` with straight-alpha source-over at each item's
// RECORDED (LOCAL) alpha — NO group alpha is applied here. Each item is filled
// as its (model-transformed) shape with per-pixel fractional coverage; an item's
// OWN clip (when `clipActive`) bounds its coverage. The affine `model` is applied
// to the rect's four corners and the AXIS-ALIGNED bounds of the result are used
// (exact for identity / translate / scale / axis-aligned; a documented AABB for a
// rotated quad — the group-ALPHA contract this module proves needs neither
// rotation nor anti-aliased curves). Rasterized shapes: `SolidRect` fills its
// box; `BorderRect` rasters its true RING (thickness01 band + radius01 corners —
// a Border/Rectangle/RoundedRectangle stroke inks only its band, never the box);
// `shape==1` an analytic ellipse; `shape==2` a capsule segment; `shape==3` a
// barycentric triangle. `TextGlyph` fills its coverage box in this reference
// (atlas sampling is the S409_1 raster, irrelevant to the alpha-vs-group proof).
VAML_VULKAN_EXPORT void
rasterize_items(const std::vector<DrawItem>& items, CompositeBuffer& out);

// PER-PRIMITIVE composition (the CURRENT live encoder model): every item is
// blended onto `out` individually with its effective alpha
// `item.a * groupAlpha * coverage`. This is correct for a group whose
// primitives do not overlap and DIVERGES (double-darkens the overlap) for one
// whose primitives do — the exact pre-group behaviour, reproduced here as the
// reference the group model is measured against.
VAML_VULKAN_EXPORT void
composite_per_primitive(const std::vector<DrawItem>& items, double groupAlpha,
                        CompositeBuffer& out);

// GROUP composition (WPF `Visual.UpdateOpacity -> DUCE.CompositionNode.SetAlpha`,
// Visual.cs:1301-1319): the items are rasterized at their LOCAL alpha into a
// private offscreen layer FIRST (so overlapping primitives blend against each
// other), then that single layer is blended onto `out` with `groupAlpha` applied
// ONCE. This is the faithful WPF semantics the live GPU offscreen layer
// (S482/S483) must reproduce; here it is proven headlessly. A groupAlpha of 1.0
// is bit-identical to the direct `rasterize_items` (the fast-path equivalence).
VAML_VULKAN_EXPORT void
composite_group(const std::vector<DrawItem>& items, double groupAlpha,
                CompositeBuffer& out);

// ---------------------------------------------------------------------------
// Full composition-node TREE (the faithful WPF model — `composite_group` above
// is the degenerate SINGLE-node case of this).
// ---------------------------------------------------------------------------
// WPF's compositor is a TREE of composition nodes, one per Visual
// (Visual.cs RenderRecursive): each Visual's OWN content is attached to its node
// (`UpdateContent -> RenderContent`), each child Visual is a nested node
// (`UpdateChildren -> DUCE.CompositionNode.InsertChildAt`), and the node's alpha
// is set from its VisualOpacity (`UpdateOpacity -> CompositionNode.SetAlpha`).
// The class doc states the z-order: "Derived Visuals render their content first
// and then render the children, or in other words, the content of a Visual is
// always behind the content of its children" (Visual.cs class summary). A node's
// alpha therefore fades its ENTIRE flattened sub-tree — its content AND every
// descendant node — applied ONCE (the group composite), recursively.
//
// `composite_group(items, a, out)` models a single leaf node (content + alpha,
// no children). Real UI is always a tree of such nodes; `composite_tree` is the
// faithful reference for it, and the exact semantic the live per-visual offscreen
// pass (S482/S483) must reproduce when the encoder carries node boundaries.
//
// One node in that tree (mirrors a Visual + its DUCE.CompositionNode):
//   * `alpha`     = the Visual's VisualOpacity (CompositionNode.SetAlpha,
//                   Visual.cs:1315);
//   * `transform` = the Visual's VisualTransform, mapping this node's local
//                   space into its PARENT's (`CompositionNode.SetTransform`,
//                   Visual.cs:1396/1403). It applies to the node's OWN content
//                   AND every descendant node — a parent transform moves its
//                   whole sub-tree (the composition-node contract);
//   * `clip` (root coords) = the Visual's VisualClip / layout clip
//                   (`CompositionNode.SetClip`, Visual.cs:1520/1527). It clips
//                   the node's whole flattened sub-tree (content + children),
//                   applied as a hard region scissor AFTER the node transform
//                   (matching the live per-item clip semantics);
//   * `items`     = the Visual's OWN content (the DrawItems its OnRender records,
//                   at LOCAL alpha, in this node's local space — `RenderContent`);
//   * `children`  = the child Visual nodes (InsertChildAt), painted ON TOP of
//                   `items` (content-behind-children z-order).
//
// `transform`/`clip` are the DUCE.CompositionNode node properties WPF sets from
// the same Visual register (`UpdateTransform`/`UpdateClip`, Visual.cs:1376/1500);
// they are NOT baked into each primitive — that leaf-baking is the divergence
// this node model replaces (a leaf-baked transform never reaches descendants, so
// a transformed parent would not move its children, which is wrong). `alpha`,
// `transform`, `clip` are all applied to the flattened sub-tree ONCE, recursively.
//
// `offset` (CompositionNode.SetOffset, Visual.cs:1587) and `scrollClip`
// (CompositionNode.SetScrollableAreaClip, Visual.cs:1555) are the SAME family of
// node properties: `offset` translates the whole sub-tree in the PARENT's space,
// applied AFTER SetTransform (WPF TransformToOuterSpace); `scrollClip` scissors
// the flattened sub-tree in the node's OUTER (root) space (applied after
// transform+offset, CalculateSubgraphBoundsOuterSpace). Both reach descendants,
// never baked per-primitive.
struct VAML_VULKAN_EXPORT CompositeNode
{
    double alpha = 1.0;                    // VisualOpacity -> CompositionNode.SetAlpha
    vaml::Matrix2D transform = vaml::Matrix2D::identity(); // VisualTransform -> SetTransform (local->parent)
    // VisualOffset -> CompositionNode.SetOffset (Visual.cs:1587). A translation
    // of this node's WHOLE sub-tree in its PARENT's space, applied AFTER
    // SetTransform (WPF TransformToOuterSpace: `m = transform; m.Translate(offset)`).
    // In WPF this is `VisualOffset = ar.rect.topLeft` — the arrange anchor relative
    // to the parent (Vaml keeps it ABSOLUTE, so the builder converts to
    // parent-relative). content is stored LOCAL (element origin), and this offset
    // reconstructs the world position during composition.
    float offsetX = 0.0f, offsetY = 0.0f;
    bool  clipActive = false;              // VisualClip/layout -> SetClip (root coords, hard scissor)
    float clipX = 0.0f, clipY = 0.0f, clipW = 0.0f, clipH = 0.0f;
    // S1591 (item 1.5) — the Clip REGION shape (WPF Clip is a Geometry, not its
    // bounding rect): 0 = Rect (the AABB above), 1 = Ellipse inscribed in it
    // (center (clipGx,clipGy), radii (clipGrx,clipGry)). It clips the node's whole
    // flattened sub-tree (content + children), applied as the region scissor AFTER
    // the node transform — the faithful `CompositionNode.SetClip` region, not its
    // AABB. Populated by the encoder from an EllipseGeometry Clip.
    int   clipShape = 0;
    float clipGx = 0.0f, clipGy = 0.0f, clipGrx = 0.0f, clipGry = 0.0f;
    // S1591 (S482b) — ARBITRARY PATH clip region (WPF `Clip` is ANY Geometry). When
    // the clip geometry is a PathGeometry (or otherwise non-rect/non-ellipse), the
    // encoder flattens it into closed contours (ROOT space) + its fill rule and sets
    // `clipShape == 2`; `composite_tree` then rasterizes per-pixel EvenOdd/Nonzero
    // coverage and multiplies it into the flattened sub-tree layer — the AABB
    // (`clipX/Y/W/H`) bounds the region but the contour mask clips to the TRUE
    // region (a triangular / arbitrary path Clip clips to its shape, NOT its AABB).
    // This mirrors the source-faithful WpfGfx geometric-mask layer
    // (`CBaseSurfaceRenderTarget::BeginLayer(..., pGeometricMask, ...)`); the
    // per-pixel mask coverage is rasterized with the SAME scan logic as the fill
    // (`tessellate_fill` / `scanner.cpp` Wind/Alternate). Empty contours + clipShape
    // 2 falls back to the AABB scissor.
    bool clipPathActive = false;
    bool clipPathNonzero = false;                            // false = EvenOdd, true = Nonzero
    std::vector<std::vector<vaml::Point>> clipPathContours;  // closed flattened contours (root space)
    // VisualScrollableAreaClip -> CompositionNode.SetScrollableAreaClip
    // (Visual.cs:1555). A `Rect?` hard region scissor over the flattened sub-tree
    // in the node's OUTER (root) space (CalculateSubgraphBoundsOuterSpace applies
    // it AFTER transform+offset). Inactive when the WPF `Rect?` is null.
    bool  scrollClipActive = false;
    float scX = 0.0f, scY = 0.0f, scW = 0.0f, scH = 0.0f;
    // --- Remaining DUCE.CompositionNode node properties (Visual.cs) -----------
    // Each applies to the WHOLE flattened sub-tree (content + descendants) ONCE,
    // exactly like alpha/transform/clip/offset/scrollClip above — never baked
    // per-primitive. Populated by the encoder from `Visual::composition_values()`.
    //
    // VisualOpacityMask -> CompositionNode.SetAlphaMask (Visual.cs:1353). The
    // mask's per-pixel coverage modulates the flattened sub-tree alpha ONCE
    // (content-behind-children flattened first, then masked). `alphaMaskCoverage`
    // is the uniform coverage (a SolidColorBrush mask is exact: coverage =
    // color.a); a per-pixel gradient/image brush mask is the S482/S483 raster.
    bool  alphaMaskActive   = false;
    float alphaMaskCoverage = 1.0f;
    // VisualCacheMode -> CompositionNode.SetCacheMode (Visual.cs:1477). A
    // rasterization-cache HINT: the rendered pixels are unchanged (WPF BitmapCache
    // trades memory/bandwidth, never output). Carried for 1:1 and CONSUMED (the
    // identity is proven) — no pixel change is the faithful behaviour.
    bool  cacheModeActive = false;
    // VisualXSnappingGuidelines / VisualYSnappingGuidelines -> SetGuidelineCollection
    // (Visual.cs:1622). Device-pixel snapping hints: this node's content fill
    // edges snap to the nearest guideline (crisp AA removal). Empty → inherited.
    std::vector<double> guidelinesX;
    std::vector<double> guidelinesY;
    // VisualEdgeMode/BitmapScalingMode/ClearTypeHint/TextRenderingMode/
    // TextHintingMode -> SetRenderOptions (Visual.cs:1697). EdgeMode::Aliased
    // disables anti-aliasing (coverage thresholded) — the headless-evaluable hint;
    // the bitmap-scaling / ClearType / text-hint modes are the S482/S483/S409_1
    // raster substrate (carried for 1:1, consumed at that step).
    bool  edgeModeAliased    = false;   // EdgeMode::Aliased -> no AA
    bool  bitmapScalingSet   = false; int bitmapScalingMode = 0;
    bool  clearTypeHintSet   = false; int clearTypeHint     = 0;
    bool  textRenderingModeSet = false; int textRenderingMode = 0;
    bool  textHintingModeSet = false; int textHintingMode   = 0;
    // VisualEffect -> CompositionNode.SetEffect (Visual.cs:1438). A node-level
    // effect applied to the FLATTENED sub-tree raster ONCE (not per primitive,
    // and it reaches descendant nodes). DropShadow is modelled as a sharp
    // silhouette shadow of the flattened sub-tree cast BEHIND it (the existing
    // vertical slice); the offscreen Gaussian blur is the S1593/S482/S483 token
    // (effectKind 2 = BlurEffect = passthrough here).
    bool  effectActive = false;
    int   effectKind   = 0;              // 0 none, 1 DropShadow, 2 Blur(passthrough)
    float eDx = 0.0f, eDy = 0.0f;       // drop-shadow offset (logical px)
    float eR = 0.0f, eG = 0.0f, eB = 0.0f, eA = 0.0f; // shadow tint + alpha [0,1]
    std::vector<DrawItem> items;           // this Visual's own content (local alpha, local space)
    std::vector<CompositeNode> children;   // child Visual nodes (nested, on top)
};

// Composites the composition-node tree rooted at `root` onto `out`, faithful to
// the WPF `DUCE.CompositionNode` tree. For each node, bottom-up: its `transform`
// is composed into its sub-tree model (`SetTransform`), its `offset` is a
// parent-space translation applied AFTER the transform (`SetOffset`), its `clip`
// and `scrollClip` become hard region scissors over the flattened sub-tree
// (`SetClip` / `SetScrollableAreaClip`); then its OWN
// `items` (local alpha) are rasterized into a private node layer FIRST (so
// overlapping content blends against itself), each `child` subtree is composited
// ON TOP of that layer (content-behind-children), and finally the node's
// remaining node properties are applied to the whole flattened layer ONCE — the
// `SetEffect` (a DropShadow silhouette cast behind the flattened sub-tree), the
// `SetAlphaMask` (uniform opacity-mask coverage) and the `SetAlpha` (node alpha,
// blended onto the parent). `SetCacheMode` is a raster-cache hint (pixel-identical;
// carried + proven). `SetRenderOptions` (EdgeMode::Aliased) and `SetGuidelineCollection`
// are raster hints that accumulate down the tree and shape the content raster
// (aliased coverage / guideline edge-snapping). A node whose alpha is exactly
// 1.0 AND has no children/mask/effect is emitted DIRECTLY (no layer) with its
// composed model (transform+offset), region scissor (clip+scrollClip) and raster
// hints — identical to `rasterize_items` when those are inert (`Opacity == 1, no
// mask/effect/cache -> direct emit`, plan §5). Because Porter-Duff source-over is
// associative, a node's layer blend at alpha 1.0 is bit-identical to direct
// emission, so the fast path is exact.
//
// A SINGLE-node tree (`{alpha, identity transform, no clip, items, no children}`)
// is bit-identical to `composite_group(items, alpha, out)` — the flat group is
// this tree's leaf case.
VAML_VULKAN_EXPORT void
composite_tree(const CompositeNode& root, CompositeBuffer& out);

} // namespace vaml::vulkan::ui
