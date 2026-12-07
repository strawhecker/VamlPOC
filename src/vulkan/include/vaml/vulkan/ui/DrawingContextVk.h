#pragma once
// DrawingContextVk.h — the concrete vaml::DrawingContext sink (S1591 / D7 rev 8,
// §3a + §8). Records the WPF-faithful draw/record calls an element makes from
// its `UIElement::OnRender(DrawingContext&)` into the S206 `DrawItem` stream.
//
// WPF ground truth: `DrawingContext` (PresentationCore/System/Windows/Media/
// DrawingContext.cs + Media/Generated/DrawingContext.cs) is the ABSTRACT record
// surface; a concrete subclass (VisualDrawingContext / DrawingVisual) turns the
// recorded commands into real render/retained commands. In Vaml that concrete
// subclass is THIS type: every `Draw*` becomes one (or more) `DrawItem`, and the
// `Push*`/`Pop` state stack folds the current group opacity / clip / transform
// into each recorded item — the Vaml realization of the composition node
// (`CompositionNode.SetOpacity/SetClip/SetTransform`), NOT a second authority.
//
// This is a SINGLE-authority sink: it is driven by `UIElement::OnRender` and is
// the concrete type the encoder instantiates. It carries no classifier, no type
// switch, and no RTTI on the draw path (§7 retirement).
//
// SPLIT (ADR-011 held): the abstract `vaml::DrawingContext` lives in core (no
// Vulkan); this concrete sink lives in vaml-vulkan (it produces `DrawItem`s, a
// vaml-vulkan type). vaml-vulkan already links vaml-core PUBLIC, so the edge is
// legitimate (Vulkan->core, never core->Vulkan).
//
// WHAT THE SINK EMITS TODAY (verified against the sink body, NOT the pre-D7
// vertical slice — the earlier "records nothing / draws the AABB" prose here was
// STALE and is corrected): the vertex-exact primitive kinds are the existing S206
// DrawItem kinds {SolidRect, BorderRect, TextGlyph}, and the sink now records
// TRUE shape-tagged items, not axis-aligned boxes:
//   * `DrawEllipse` -> `ellipse_item`      (shape==1, analytic ellipse)
//   * `DrawLine`    -> `line_item`         (shape==2, capsule segment)
//   * `DrawGeometry` of a PathGeometry/Polygon/Polyline/Line -> `flatten_path` +
//     `tessellate_polygon` -> `triangle_item` (shape==3 fills) + `line_item`
//     (shape==2 strokes) — the authored region, never its bounding rect; a
//     GeometryGroup recurses its children.
//   * `DrawText` / `DrawGlyphRun` route through the REAL S400/S409_1 backend
//     (`build_text_glyph_items`) when the injected `RenderResources` supplies an
//     atlas; the headless (no-atlas) path records nothing (the explicit
//     backend-absent case).
//   * `DrawImage` / `DrawVideo` call the injected image/video resolver when
//     present; otherwise they emit a DELIBERATE fallback quad (a recognizable
//     "asset present, not decoded" marker — never a silent blank).
//   * `DrawDrawing` is the ONLY genuine forward token here (the retained-Drawing
//     raster is S482).
// LIVE SHAPE RASTER (corrected — earlier prose here describing the GPU quad path
// as AABB-filling / shape-blind was STALE): the live GPU solid fragment IS shape-
// and clip-region-aware (solid.frag — Stage 1 + item 1.5). `record_draw` folds
// `shape` + the AABB extent/radius (pc.params.x / pc.size) and, for an elliptical
// clip, the centre/radii (pc.uiAndPad / pc.params.w) into the push block, so the
// device rasterizes the true ellipse / rounded-box and masks to the inscribed
// clip ellipse — proven on hardware (vaml-gpu-tests shape + clip cases).
// Curved `Path`s are flattened by ERROR-BOUNDED subdivision at 0.25 px
// (`kFlattenTolerance`, recursive de Casteljau in `flatten_cubic`/`flatten_quad`
// + sagitta-bounded arcs) — the `CBezierFlattener` contract, not fixed faceting.
// Multi-contour fills are tessellated TOGETHER honoring `PathGeometry::fill_rule()`
// (`tessellate_fill`), so an even-odd / nonzero inner contour punches a real HOLE.
// The ONE remaining live-raster residual is bound and named: an ARBITRARY-geometry
// `Clip` (non-rect, non-ellipse path) still reduces to its AABB scissor — the S482b
// vector-raster step (general path-clip stencil). Nothing is silently dropped.

#include <vaml/vulkan/ui/UiScene.h>   // DrawItem, solid_rect, border_rect
#include <vaml/vulkan/ui/UiPipeline.h> // Color4
#include <vaml/vulkan/ui/GroupComposite.h> // S1591 Stage 3.7 — CompositeNode (the per-push group content model)
#include <vaml/vulkan/ui/TextGlyphPlan.h> // TextGlyphRenderMetrics (the real SDF text backend)
#include <vaml/vulkan/quad/TextureAtlas.h> // quad::AtlasLayout (the S202 exact-grid atlas)

#include <vaml/core/DrawingContext.h> // vaml::DrawingContext (the abstract surface)
#include <vaml/core/Brush.h>          // Brush (color payload)
#include <vaml/core/Geometry.h>       // Rect (folded primitive box)
#include <vaml/core/TextLayout.h>     // vaml::TextGlyphMetrics (the core wrap engine metrics)

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#ifndef VAML_VULKAN_EXPORT
#  define VAML_VULKAN_EXPORT
#endif

namespace vaml::vulkan::ui {

// ---------------------------------------------------------------------------
// S1591 / D7 (item E) — the injected RENDER-RESOURCE seam.
//
// WPF's DrawingContext draws real glyphs/images/video because the retained
// drawing system holds the live font/imaging/media backends. VAML's sink is
// device-free by default (headless tests build no atlas), so the concrete
// drawing backend is supplied by the HOST through this seam — the same
// "host-injectable backend" pattern already used for the scheduler seam,
// GlyphTypeface, and MediaBackend. A live render (the viewer) injects the real
// SdfAtlas metrics + the S202 atlas layout so text renders its full multi-glyph
// content; a headless render leaves it null and the sink draws what it can
// without a device (a documented, explicit backend-absent path — never a silent
// type-switch substitute).
// ---------------------------------------------------------------------------

// The text backend: the S202 atlas grid + the two per-codepoint providers the
// S400 seam consumes (the core wrap engine's advance provider, and the S409_1
// real atlas glyph datum {tile/advance/cell}). Both providers read the SAME
// live atlas the shader samples, so the emitted glyph quads sample real tiles.
struct TextRenderResources
{
    quad::AtlasLayout      layout{};        // the S202 exact-grid atlas layout
    vaml::TextGlyphMetrics layoutMetrics;   // per-codepoint advance (wrap engine)
    TextGlyphRenderMetrics glyphMetrics;    // per-codepoint atlas glyph datum (S409_1)
};

// The full injected render-resource bundle. `hasText` gates the text backend;
// image/video resolvers are optional live backends (null => a documented
// fallback quad so a real source/player is never a silent no-draw).
struct RenderResources
{
    bool                hasText = false;
    TextRenderResources text;

    // Given an ImageSource + its logical box, append the image quad(s) to `out`.
    // The default (unset) path emits the S640 fallback glyph for a non-null source.
    std::function<void(vaml::ImageSource* source, const vaml::Rect& box,
                       std::vector<DrawItem>& out)> image;
    // Given a MediaPlayer + its logical box, append the video quad(s) to `out`.
    // The default (unset) path emits a solid media-present quad (the live video
    // raster is the stripped MediaFoundation decode backend).
    std::function<void(vaml::MediaPlayer* player, const vaml::Rect& box,
                       std::vector<DrawItem>& out)> video;
};

// The concrete DrawingContext sink: records Draw* calls into a DrawItem list,
// folding the Push*/Pop state (opacity product + clip + transform) into each
// item. Construct with a target vector (borrowed; appended to) or let it own one
// (then read items()). `Close()` marks the content committed; `dispose()` is the
// teardown (keeps the recorded items).
class VAML_VULKAN_EXPORT DrawingContextVk final : public vaml::DrawingContext
{
public:
    // Borrowed-sink form: appends recorded DrawItems into `out`.
    explicit DrawingContextVk(std::vector<DrawItem>& out) noexcept;

    // Owning form: records into an internal vector; read via items().
    DrawingContextVk() noexcept;

    // S1591 / D7 (item E) — attach the injected render-resource backend. The
    // bundle is BORROWED (it must outlive the record pass). Null = the headless
    // default (no atlas / no image/media backend). Text/Image/Video Draw* calls
    // consult it; see RenderResources above.
    void set_render_resources(const RenderResources* resources) noexcept { resources_ = resources; }

    // --- Draw primitives (WPF DrawingContext surface, §3a) -----------------
    void DrawLine(const vaml::Pen& pen, const vaml::Point& point0,
                  const vaml::Point& point1) override;
    void DrawLine(const vaml::Pen& pen, const vaml::Point& point0,
                  const vaml::Point& point1, vaml::AnimationClock& animationClock) override;

    void DrawRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                       const vaml::Rect& rectangle) override;
    void DrawRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                       const vaml::Rect& rectangle, vaml::AnimationClock& animationClock) override;

    void DrawRoundedRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                              const vaml::Rect& rectangle, double radiusX,
                              double radiusY) override;
    void DrawRoundedRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                              const vaml::Rect& rectangle, double radiusX,
                              double radiusY, vaml::AnimationClock& animationClock) override;

    void DrawEllipse(vaml::Brush* brush, const vaml::Pen& pen, const vaml::Point& center,
                     double radiusX, double radiusY) override;
    void DrawEllipse(vaml::Brush* brush, const vaml::Pen& pen, const vaml::Point& center,
                     double radiusX, double radiusY, vaml::AnimationClock& animationClock) override;

    void DrawGeometry(vaml::Brush* brush, const vaml::Pen& pen,
                      const vaml::Geometry& geometry) override;

    void DrawImage(vaml::ImageSource* imageSource, const vaml::Rect& rectangle) override;
    void DrawImage(vaml::ImageSource* imageSource, const vaml::Rect& rectangle,
                   vaml::AnimationClock& animationClock) override;

    void DrawGlyphRun(vaml::Brush* foregroundBrush, vaml::GlyphRun& glyphRun) override;

    void DrawDrawing(vaml::Drawing& drawing) override;

    void DrawVideo(vaml::MediaPlayer* player, const vaml::Rect& rectangle) override;
    void DrawVideo(vaml::MediaPlayer* player, const vaml::Rect& rectangle,
                   vaml::AnimationClock& animationClock) override;

    // --- Push/Pop state (abstract) -----------------------------------------
    void PushClip(const vaml::Geometry& clipGeometry) override;
    void PushOpacityMask(vaml::Brush* opacityMask) override;
    void PushOpacity(double opacity) override;
    void PushOpacity(double opacity, vaml::AnimationClock& animationClock) override;
    void PushTransform(const vaml::Transform& transform) override;
    void PushGuidelineSet(vaml::GuidelineSet& guidelines) override;
    void PushGuidelineY1(double coordinate) override;
    void PushGuidelineY2(double leadingCoordinate, double offsetToDrift) override;
    void PushEffect(vaml::BitmapEffect* effect, vaml::BitmapEffectInput* effectInput) override;
    void Pop() override;

    // --- Commit / teardown --------------------------------------------------
    void Close() override;
    // WPF IDisposable.Dispose -> DisposeCore (DrawingContext.cs:126). The base
    // `dispose()` (non-virtual) forwards here; this is the concrete teardown.
    void DisposeCore() override;

    // --- Observation -------------------------------------------------------
    // The recorded DrawItem list (owned form). Empty in the borrowed form (the
    // items went into the caller's vector).
    [[nodiscard]] const std::vector<DrawItem>& items() const noexcept { return owned_; }
    // True after Close() (content committed).
    [[nodiscard]] bool closed() const noexcept { return closed_; }
    // The number of items recorded so far (works for both forms).
    [[nodiscard]] std::size_t recorded_count() const noexcept { return sink_->size(); }

    // --- S1591 (Stage 3.7) — the faithful per-push group content model ----------
    // WPF `PushOpacity` does NOT fold its alpha into each primitive — it opens a
    // COMPOSITION GROUP (a nested `DUCE.CompositionNode` whose alpha is applied
    // ONCE to the whole flattened pushed sub-tree, Visual.cs UpdateOpacity ->
    // CompositionNode.SetAlpha). This sink now records that faithfully: the
    // content is a small composition-node TREE where `PushOpacity` opens a real
    // group child (alpha applied once) and plain draws are ordered leaf runs, so
    // content BEFORE / INSIDE / AFTER a push keeps its z-order and the group alpha
    // is never double-darkened on overlap. `content_root()` returns that tree.
    //
    // The flat DrawItem stream (`items()` / the borrowed `out`) carries BASE
    // alpha only — the per-primitive PushOpacity fold is DEMOLISHED (Stage 3.4).
    // This content tree is the faithful opacity model the per-visual composite
    // (build_composition_tree -> composite_tree / S482/S483) consumes; the live
    // window path folds no PushOpacity through the flat stream.
    //
    // `content_root()`: the recorded content as a `CompositeNode`. When no
    // PushOpacity group was opened it degenerates to a single leaf (items, no
    // children, alpha 1) — byte-identical to the flat stream. When groups were
    // used it is `{ alpha 1, children = the ordered runs }`, each PushOpacity
    // run being a node with its own alpha and its OWN ordered children (nesting
    // multiplies naturally at composite time). Call once after Close().
    [[nodiscard]] CompositeNode content_root();
    // True iff a PushOpacity group was opened while recording (i.e. `content_root`
    // carries real groups). When false the flat item stream is the faithful content.
    [[nodiscard]] bool used_opacity_group() const noexcept { return usedOpacityGroup_; }

protected:
    // The WPF public-non-virtual DrawText forwards here (DrawingContext.cs:40).
    void DrawTextInternal(vaml::FormattedText& formattedText, const vaml::Point& origin) override;

private:
    // One group-composition state pushed by Push* / popped by Pop.
    // S1591 (Stage 3.4): the per-primitive opacity fold is DEMOLISHED — the
    // PushOpacity group alpha is carried by the content-node group (see
    // `content_root()` / `GroupContext`), the SOLE opacity authority. The State
    // stack now folds ONLY transform + clip into each item.
    struct State
    {
        vaml::Matrix2D transform{};              // composed model transform (identity default)
        bool          hasClip = false;           // a clip rect is active
        vaml::Rect    clip{};                    // the clip rect (AABB) in logical px
        // S1591 (item 1.5) — the Clip REGION shape inside the AABB (WPF `Clip` is
        // a Geometry, not its bounding rect). 0 = Rect (the AABB itself); 1 =
        // Ellipse inscribed in the AABB (center (clipG0,clipG1), radii
        // (clipG2,clipG3), logical px). Set by PushClip from the authored geometry
        // (RTTI-free geometry_kind()); folded into each item's clipShape/clipG*.
        int           clipShape = 0;
        float         clipG0 = 0.0f, clipG1 = 0.0f, clipG2 = 0.0f, clipG3 = 0.0f;
        // S1591 (Stage 2.1) — active device-pixel snapping guidelines pushed by
        // PushGuidelineSet / PushGuidelineY1 / PushGuidelineY2 (WPF
        // `CSnappingFrame` / `CGuidelineCollection`). They accumulate down the
        // push stack (an inner push inherits the enclosing guidelines) and revert
        // on Pop, exactly like WPF's snapping-frame stack. Coordinates are in the
        // recording (local logical) space with a deterministic scale==1 device
        // mapping (the headless CPU contract); a live DPI scale composes into the
        // mvp. Each recorded primitive's edges snap to the NEAREST guideline's
        // whole-pixel offset (`CSnappingFrame::SnapCoordinate`,
        // guidelinecollection.cpp) so the guideline lands on a pixel boundary and
        // nearby geometry shifts with it — crisp edges, stable text baselines.
        std::vector<double> guideX;
        std::vector<double> guideY;
        // S1591 (Stage 2) — TRUE only on the State frame pushed by a
        // group-opening Push (PushOpacity / PushOpacityMask). Pop() closes the
        // content group IFF the frame it pops is a group opener; a
        // PushTransform/PushClip/PushGuideline*/PushEffect frame carries
        // `opensGroup == false`, so its Pop() never seals an enclosing opacity/
        // mask group (the WPF Push*/Pop pairing: only opacity/mask open a
        // composition group). Cleared on every copied push frame.
        bool          opensGroup = false;
    };

    // Folds the current state into `item` and appends it to the sink.
    void push_item(DrawItem item);

    // S1591 (item D) — the real text backend. Runs the S400 wrap engine + the
    // S409_1 per-glyph atlas quad emitter through the injected RenderResources
    // and records one text_glyph DrawItem per placed glyph. The block top-left
    // is `origin` (the element's arranged ink origin); the S400 layout places
    // glyphs at (origin.x + gp.x, origin.y + gp.y). A no-backend (headless)
    // sink records nothing (WPF likewise cannot draw glyphs without a device
    // font — the explicit backend-absent path). Never a type-switch substitute.
    void emit_text_run(const std::string& text, double emSize,
                       const vaml::Point& origin, const vaml::Color& color);

    [[nodiscard]] const State& state() const noexcept { return stack_.back(); }

    // S1591 (Stage 3.7) — per-push group content recording. The node's OWN content
    // is a composition-node tree: `PushOpacity` opens a real group child whose
    // alpha is applied ONCE at composite time; plain draws accumulate into the
    // current leaf run (alpha 1). Each context holds its in-progress leaf run and
    // its already-sealed ordered children (runs). `flush_leaf` seals the current
    // run as an alpha-1 leaf child of the current context; `Pop` seals the finished
    // group and appends it as a run of its parent, preserving z-order.
    struct GroupContext
    {
        // `node` carries the group NODE PROPERTY this Push opened: a PushOpacity
        // group's alpha (CompositionNode.SetAlpha) and/or a PushOpacityMask
        // group's alpha mask (SetAlphaMask, uniform SolidColorBrush coverage) —
        // both applied ONCE to the whole flattened run by composite_tree. Sealed
        // leaf runs accumulate in `current` and are moved into `node.children`.
        CompositeNode         node;
        std::vector<DrawItem> current;   // the in-progress leaf run (alpha 1, no push fold)
        bool                  isRoot = false;
    };
    void flush_leaf();
    std::vector<GroupContext> groupStack_;  // >=1 entry (the root content context)
    // True iff a PushOpacity group was opened (the public `used_opacity_group`
    // predicate; there is a real alpha group in the tree).
    bool usedOpacityGroup_ = false;
    // True iff ANY content group (opacity OR opacity-mask) was opened. Governs
    // the `content_root()` single-leaf collapse: non-group content collapses to
    // a flat leaf (byte-identical fast path), grouped content keeps its tree.
    bool usedContentGroup_ = false;

    std::vector<DrawItem>  owned_;    // used when the owning ctor is chosen
    std::vector<DrawItem>* sink_ = nullptr; // the append target (owned_ or borrowed)
    std::vector<State>     stack_;    // the Push*/Pop state stack (>=1 entry)
    const RenderResources* resources_ = nullptr; // S1591 (item E) injected backend (borrowed)
    bool                   closed_ = false;
};

// The render driver seam (§2): runs the WPF render cycle
// (`if IsRenderable() { RenderOpen(); OnRender(dc); Close(); RenderingInvalidated
// = false; }`) for one element through a DrawingContextVk and returns the items
// it recorded. The `is_renderable()` gate is applied HERE (a NeverMeasured /
// NeverArranged / Collapsed / invalid-measure-or-arrange element records
// nothing — Hidden still renders). Provided as a free helper so a headless test
// (and the encoder) can drive an element without a live render target. A
// no-op-virtual base element records nothing.
//
// `resources` (S1591 item E) is the optional injected render backend the sink
// consults for text/image/video. A null bundle is the headless default (text
// draws only where a device-free metric is enough — see the sink); a live host
// injects the real atlas + image/media backends.
VAML_VULKAN_EXPORT void
render_element_to_items(vaml::UIElement& element, std::vector<DrawItem>& out,
                        const RenderResources* resources = nullptr,
                        CompositeNode* contentOut = nullptr);

} // namespace vaml::vulkan::ui
