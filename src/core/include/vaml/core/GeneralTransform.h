// GeneralTransform.h — WPF `System.Windows.Media.GeneralTransform`
// (PresentationCore/src/System/Windows/Media/GeneralTransform.cs), 1:1.
//
// The abstract point/rect transformer + the matrix-backed concrete affine that
// the Visual transform-to-ancestor path produces (Visual.cs:4460
// TrySimpleTransformToAncestor; the simple no-effect arm returns the composed
// Matrix directly, Visual.cs:4584-4589).
//
// STRIP (threading/animation contract): the WPF base is `: Animatable`
// (GeneralTransform.cs:24). Animation/Freezable + its DispatcherObject affinity
// are stripped; the OBSERVABLE contract — TryTransform / Transform /
// TransformBounds / Inverse — is preserved verbatim.
//
// NOT SELF-CONTAINED enough to hide: this file is real and kept (not a seed);
// it is the return type of Visual::TransformToAncestor/…Descendant/…Visual and
// UIElement::TranslatePoint.

#ifndef VAML_CORE_GENERALTRANSFORM_H
#define VAML_CORE_GENERALTRANSFORM_H

#include "vaml/core/Transform.h" // Matrix2D, multiply, identity, try_invert, transform_point
#include "vaml/core/Geometry.h"  // Point, Rect
#include <memory>
#include <stdexcept>

namespace vaml {

// Thrown by Transform()/TransformToAncestor() when the operation cannot succeed
// (WPF throws InvalidOperationException — GeneralTransform.cs:54, Visual.cs:4573).
class VAML_CORE_EXPORT GeneralTransformError : public std::runtime_error
{
public:
    explicit GeneralTransformError(const char* what) : std::runtime_error(what) {}
};

// WPF `GeneralTransform` (GeneralTransform.cs): abstract transformer.
class VAML_CORE_EXPORT GeneralTransform
{
public:
    GeneralTransform() = default;
    virtual ~GeneralTransform() = default;
    GeneralTransform(const GeneralTransform&) = default;
    GeneralTransform& operator=(const GeneralTransform&) = default;

    // GeneralTransform.cs:31 — TryTransform.
    [[nodiscard]] virtual bool TryTransform(const Point& inPoint, Point& result) const = 0;

    // GeneralTransform.cs:47 — Transform; throws when TryTransform fails.
    [[nodiscard]] Point Transform(const Point& point) const
    {
        Point result;
        if (!TryTransform(point, result))
        {
            throw GeneralTransformError(
                "GeneralTransform.Transform failed: the transform is not invertible at this point.");
        }
        return result;
    }

    // GeneralTransform.cs:68 — TransformBounds (smallest AABB containing the
    // transformed original rect).
    [[nodiscard]] virtual Rect TransformBounds(const Rect& rect) const = 0;

    // GeneralTransform.cs:73 — Inverse (nullptr when it has no inverse).
    [[nodiscard]] virtual std::shared_ptr<const GeneralTransform> Inverse() const = 0;
};

// The matrix-backed affine. In WPF's transform-to-ancestor simple case the
// result is a `MatrixTransform` holding the composed Matrix (Visual.cs:4521/
// 4589); this is the same object shape over VAML's Matrix2D.
class VAML_CORE_EXPORT MatrixGeneralTransform : public GeneralTransform
{
public:
    explicit MatrixGeneralTransform(Matrix2D m = Matrix2D::identity()) : m_(m) {}

    // An affine matrix always transforms a finite point.
    [[nodiscard]] bool TryTransform(const Point& inPoint, Point& result) const override
    {
        transform_point(m_, inPoint.x, inPoint.y, result.x, result.y);
        return true;
    }

    [[nodiscard]] Rect TransformBounds(const Rect& rect) const override
    {
        return m_.rect_transform(rect);
    }

    [[nodiscard]] std::shared_ptr<const GeneralTransform> Inverse() const override
    {
        Matrix2D inv;
        if (!try_invert(m_, inv))
        {
            return nullptr; // singular — no inverse (WPF returns null)
        }
        return std::make_shared<MatrixGeneralTransform>(inv);
    }

    [[nodiscard]] Matrix2D matrix() const noexcept { return m_; }

private:
    Matrix2D m_;
};

} // namespace vaml

#endif // VAML_CORE_GENERALTRANSFORM_H
