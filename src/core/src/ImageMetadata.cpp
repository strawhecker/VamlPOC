// VAML ImageMetadata — WPF ImageMetadata.cs:14 1:1 (abstract base + typed Clone).

#include "vaml/core/ImageMetadata.h"

namespace vaml {

VAML_CORE_EXPORT
ImageMetadata::~ImageMetadata() = default;

VAML_CORE_EXPORT
ImageMetadata* ImageMetadata::clone() const
{
    // WPF ImageMetadata.Clone(): return base.Clone() typed to ImageMetadata.
    return static_cast<ImageMetadata*>(Freezable::clone());
}

} // namespace vaml
