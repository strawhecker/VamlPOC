#include "vaml/core/ImageSource.h"

#include <cmath>

namespace vaml {

ImageSource::~ImageSource() = default;

// ImageSource.cs:68 — Size => new Size(Width, Height)
Size ImageSource::size() const
{
    // WPF Size is double-based; this port's Size carries float components
    // (Geometry.h). Make the narrowing explicit (WPF Width/Height are double).
    return Size{ static_cast<float>(width()), static_cast<float>(height()) };
}

// ImageSource.cs:82 — CanSerializeToString => false
bool ImageSource::can_serialize_to_string() const
{
    return false;
}

// ImageSource.cs:93 — PixelsToDIPs(dpif = (float)dpi; if dpif<0 or
// IsCloseToDivideByZero(96.0F, dpif) -> pixels; else pixels*(96.0F/dpif))
double ImageSource::pixels_to_dips(double dpi, int pixels)
{
    const float dpif = static_cast<float>(dpi);

    // WPF FloatUtil.IsCloseToDivideByZero(96.0F, dpif): treat a near-zero
    // divisor the same way FloatUtil does (division would be effectively inf).
    if (dpif < 0.0F || dpif == 0.0F || std::fabs(dpif) < 1.0e-6F)
    {
        return static_cast<double>(pixels);
    }

    return static_cast<double>(pixels * (96.0F / dpif));
}

} // namespace vaml
