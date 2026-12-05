// VAML ImageSource — WPF ImageSource (ImageSource.cs) 1:1.
//
// abstract : Animatable. Base of the imaging types (BitmapSource/BitmapImage).
// Source: PresentationCore/System/Windows/Media/ImageSource.cs
#pragma once

#include "vaml/core/Media3D.h"    // Animatable : Freezable (Media3D.h)
#include "vaml/core/Geometry.h"   // Size
#include "vaml/core/ImageMetadata.h"

namespace vaml {

// ImageSource.cs:25 — public abstract partial class ImageSource : Animatable
class VAML_CORE_EXPORT ImageSource : public Animatable
{
public:
    ~ImageSource() override;

    // ImageSource.cs:44 Width — public abstract double { get; }
    [[nodiscard]] virtual double width() const = 0;

    // ImageSource.cs:52 Height — public abstract double { get; }
    [[nodiscard]] virtual double height() const = 0;

    // ImageSource.cs:60 Metadata — public abstract ImageMetadata { get; }
    [[nodiscard]] virtual ImageMetadata* metadata() const = 0;

    // ImageSource.cs:68 Size — internal virtual Size => new Size(Width, Height)
    [[nodiscard]] virtual Size size() const;

    // ImageSource.cs:82 CanSerializeToString — internal virtual bool => false
    [[nodiscard]] virtual bool can_serialize_to_string() const;

protected:
    // ImageSource.cs:32 internal ImageSource() — no 3rd-party extensibility.
    ImageSource() = default;

    // ImageSource.cs:93 PixelsToDIPs — protected static double(double dpi, int pixels)
    [[nodiscard]] static double pixels_to_dips(double dpi, int pixels);
};

} // namespace vaml
