// HitTest.h — WPF hit-testing parameter/result types, 1:1.
// Sources (PresentationCore/System/Windows/Media/):
//   HitTestParameters.cs, PointHitTestParameters.cs, HitTestResult.cs,
//   PointHitTestResult.cs, HitTestResultBehavior.cs, HitTestFilterBehavior.cs.
//
// [MINIMAL REAL] hit-test type foundation — RESOLVED BY S643 (Visual/UIElement
// HitTestCore engine + DrawingContext walker). Do NOT extend silently; do NOT
// backfill. This is the deliberate, declared seed for the hit-test engine; the
// enums/params/results below are complete and faithful on their own.
#ifndef VAML_CORE_HITTEST_H
#define VAML_CORE_HITTEST_H

#include "vaml/core/Geometry.h" // Point

#include <functional>

namespace vaml
{

class Visual;

// HitTestResultBehavior.cs — enum values are exact ordinals.
enum class HitTestResultBehavior
{
    Stop = 0,
    Continue = 1,
};

// HitTestFilterBehavior.cs — exact ordinals.
enum class HitTestFilterBehavior
{
    ContinueSkipSelfAndChildren = 0,
    ContinueSkipChildren = 1,
    ContinueSkipSelf = 2,
    Continue = 3,
    Stop = 4,
};

// HitTestParameters.cs:19 — public abstract partial class HitTestParameters.
class VAML_CORE_EXPORT HitTestParameters
{
public:
    virtual ~HitTestParameters() = default;

protected:
    HitTestParameters() = default;
};

// PointHitTestParameters.cs:22 — concrete parameters holding a 2D hit point.
class VAML_CORE_EXPORT PointHitTestParameters : public HitTestParameters
{
public:
    explicit PointHitTestParameters(const Point& point) : hit_point_(point) {}

    [[nodiscard]] const Point& hit_point() const noexcept { return hit_point_; }

private:
    Point hit_point_;
};

// HitTestResult.cs:14 — public abstract partial class HitTestResult.
class VAML_CORE_EXPORT HitTestResult
{
public:
    virtual ~HitTestResult() = default;

    // HitTestResult.cs:31 — public Visual VisualHit.
    [[nodiscard]] const Visual* visual_hit() const noexcept { return visual_hit_; }

    // HitTestResult.cs:46 — public virtual bool IsPointHit().
    [[nodiscard]] virtual bool is_point_hit() const { return false; }

    // HitTestResult.cs (GeometryHitTestResult overrides) — IsGeometryHit().
    [[nodiscard]] virtual bool is_geometry_hit() const { return false; }

protected:
    // HitTestResult.cs:62 — protected HitTestResult(Visual visualHit).
    explicit HitTestResult(const Visual* visual_hit) : visual_hit_(visual_hit) {}

private:
    const Visual* visual_hit_;
};

// PointHitTestResult.cs:15 — public partial class PointHitTestResult : HitTestResult.
class VAML_CORE_EXPORT PointHitTestResult : public HitTestResult
{
public:
    // PointHitTestResult.cs:24 — internal PointHitTestResult(Visual visualHit, Point hitPoint).
    PointHitTestResult(const Visual* visual_hit, const Point& hit_point)
        : HitTestResult(visual_hit), point_hit_(hit_point)
    {
    }

    // PointHitTestResult.cs:37 — public Point PointHit.
    [[nodiscard]] const Point& point_hit() const noexcept { return point_hit_; }

    [[nodiscard]] bool is_point_hit() const override { return true; }

private:
    Point point_hit_;
};

// Delegate shapes (HitTestResultCallback / HitTestFilterCallback).
using HitTestResultCallback = std::function<HitTestResultBehavior(HitTestResult*)>;
using HitTestFilterCallback = std::function<HitTestFilterBehavior(Visual*)>;

class Geometry;

// IntersectionDetail.cs — ordinals reproduced verbatim from source, including
// Intersects == Empty | (FullyInside <= FullyContains ? FullyInside : FullyContains).
enum class IntersectionDetail
{
    Empty         = 0,
    FullyInside   = 1,
    FullyContains = 2,
    Intersects    = 0 | (1 <= 2 ? 1 : 2),
};

// GeometryHitTestResult.cs:15 — public partial class GeometryHitTestResult : HitTestResult.
class VAML_CORE_EXPORT GeometryHitTestResult : public HitTestResult
{
public:
    // internal GeometryHitTestResult(PointHitTestResult pointHitTestResult).
    explicit GeometryHitTestResult(const PointHitTestResult& point_hit_test_result)
        : HitTestResult(point_hit_test_result.visual_hit()),
          intersection_detail_(IntersectionDetail::Empty),
          geometry_hit_(false)
    {
    }

    // internal GeometryHitTestResult(Visual visualHit, IntersectionDetail intersectionDetail).
    GeometryHitTestResult(const Visual* visual_hit, IntersectionDetail intersection_detail)
        : HitTestResult(visual_hit),
          intersection_detail_(intersection_detail),
          geometry_hit_(true)
    {
    }

    // GeometryHitTestResult.cs:34 — public IntersectionDetail IntersectionDetail.
    [[nodiscard]] IntersectionDetail intersection_detail() const noexcept { return intersection_detail_; }

    [[nodiscard]] bool is_geometry_hit() const override { return geometry_hit_; }
    [[nodiscard]] bool is_point_hit() const override { return !geometry_hit_; }

private:
    IntersectionDetail intersection_detail_;
    bool               geometry_hit_;
};

// GeometryHitTestParameters.cs:24 — public class GeometryHitTestParameters : HitTestParameters.
class VAML_CORE_EXPORT GeometryHitTestParameters : public HitTestParameters
{
public:
    // GeometryHitTestParameters.cs:34 — public GeometryHitTestParameters(Geometry geometry).
    explicit GeometryHitTestParameters(Geometry& geometry) : hit_geometry_(&geometry) {}

    // GeometryHitTestParameters.cs:49 — internal ctor carrying a result callback.
    GeometryHitTestParameters(Geometry& geometry, HitTestResultCallback result_callback)
        : hit_geometry_(&geometry), result_callback_(std::move(result_callback))
    {
    }

    // GeometryHitTestParameters.cs:77 — public Geometry HitGeometry.
    [[nodiscard]] Geometry& hit_geometry() const noexcept { return *hit_geometry_; }

    [[nodiscard]] const HitTestResultCallback& result_callback() const noexcept { return result_callback_; }

private:
    Geometry*             hit_geometry_;
    HitTestResultCallback result_callback_;
};

} // namespace vaml

#endif // VAML_CORE_HITTEST_H
