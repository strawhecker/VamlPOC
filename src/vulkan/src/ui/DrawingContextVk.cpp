// DrawingContextVk.cpp — the concrete vaml::DrawingContext sink (S1591 / D7 §3a
// + §8). See DrawingContextVk.h for the design + the recorded forward bindings.
//
// Each Draw* call records one (or two, for a fill + stroke) S206 `DrawItem`s; the
// Push*/Pop state stack folds the current group opacity / clip / model transform
// into every recorded item (the Vaml realization of the composition node
// SetOpacity/SetClip/SetTransform properties — the §3b / §5 group composition).
//
// ADR-011 held: this TU lives in vaml-vulkan, consumes core types (Brush/Geometry/
// Transform) and produces vaml-vulkan `DrawItem`s. No core type here reaches a
// Vulkan type.

#include <vaml/vulkan/ui/DrawingContextVk.h>

#include <vaml/core/UIElement.h>      // vaml::UIElement::RenderContent (the render driver seam)
#include <vaml/core/VectorDrawing.h>  // vaml::Geometry::bounds() (DrawGeometry/PushClip)
#include <vaml/core/Transform.h>      // vaml::multiply (transform stack fold)
#include <vaml/core/FormattedText.h>  // vaml::FormattedText (DrawText/DrawTextInternal)
#include <vaml/core/GlyphRun.h>       // vaml::GlyphRun (DrawGlyphRun)
#include <vaml/core/ImageSource.h>    // vaml::ImageSource (DrawImage)
#include <vaml/core/MediaPlayer.h>    // vaml::MediaPlayer (DrawVideo)
#include <vaml/core/TextLayout.h>     // vaml::text_layout_plan (the S400 wrap engine)
#include <vaml/core/Brush.h>          // vaml::Brush::color() (the resolved text tint)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>

namespace vaml::vulkan::ui {
namespace {

// Converts an 8-bit core Color (0..255 RGBA) to the S206 straight-alpha Color4
// (0..1 floats). The palette is stored non-premultiplied, matching the sink's
// straight-alpha DrawItem contract.
[[nodiscard]] Color4 to_color4(const vaml::Color& c) noexcept
{
    return Color4{ static_cast<float>(c.r) / 255.0f,
                   static_cast<float>(c.g) / 255.0f,
                   static_cast<float>(c.b) / 255.0f,
                   static_cast<float>(c.a) / 255.0f };
}

} // namespace

DrawingContextVk::DrawingContextVk(std::vector<DrawItem>& out) noexcept
    : sink_(&out)
{
    stack_.emplace_back();   // the base composition state (identity, opacity 1)
}

DrawingContextVk::DrawingContextVk() noexcept
    : sink_(&owned_)
{
    stack_.emplace_back();
}

void DrawingContextVk::push_item(DrawItem item)
{
    const State& s = state();
    // Group opacity folds into the item alpha (the composition-node group alpha).
    item.a *= static_cast<float>(s.opacity);
    // The accumulated model transform (composition-node SetTransform). An
    // identity transform is the DrawItem default — leaving it untouched keeps the
    // S206 identity fast path for the common no-PushTransform case.
    if (!is_transform_identity(s.transform))
    {
        item.model = s.transform;
    }
    // The active clip (composition-node SetClip), logical px.
    if (s.hasClip)
    {
        item.clipActive = true;
        item.clipX = s.clip.x;
        item.clipY = s.clip.y;
        item.clipW = s.clip.width;
        item.clipH = s.clip.height;
    }
    sink_->push_back(item);
}

// --- Draw primitives --------------------------------------------------------

void DrawingContextVk::DrawRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                                     const vaml::Rect& rectangle)
{
    // The WPF fill/stroke split: the fill is one solid rect; a non-null pen brush
    // is one border rect (the S206 BorderRect pipeline).
    if (brush != nullptr)
    {
        push_item(solid_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                             to_color4(brush->color())));
    }
    if (pen.brush() != nullptr && pen.thickness() > 0.0)
    {
        const float minDim = std::min(rectangle.width, rectangle.height);
        const float t01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(pen.thickness()) / minDim, 0.0f, 1.0f)
            : 0.0f;
        push_item(border_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                              to_color4(pen.brush()->color()), t01, 0.0f, 0.0f));
    }
}

void DrawingContextVk::DrawRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                                     const vaml::Rect& rectangle, vaml::AnimationClock&)
{
    DrawRectangle(brush, pen, rectangle);
}

void DrawingContextVk::DrawRoundedRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                                            const vaml::Rect& rectangle, double radiusX,
                                            double radiusY)
{
    if (brush != nullptr)
    {
        push_item(solid_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                             to_color4(brush->color())));
    }
    if (pen.brush() != nullptr && pen.thickness() > 0.0)
    {
        const float minDim = std::min(rectangle.width, rectangle.height);
        const float t01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(pen.thickness()) / minDim, 0.0f, 1.0f)
            : 0.0f;
        const float r01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(std::max(radiusX, radiusY)) / (minDim * 0.5f),
                         0.0f, 1.0f)
            : 0.0f;
        push_item(border_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                              to_color4(pen.brush()->color()), t01, r01, 0.0f));
    }
}

void DrawingContextVk::DrawRoundedRectangle(vaml::Brush* brush, const vaml::Pen& pen,
                                            const vaml::Rect& rectangle, double radiusX,
                                            double radiusY, vaml::AnimationClock&)
{
    DrawRoundedRectangle(brush, pen, rectangle, radiusX, radiusY);
}

void DrawingContextVk::DrawEllipse(vaml::Brush* brush, const vaml::Pen& pen,
                                   const vaml::Point& center, double radiusX, double radiusY)
{
    // The axis-aligned bounding box of the ellipse. The S206 primitive family has
    // no curve kind; the honest vertical-slice default rasterizes the box (the
    // pre-D7 classifier's Solid mapping). The REAL ellipse raster is S483.
    const float x = center.x - static_cast<float>(radiusX);
    const float y = center.y - static_cast<float>(radiusY);
    const float w = static_cast<float>(radiusX) * 2.0f;
    const float h = static_cast<float>(radiusY) * 2.0f;
    if (brush != nullptr)
    {
        // S1591 (item D): a TRUE ellipse fill (the reference compositor rasters the
        // ellipse; the GPU quad path keeps the AABB — S482 fallback).
        push_item(ellipse_item(center.x, center.y, static_cast<float>(radiusX),
                               static_cast<float>(radiusY), to_color4(brush->color())));
    }
    if (pen.brush() != nullptr && pen.thickness() > 0.0)
    {
        const float minDim = std::min(w, h);
        const float t01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(pen.thickness()) / minDim, 0.0f, 1.0f)
            : 0.0f;
        push_item(border_rect(x, y, w, h, to_color4(pen.brush()->color()), t01, 0.5f, 0.0f));
    }
}

void DrawingContextVk::DrawEllipse(vaml::Brush* brush, const vaml::Pen& pen,
                                   const vaml::Point& center, double radiusX, double radiusY,
                                   vaml::AnimationClock&)
{
    DrawEllipse(brush, pen, center, radiusX, radiusY);
}

void DrawingContextVk::DrawGeometry(vaml::Brush* brush, const vaml::Pen& pen,
                                    const vaml::Geometry& geometry)
{
    // The geometry's axis-aligned local bounds (the AABB fallback for a general
    // path/curve — the REAL path/arc raster is S482).
    const vaml::Rect b = geometry.bounds();

    // S1591 (item D) — an ELLIPSE geometry rasterizes a TRUE ellipse, not its
    // bounding box. Gate 4 (no RTTI on the render path): dispatch on the stable
    // virtual `geometry_kind()` name (the effect_name() pattern), guarded by the
    // exact-name check before the static down-cast. A general PathGeometry /
    // Polygon / Polyline / arc keeps the AABB (the documented S482 token — the
    // authored bounds still draw, never silently dropped).
    const bool isEllipse = std::strcmp(geometry.geometry_kind(), "EllipseGeometry") == 0;

    if (brush != nullptr)
    {
        if (isEllipse)
        {
            const auto& eg = static_cast<const vaml::EllipseGeometry&>(geometry);
            const vaml::Point c = eg.center();
            push_item(ellipse_item(c.x, c.y,
                                   static_cast<float>(eg.radius_x()),
                                   static_cast<float>(eg.radius_y()),
                                   to_color4(brush->color())));
        }
        else
        {
            push_item(solid_rect(b.x, b.y, b.width, b.height, to_color4(brush->color())));
        }
    }
    if (pen.brush() != nullptr && pen.thickness() > 0.0)
    {
        const float minDim = std::min(b.width, b.height);
        const float t01 = (minDim > 0.0f)
            ? std::clamp(static_cast<float>(pen.thickness()) / minDim, 0.0f, 1.0f)
            : 0.0f;
        push_item(border_rect(b.x, b.y, b.width, b.height,
                              to_color4(pen.brush()->color()), t01, 0.0f, 0.0f));
    }
}

void DrawingContextVk::DrawLine(const vaml::Pen& pen, const vaml::Point& point0,
                                const vaml::Point& point1)
{
    // A line rasterizes to a thin solid/border rect along its bounding box (the
    // pre-D7 Line classifier mapping; a zero-length line is degenerate and the
    // caller's ui_item_degenerate skip drops it). The REAL stroke raster is S482.
    if (pen.brush() == nullptr || pen.thickness() <= 0.0)
    {
        return;
    }
    const float half = static_cast<float>(pen.thickness()) * 0.5f;
    const float minx = std::min(point0.x, point1.x) - half;
    const float miny = std::min(point0.y, point1.y) - half;
    const float maxx = std::max(point0.x, point1.x) + half;
    const float maxy = std::max(point0.y, point1.y) + half;
    const float w = std::max(maxx - minx, static_cast<float>(pen.thickness()));
    const float h = std::max(maxy - miny, static_cast<float>(pen.thickness()));
    push_item(solid_rect(minx, miny, w, h, to_color4(pen.brush()->color())));
}

void DrawingContextVk::DrawLine(const vaml::Pen& pen, const vaml::Point& point0,
                                const vaml::Point& point1, vaml::AnimationClock&)
{
    DrawLine(pen, point0, point1);
}

// --- Real backends (S1591 item D): text via S400/S409_1, image/video via the
// injected resolver (S640 image-atlas / live media) with a documented fallback.

void DrawingContextVk::emit_text_run(const std::string& text, double emSize,
                                     const vaml::Point& origin, const vaml::Color& color)
{
    // The text backend is the S202/S400/S409_1 path the render seam supplies.
    // Without it (headless: no atlas, no device font) there is no glyph tile to
    // sample — record nothing (the explicit backend-absent path; the LIVE host
    // always injects `resources_->hasText`).
    if (text.empty() || emSize <= 0.0 || resources_ == nullptr || !resources_->hasText)
    {
        return;
    }
    const TextRenderResources& tr = resources_->text;
    if (!quad::atlas_layout_valid(tr.layout) || !tr.layoutMetrics || !tr.glyphMetrics)
    {
        return;
    }

    const float fontSize = static_cast<float>(emSize);
    const vaml::TextLayoutPlan plan = vaml::text_layout_plan(
        text, fontSize, std::numeric_limits<float>::infinity(), tr.layoutMetrics);

    std::vector<DrawItem> glyphs;
    (void)build_text_glyph_items(plan, static_cast<float>(origin.y), tr.layout,
                                 tr.glyphMetrics, color, glyphs);

    // build_text_glyph_items places glyphs at the block-relative (gp.x, baseY+gp.y);
    // shift x by the element's ink origin, then fold the group state via push_item.
    for (DrawItem& g : glyphs)
    {
        g.x += static_cast<float>(origin.x);
        push_item(g);
    }
}

void DrawingContextVk::DrawTextInternal(vaml::FormattedText& formattedText, const vaml::Point& origin)
{
    // The WPF public-non-virtual DrawText forwards here (DrawingContext.cs:40).
    // The tint is the run's Foreground brush (null => the default opaque black).
    vaml::Color fg{ 0, 0, 0, 255 };
    if (const auto& brush = formattedText.foreground_brush())
    {
        fg = brush->color();
    }
    emit_text_run(formattedText.Text(), formattedText.font_size(), origin, fg);
}

void DrawingContextVk::DrawGlyphRun(vaml::Brush* foregroundBrush, vaml::GlyphRun& glyphRun)
{
    // WPF DrawGlyphRun: a pre-shaped run. Reconstruct its codepoint stream and
    // route through the same S400/S409_1 backend at the run's baseline origin.
    vaml::Color fg{ 0, 0, 0, 255 };
    if (foregroundBrush != nullptr)
    {
        fg = foregroundBrush->color();
    }
    const auto& chars = glyphRun.characters();
    const std::string text(chars.begin(), chars.end());
    emit_text_run(text, glyphRun.font_rendering_em_size(), glyphRun.baseline_origin(), fg);
}

void DrawingContextVk::DrawImage(vaml::ImageSource* imageSource, const vaml::Rect& rectangle)
{
    // WPF Image.OnRender only calls this with a real Source. Without a source
    // there is nothing to draw (Image.cs:246 `if (imageSource == null) return;`).
    if (imageSource == nullptr)
    {
        return;
    }
    if (resources_ != nullptr && resources_->image)
    {
        // The live backend resolves the source's atlas asset into real quad(s).
        std::vector<DrawItem> quads;
        resources_->image(imageSource, rectangle, quads);
        for (DrawItem& q : quads)
        {
            push_item(q);
        }
        return;
    }
    // No image backend: emit the DELIBERATE fallback glyph (a recognizable
    // "asset present, not decoded" marker — NEVER a silent blank, NEVER a crash;
    // the S640 fallback discipline). Real atlas sampling is the injected backend.
    push_item(solid_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                         Color4{ 0.80f, 0.80f, 0.80f, 0.55f }));
}

void DrawingContextVk::DrawImage(vaml::ImageSource* imageSource, const vaml::Rect& rectangle,
                                 vaml::AnimationClock&)
{
    DrawImage(imageSource, rectangle);
}

void DrawingContextVk::DrawDrawing(vaml::Drawing&)
{
    // The retained-Drawing raster is S482; recorded forward token.
}

void DrawingContextVk::DrawVideo(vaml::MediaPlayer* player, const vaml::Rect& rectangle)
{
    // WPF MediaElement.OnRender only calls this with a live player. Without one
    // there is nothing to draw (MediaElement.cs:726 `if (_helper.Player == null)
    // return;`).
    if (player == nullptr)
    {
        return;
    }
    if (resources_ != nullptr && resources_->video)
    {
        // The live backend supplies the decoded video frame quad(s).
        std::vector<DrawItem> quads;
        resources_->video(player, rectangle, quads);
        for (DrawItem& q : quads)
        {
            push_item(q);
        }
        return;
    }
    // No decode backend (MediaFoundation is the stripped mechanism): emit a solid
    // media-present quad at the element box so the video region is VISIBLE (never
    // a silent blank). The real frame raster is the injected live backend.
    push_item(solid_rect(rectangle.x, rectangle.y, rectangle.width, rectangle.height,
                         Color4{ 0.0f, 0.0f, 0.0f, 1.0f }));
}

void DrawingContextVk::DrawVideo(vaml::MediaPlayer* player, const vaml::Rect& rectangle,
                                 vaml::AnimationClock&)
{
    DrawVideo(player, rectangle);
}

// --- Push/Pop state ---------------------------------------------------------

void DrawingContextVk::PushClip(const vaml::Geometry& clipGeometry)
{
    State next = state();
    next.hasClip = true;
    next.clip = clipGeometry.bounds();
    stack_.push_back(next);
}

void DrawingContextVk::PushOpacityMask(vaml::Brush*)
{
    // A mask needs the offscreen mask substrate (S482 group compositing); the
    // state is pushed so the pairing Pop() stays balanced, but no mask is applied
    // to the recorded items yet. Recorded forward token.
    stack_.push_back(state());
}

void DrawingContextVk::PushOpacity(double opacity)
{
    State next = state();
    next.opacity *= opacity;
    stack_.push_back(next);
}

void DrawingContextVk::PushOpacity(double opacity, vaml::AnimationClock&)
{
    PushOpacity(opacity);
}

void DrawingContextVk::PushTransform(const vaml::Transform& transform)
{
    State next = state();
    // The pushed transform composes INNER of the accumulated model (the pushed
    // transform applies first to the geometry, then the parent transform) — the
    // WPF composition-node nesting order.
    next.transform = multiply(state().transform, transform.matrix());
    stack_.push_back(next);
}

void DrawingContextVk::PushGuidelineSet(vaml::GuidelineSet&)
{
    stack_.push_back(state());   // pixel-snapping guidelines are a raster hint
}

void DrawingContextVk::PushGuidelineY1(double)
{
    stack_.push_back(state());
}

void DrawingContextVk::PushGuidelineY2(double, double)
{
    stack_.push_back(state());
}

void DrawingContextVk::PushEffect(vaml::BitmapEffect*, vaml::BitmapEffectInput*)
{
    // The legacy BitmapEffect substrate mirrors PushOpacityMask; balanced push.
    stack_.push_back(state());
}

void DrawingContextVk::Pop()
{
    if (stack_.size() > 1)
    {
        stack_.pop_back();
    }
}

void DrawingContextVk::Close()
{
    closed_ = true;
}

void DrawingContextVk::dispose()
{
    // The recorded items are kept (the caller reads them); only the transient
    // state stack is released. WPF Dispose tears down the recording surface.
    stack_.clear();
    stack_.emplace_back();
}

// --- The render driver seam (§2) -------------------------------------------

void render_element_to_items(vaml::UIElement& element, std::vector<DrawItem>& out,
                             const RenderResources* resources)
{
    // The WPF render cycle (UIElement.Arrange, UIElement.cs:915-940):
    //
    //   if ((sizeChanged || RenderingInvalidated || firstArrange) && IsRenderable())
    //   {
    //       DrawingContext dc = RenderOpen();
    //       try { OnRender(dc); }
    //       finally { dc.Close(); RenderingInvalidated = false; }
    //   }
    //
    // Vaml rebuilds the DrawItem stream from scratch on every encode (a
    // stateless retained-model), so the `(sizeChanged || RenderingInvalidated ||
    // firstArrange)` retained-content freshness gate collapses to "record the
    // content of every RENDERABLE element". That is the correct equivalent: a
    // renderable element always yields its faithful OnRender output; the content
    // would only be reused verbatim by WPF's retained cache, producing an
    // identical DrawItem stream.
    //
    // The IsRenderable() gate is preserved EXACTLY (UIElement.cs:189-205 via
    // UIElement::is_renderable): false for NeverMeasured/NeverArranged, for a
    // Collapsed element (CoreFlags.IsCollapsed — Hidden is NOT collapsed and
    // therefore still renders), or for an invalid measure/arrange. A pruned
    // element records nothing (its content never runs).
    if (!element.is_renderable())
    {
        return;
    }

    DrawingContextVk dc(out);   // RenderOpen(): the concrete record surface
    dc.set_render_resources(resources); // S1591 (item E) injected backend (borrowed)
    element.RenderContent(dc);  // OnRender(dc): the subclass content body
    dc.Close();                 // commit the recorded content
    element.clear_rendering_invalidated(); // RenderingInvalidated = false
}

} // namespace vaml::vulkan::ui
