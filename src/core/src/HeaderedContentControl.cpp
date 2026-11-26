// S1503 — HeaderedContentControl base (WPF Controls\HeaderedContentControl.cs:24
// `public class HeaderedContentControl : ContentControl`). Out-of-line ctor/dtor
// for stable VAML_CORE_EXPORT ABI. The `"HeaderedContentControl"`-owner header
// DPs are registered by the guarded DP-fidelity closure keyed to this real type
// as the WPF-true owner (no phantom string).
#include "vaml/core/HeaderedContentControl.h"

namespace vaml {

HeaderedContentControl::HeaderedContentControl() = default;
HeaderedContentControl::~HeaderedContentControl() = default;

} // namespace vaml
