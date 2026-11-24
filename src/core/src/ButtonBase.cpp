// S1502 — ButtonBase base (WPF ButtonBase.cs:20). Implements the three
// ICommandSource queries against the "ButtonBase"-owner DPs (the S802/S803
// composite (name, ownerType) store), so ButtonBase is concrete and the
// derived ToggleButton/CheckBox/RadioButton inherit a working command source.
#include "vaml/core/ButtonBase.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/Value.h"

namespace vaml {

ButtonBase::ButtonBase()
{
    // Arm the shared ButtonBase-owned DP surface once (guarded/idempotent).
    vaml::detail::register_buttonbase_properties();
}

ButtonBase::~ButtonBase() = default;

vaml::ICommand* ButtonBase::source_command() const noexcept
{
    const Value v = Get(PropertyId::of("Command", "ButtonBase"));
    return v.isNull() ? nullptr : static_cast<vaml::ICommand*>(v.get<void*>());
}

vaml::Value ButtonBase::source_command_parameter() const
{
    return Get(PropertyId::of("CommandParameter", "ButtonBase"));
}

DependencyObject* ButtonBase::source_command_target() const noexcept
{
    const Value v = Get(PropertyId::of("CommandTarget", "ButtonBase"));
    return v.isNull() ? nullptr : static_cast<DependencyObject*>(v.get<void*>());
}

} // namespace vaml
