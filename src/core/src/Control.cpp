// S1502 — Control base (WPF Control.cs:20). Out-of-line ctor/dtor for stable
// VAML_CORE_EXPORT ABI; the `"Control"`-owner DP surface is registered by the
// shared registration path (fidelity closure / concrete ctors), keyed to this
// real type as its WPF-true owner.
#include "vaml/core/Control.h"

namespace vaml {

Control::Control() = default;
Control::~Control() = default;

} // namespace vaml
