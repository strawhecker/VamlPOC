// S1502 — ToggleButton base (WPF ToggleButton.cs:18). Out-of-line ctor/dtor;
// arms the shared ToggleButton-owned DP surface once (guarded/idempotent).
#include "vaml/core/ToggleButton.h"
#include "vaml/core/detail/ElementDetail.h"

namespace vaml {

ToggleButton::ToggleButton()
{
    vaml::detail::register_togglebutton_properties();
}

ToggleButton::~ToggleButton() = default;

} // namespace vaml
