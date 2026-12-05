#pragma once
// VAML ImageMetadata — WPF System.Windows.Media.ImageMetadata
// (PresentionCore/Imaging/ImageMetadata.cs:14) 1:1.
//
// WPF: `public abstract partial class ImageMetadata : Freezable`. The base for
// imaging metadata (concrete subtype: BitmapMetadata). Abstract in WPF because
// its CreateInstanceCore is supplied by concrete subclasses — preserved here by
// keeping create_instance_core() pure.
//
// The imaging backends (WIC/decoder) are stripped exactly as the Dispatcher /
// threading machinery is stripped elsewhere: the observable type contract
// (this base + its Clone) is preserved; decoding is the backend's concern.

#include "vaml/core/Freezable.h"

namespace vaml {

class VAML_CORE_EXPORT ImageMetadata : public Freezable
{
public:
    ~ImageMetadata() override;

    // WPF ImageMetadata.Clone() (ImageMetadata.cs:33):
    //   public new ImageMetadata Clone()
    // A typed clone that shadows Freezable.Clone(); returns the concrete
    // subtype instance produced by CreateInstanceCore.
    [[nodiscard]] ImageMetadata* clone() const;

protected:
    ImageMetadata() = default;

    // WPF abstract CreateInstanceCore — retained abstract on this base.
    [[nodiscard]] Freezable* create_instance_core() const override = 0;
};

} // namespace vaml
