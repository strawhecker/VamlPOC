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
// FORWARD BINDINGS (recorded, not silent): the vertex-exact primitive kinds are
// the existing S206 DrawItem kinds {SolidRect, BorderRect, TextGlyph}. A curved
// outline (Ellipse) or an authored Geometry rasterizes to its axis-aligned
// bounding rect here — the honest vertical-slice default matching the pre-D7
// classifier's Solid/Border mapping; the REAL curve/geometry raster is S482/
// S483 (real geometry/image/ellipse raster in the Vulkan sink) and the REAL
// multi-glyph path is S409_1. `DrawImage`/`DrawVideo`/`DrawText`/`DrawGlyphRun`/
// `DrawDrawing` record nothing here — their raster backends are those named
// steps. Nothing is silently dropped: each is a bound forward token.

#include <vaml/vulkan/ui/UiScene.h>   // DrawItem, solid_rect, border_rect
#include <vaml/vulkan/ui/UiPipeline.h> // Color4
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
    void dispose() override;

    // --- Observation -------------------------------------------------------
    // The recorded DrawItem list (owned form). Empty in the borrowed form (the
    // items went into the caller's vector).
    [[nodiscard]] const std::vector<DrawItem>& items() const noexcept { return owned_; }
    // True after Close() (content committed).
    [[nodiscard]] bool closed() const noexcept { return closed_; }
    // The number of items recorded so far (works for both forms).
    [[nodiscard]] std::size_t recorded_count() const noexcept { return sink_->size(); }

protected:
    // The WPF public-non-virtual DrawText forwards here (DrawingContext.cs:40).
    void DrawTextInternal(vaml::FormattedText& formattedText, const vaml::Point& origin) override;

private:
    // One group-composition state pushed by Push* / popped by Pop.
    struct State
    {
        double        opacity = 1.0;             // group alpha product
        vaml::Matrix2D transform{};              // composed model transform (identity default)
        bool          hasClip = false;           // a clip rect is active
        vaml::Rect    clip{};                    // the clip rect in logical px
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
                        const RenderResources* resources = nullptr);

} // namespace vaml::vulkan::ui
