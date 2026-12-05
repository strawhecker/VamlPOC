#pragma once
// IconImageSource.h — S1591 / D7 (item C): the concrete ImageSource the VAML
// `Image` control hands to `DrawingContext::DrawImage`.
//
// WPF `Image.OnRender` draws its `Source` — an `ImageSource` (Image.cs:246
// `dc.DrawImage(imageSource, new Rect(new Point(), RenderSize))`). VAML's `Image`
// carries its authored `Source`/`IconKey` as a resource identity (the S400_1 /
// S202_1 icon-asset pipeline), not a pre-decoded BitmapSource; this value type
// bridges that identity into the ImageSource contract `DrawImage` requires so the
// render path stays source-faithful (an Image draws an ImageSource) while the
// actual atlas rasterization stays in the vulkan render backend (the injected
// RenderResources::image resolver, ADR-011). It is NOT a stub and NOT MINIMAL REAL:
// it is the real, permanent core-side carrier of an image asset identity.
//
// `metadata()` returns nullptr — the S640 icon pipeline carries no WIC/Imaging
// metadata (the decoder is stripped exactly like the other device backends); the
// renderer needs only the asset identity + the arranged box.

#include "vaml/core/ImageSource.h"  // ImageSource (the abstract base, ImageSource.cs)
#include "vaml/core/ImageMetadata.h"

#include <string>
#include <utility>

namespace vaml {

class VAML_CORE_EXPORT IconImageSource final : public ImageSource
{
public:
    IconImageSource(std::string asset, double width, double height)
        : asset_(std::move(asset)), width_(width), height_(height)
    {
    }

    // ImageSource.cs:44 Width
    [[nodiscard]] double width() const override { return width_; }
    // ImageSource.cs:52 Height
    [[nodiscard]] double height() const override { return height_; }
    // ImageSource.cs:60 Metadata — the icon pipeline carries none.
    [[nodiscard]] ImageMetadata* metadata() const override { return nullptr; }

    // The resolved asset identity (the S400_1 Source/IconKey string) the render
    // backend samples.
    [[nodiscard]] const std::string& asset() const noexcept { return asset_; }

private:
    std::string asset_;
    double      width_  = 0.0;
    double      height_ = 0.0;
};

} // namespace vaml
