#pragma once
// DrawingContext.h — vaml::DrawingContext, the WPF-faithful retained-draw record
// surface (S1591 / D7). Faithful 1:1 with
//   PresentationCore/System/Windows/Media/DrawingContext.cs
//   PresentationCore/System/Windows/Media/Generated/DrawingContext.cs
//
// WPF `DrawingContext` is an ABSTRACT class: `element.OnRender(DrawingContext dc)`
// records draw commands into it; a concrete subclass (the renderer's
// DrawingVisual/VisualDrawingContext) turns them into the real retained/render
// commands. This is the SINGLE authority for "how an element paints itself" —
// there is NO classifier seam. The Vaml concrete implementation lives in
// vaml-vulkan (DrawingContextVk), which records these calls into the S206
// DrawItem stream; the abstract surface here is core-only (ADR-011: no vulkan
// type leaks into core).
//
// THREADING STRIPPED (translation contract): no Dispatcher / DispatcherObject
// affinity storage on this record surface — the affinity ASSERTION is enforced
// by the caller (UIElement render pass), not re-modeled here.
//
// The draw/record methods mirror WPF EXACTLY (names, parameter order, overload
// set incl. the +AnimationClock overloads). WPF's `DrawText(FormattedText, Point)`
// is a PUBLIC NON-VIRTUAL that forwards to the abstract `DrawTextInternal`
// (DrawingContext.cs:40) — modelled identically.

#include "vaml/core/Brush.h"       // Brush (paint payload), Color
#include "vaml/core/ElementTypes.h" // Stretch / PenLineCap / PenLineJoin (WPF media enums)
#include "vaml/core/Geometry.h"    // Point, Rect, Size
#include "vaml/core/Transform.h"   // Transform (PushTransform), Matrix2D
#include "vaml/core/export.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace vaml {

// ---------------------------------------------------------------------------
// Core-native value types the DrawingContext surface references.
//
// These are the WPF types each draw/record method consumes. The complex ones
// (GlyphRun, FormattedText, Drawing, MediaPlayer, ImageSource, BitmapEffect,
// BitmapEffectInput, AnimationClock, CacheMode) are translated by their OWN
// named steps; here they are declared so the DrawingContext method SIGNATURES
// are exact (the methods exist now; the backends/raster land at their steps —
// S482/S483 raster, S409_1 text, S1593 effect-kind, animation sprint). Per the
// NO-GAP contract each forward-declared type is a recorded forward binding, not
// a silent stub — the type is real and named, its full member translation is a
// scheduled step.
// ---------------------------------------------------------------------------

class GlyphRun;          // Media/GlyphRun.cs        — text run (S409_1 real path)
class FormattedText;     // Media/FormattedText.cs   — formatted text (S409_1)
class Drawing;           // Media/Drawing.cs         — retained drawing (S482)
class MediaPlayer;       // Media/MediaPlayer.cs     — video source (S483)
class ImageSource;       // Media/ImageSource.cs     — image source (S483)
class BitmapEffect;      // Media/Effects/BitmapEffect.cs        [Obsolete]
class BitmapEffectInput; // Media/Effects/BitmapEffectInput.cs   [Obsolete]
class AnimationClock;    // Animation/AnimationClock.cs          (animation sprint)
class CacheMode;         // Media/CacheMode.cs        — Visual.CacheMode payload
class GuidelineSet;      // Media/GuidelineSet.cs     — snapping guidelines

// WPF `Vector` (System.Windows.Vector.cs): a 2D displacement. Pure value type.
struct Vector
{
    double x = 0.0;
    double y = 0.0;

    [[nodiscard]] constexpr bool operator==(const Vector&) const noexcept = default;
};

// WPF `DoubleCollection` (Media/DoubleCollection.cs): an ordered collection of
// doubles (snapping guidelines, dash arrays). A minimal real value wrapper; the
// full Freezable collection surface is extended at its own step.
class VAML_CORE_EXPORT DoubleCollection
{
public:
    DoubleCollection() = default;
    explicit DoubleCollection(std::vector<double> values) : values_(std::move(values)) {}

    void add(double value) { values_.push_back(value); }
    void clear() noexcept { values_.clear(); }
    [[nodiscard]] std::size_t count() const noexcept { return values_.size(); }
    [[nodiscard]] const std::vector<double>& values() const noexcept { return values_; }

private:
    std::vector<double> values_;
};

// WPF `Pen` (Media/Pen.cs): a stroke description = Brush + Thickness + line
// caps/joins/miter limit + DashStyle. The central stroke parameter of every
// Draw* method. Every cosmetic member of the WPF Pen is carried here so
// `Shape.GetPen` (Shape.cs:468-508) assigns them 1:1 — the rasterisation of
// caps/joins/dashes is the S1544 stroke-cosmetic emitter (the Pen contract is
// complete; nothing is silently dropped).
class VAML_CORE_EXPORT Pen
{
public:
    Pen() = default;
    Pen(std::shared_ptr<Brush> brush, double thickness)
        : brush_(std::move(brush)), thickness_(thickness) {}

    [[nodiscard]] std::shared_ptr<Brush> brush() const noexcept { return brush_; }
    void set_brush(std::shared_ptr<Brush> brush) { brush_ = std::move(brush); }

    [[nodiscard]] double thickness() const noexcept { return thickness_; }
    void set_thickness(double thickness) noexcept { thickness_ = thickness; }

    // WPF Pen.StartLineCap / EndLineCap / DashCap / LineJoin / MiterLimit
    // (Media/Pen.cs; the enum ordinals are Media\Generated\Pen*Cap/Join.cs).
    [[nodiscard]] PenLineCap start_line_cap() const noexcept { return startLineCap_; }
    void set_start_line_cap(PenLineCap v) noexcept { startLineCap_ = v; }
    [[nodiscard]] PenLineCap end_line_cap() const noexcept { return endLineCap_; }
    void set_end_line_cap(PenLineCap v) noexcept { endLineCap_ = v; }
    [[nodiscard]] PenLineCap dash_cap() const noexcept { return dashCap_; }
    void set_dash_cap(PenLineCap v) noexcept { dashCap_ = v; }
    [[nodiscard]] PenLineJoin line_join() const noexcept { return lineJoin_; }
    void set_line_join(PenLineJoin v) noexcept { lineJoin_ = v; }
    [[nodiscard]] double miter_limit() const noexcept { return miterLimit_; }
    void set_miter_limit(double v) noexcept { miterLimit_ = v; }

    // WPF `Pen.DashStyle` (Media/DashStyle.cs) = DashStyle.Dashes (a double
    // collection of dash/gap lengths in multiples of the thickness) + Offset.
    [[nodiscard]] const std::vector<double>& dash_array() const noexcept { return dashArray_; }
    void set_dash_array(std::vector<double> v) { dashArray_ = std::move(v); }
    [[nodiscard]] double dash_offset() const noexcept { return dashOffset_; }
    void set_dash_offset(double v) noexcept { dashOffset_ = v; }

private:
    std::shared_ptr<Brush> brush_;
    double thickness_ = 1.0;
    PenLineCap startLineCap_ = PenLineCap::Flat;
    PenLineCap endLineCap_   = PenLineCap::Flat;
    PenLineCap dashCap_      = PenLineCap::Flat;
    PenLineJoin lineJoin_    = PenLineJoin::Miter;
    double miterLimit_ = 10.0;
    std::vector<double> dashArray_;
    double dashOffset_ = 0.0;
};

// WPF `GuidelineSet` (Media/GuidelineSet.cs): the pixel-snapping guideline
// coordinate sets consumed by PushGuidelineSet. Minimal real value wrapper.
class VAML_CORE_EXPORT GuidelineSet
{
public:
    GuidelineSet() = default;

    [[nodiscard]] const std::vector<double>& guidelines_x() const noexcept { return guidelinesX_; }
    [[nodiscard]] const std::vector<double>& guidelines_y() const noexcept { return guidelinesY_; }
    void set_guidelines_x(std::vector<double> v) { guidelinesX_ = std::move(v); }
    void set_guidelines_y(std::vector<double> v) { guidelinesY_ = std::move(v); }

private:
    std::vector<double> guidelinesX_;
    std::vector<double> guidelinesY_;
};

// WPF `EdgeMode` (Media/EdgeMode.cs) — enum, exact ordinals.
enum class EdgeMode
{
    Unspecified = 0,
    Aliased     = 1,
};

// WPF `BitmapScalingMode` (Media/BitmapScalingMode.cs) — enum, exact ordinals.
enum class BitmapScalingMode
{
    Unspecified    = 0,
    LowQuality     = 1,
    HighQuality    = 2,
    Linear         = 3,
    Fant           = 4,
    NearestNeighbor = 5,
};

// WPF `ClearTypeHint` (Media/ClearTypeHint.cs) — enum, exact ordinals.
enum class ClearTypeHint
{
    Auto    = 0,
    Enabled = 1,
};

// WPF `TextRenderingMode` (Media/TextRenderingMode.cs) — enum, exact ordinals.
enum class TextRenderingMode
{
    Auto              = 0,
    Aliased           = 1,
    GdiClassic        = 2,
    GdiNatural        = 3,
    Natural           = 4,
    NaturalSymmetric  = 5,
    Outline           = 6,
};

// WPF `TextHintingMode` (Media/TextHintingMode.cs) — enum, exact ordinals.
enum class TextHintingMode
{
    Auto     = 0,
    Fixed    = 1,
    Animated = 2,
};

// ---------------------------------------------------------------------------
// DrawingContext — the abstract retained-draw record surface (WPF-faithful).
//
// Every method mirrors the WPF DrawingContext signature. The +AnimationClock
// overloads exist as REAL overloads (the animation clock binds at the animation
// sprint); the non-clock overloads forward faithfully now. Concrete subclasses
// (vaml-vulkan DrawingContextVk) record each call into the draw stream.
// ---------------------------------------------------------------------------
class VAML_CORE_EXPORT DrawingContext
{
public:
    virtual ~DrawingContext() = default;

    // --- Draw primitives (abstract; +AnimationClock overloads) ---------------
    virtual void DrawLine(const Pen& pen, const Point& point0, const Point& point1) = 0;
    virtual void DrawLine(const Pen& pen, const Point& point0, const Point& point1,
                          AnimationClock& animationClock) = 0;

    virtual void DrawRectangle(Brush* brush, const Pen& pen, const Rect& rectangle) = 0;
    virtual void DrawRectangle(Brush* brush, const Pen& pen, const Rect& rectangle,
                               AnimationClock& animationClock) = 0;

    virtual void DrawRoundedRectangle(Brush* brush, const Pen& pen, const Rect& rectangle,
                                      double radiusX, double radiusY) = 0;
    virtual void DrawRoundedRectangle(Brush* brush, const Pen& pen, const Rect& rectangle,
                                      double radiusX, double radiusY,
                                      AnimationClock& animationClock) = 0;

    virtual void DrawEllipse(Brush* brush, const Pen& pen, const Point& center,
                             double radiusX, double radiusY) = 0;
    virtual void DrawEllipse(Brush* brush, const Pen& pen, const Point& center,
                             double radiusX, double radiusY,
                             AnimationClock& animationClock) = 0;

    // DrawGeometry has NO +AnimationClock overload in WPF.
    virtual void DrawGeometry(Brush* brush, const Pen& pen, const Geometry& geometry) = 0;

    virtual void DrawImage(ImageSource* imageSource, const Rect& rectangle) = 0;
    virtual void DrawImage(ImageSource* imageSource, const Rect& rectangle,
                           AnimationClock& animationClock) = 0;

    // DrawGlyphRun has NO +AnimationClock overload in WPF.
    virtual void DrawGlyphRun(Brush* foregroundBrush, GlyphRun& glyphRun) = 0;

    // DrawDrawing has NO +AnimationClock overload in WPF.
    virtual void DrawDrawing(Drawing& drawing) = 0;

    virtual void DrawVideo(MediaPlayer* player, const Rect& rectangle) = 0;
    virtual void DrawVideo(MediaPlayer* player, const Rect& rectangle,
                           AnimationClock& animationClock) = 0;

    // DrawText is PUBLIC NON-VIRTUAL in WPF (DrawingContext.cs:40) — it forwards
    // to the abstract DrawTextInternal. Modelled identically.
    void DrawText(FormattedText& formattedText, const Point& origin)
    {
        DrawTextInternal(formattedText, origin);
    }

    // --- Push/Pop state (abstract) ------------------------------------------
    virtual void PushClip(const Geometry& clipGeometry) = 0;
    virtual void PushOpacityMask(Brush* opacityMask) = 0;
    virtual void PushOpacity(double opacity) = 0;
    virtual void PushOpacity(double opacity, AnimationClock& animationClock) = 0;
    virtual void PushTransform(const Transform& transform) = 0;
    virtual void PushGuidelineSet(GuidelineSet& guidelines) = 0;

    // Internal abstract guideline pushes (Generated/DrawingContext.cs:391/404).
    virtual void PushGuidelineY1(double coordinate) = 0;
    virtual void PushGuidelineY2(double leadingCoordinate, double offsetToDrift) = 0;

    // [Obsolete] PushEffect (Generated/DrawingContext.cs:416) — the LEGACY
    // BitmapEffect push, DISTINCT from Visual.Effect. Kept (obsolete but real).
    virtual void PushEffect(BitmapEffect* effect, BitmapEffectInput* effectInput) = 0;

    virtual void Pop() = 0;

    // Close commits the recorded content; Dispose releases. WPF exposes both
    // (the retained DrawingVisual calls Close; IDisposable calls Dispose).
    virtual void Close() = 0;

    // --- IDisposable.Dispose -> *Core pattern (DrawingContext.cs:88-113) -----
    // WPF's explicit `IDisposable.Dispose()` is NOT virtual; it verifies access
    // and forwards to the ABSTRACT `DisposeCore()` so the most-derived cleanup
    // runs while the base contract is preserved (this avoids the "override an
    // explicit interface member" pitfall WPF documents at :95-103). Modelled
    // identically: `dispose()` (the IDisposable.Dispose analogue) is a NON-
    // virtual method that runs the read-only-API check then calls the abstract
    // `DisposeCore`. Threading stripped: WPF's `VerifyAccess()` (affinity) is
    // folded into `VerifyApiNonstructuralChange()` (the single-thread affinity
    // ASSERTION seam, DrawingContext.cs:137).
    void dispose()
    {
        VerifyApiNonstructuralChange();
        DisposeCore();
    }

protected:
    DrawingContext() = default;

    // The abstract DrawTextInternal the non-virtual DrawText forwards to.
    virtual void DrawTextInternal(FormattedText& formattedText, const Point& origin) = 0;

    // Abstract teardown implemented by subclasses (DrawingContext.cs:126).
    virtual void DisposeCore() = 0;

    // Read-only API verification (DrawingContext.cs:137). WPF: this.VerifyAccess()
    // — the Dispatcher affinity assertion. Threading machinery is stripped per
    // the translation contract; the OBSERVABLE single-thread affinity assertion
    // is preserved as this overridable seam (default: no-op).
    virtual void VerifyApiNonstructuralChange() {}
};

} // namespace vaml
