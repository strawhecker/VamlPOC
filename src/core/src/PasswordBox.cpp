#include "vaml/core/Element.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/Element.h"
#include "vaml/core/ControlTemplate.h"   // S364/S365 — the Button's default template + visual states
#include "vaml/core/ContentPresenter.h"  // S500 — the per-item ContentPresenter host
#include "vaml/core/DataTemplate.h"      // S500 — the authored per-item DataTemplate
#include "vaml/core/Scaffolding.h"       // S550 — derived-base + scaffolding types (item/header/presenter/panel)
#include "vaml/core/EventTriggerBehavior.h" // S502 — the interactivity EventTrigger (authorable element)
#include "vaml/core/InvokeCommandAction.h"  // S502 — the InvokeCommandAction (authorable element)
#include "vaml/core/BindingExpression.h" // S500 — per-item live binding intents
#include "vaml/core/Brush.h"             // S453 — SolidColorBrush (authored resource type)
#include "vaml/core/VectorDrawing.h"     // 11k-4 — the vector/drawing/geometry resource types
#include "vaml/core/Viewport3D.h"        // 11n-5 — the 3D scene root + camera family
#include "vaml/core/Geometry3D.h"        // 11n-5 — Geometry3D / MeshGeometry3D
#include "vaml/core/Model3D.h"           // 11n-5 — Model3D / GeometryModel3D / Model3DGroup
#include "vaml/core/Visual3D.h"          // 11n-5 — Visual3D / ModelVisual3D
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/FocusManager.h"      // S325/S402 — KeyCode (the TextBox edits on)
#include "vaml/core/Geometry.h"
#include "vaml/core/GridLength.h"
#include "vaml/core/LayoutSlot.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/ResourceDictionary.h" // 11j-2 — ResourceDictionaryHolder owns a ResourceDictionary
#include "vaml/core/RoutedEvent.h"       // S320/S321 — ClickEvent (the Button's routed event)
#include "vaml/core/Style.h"             // S453/S454 — Style (authored resource type)
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
PasswordBox::PasswordBox()
{
    ensure_passwordbox_properties_registered();
}

VAML_CORE_EXPORT
SetResult PasswordBox::set_password(std::string value)
{
    return Set(PropertyId::of("Password","PasswordBox"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string PasswordBox::password() const
{
    return Get(PropertyId::of("Password","PasswordBox")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult PasswordBox::set_max_length(std::int32_t value)
{
    return Set(PropertyId::of("MaxLength","PasswordBox"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t PasswordBox::max_length() const
{
    return Get(PropertyId::of("MaxLength","PasswordBox")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult PasswordBox::set_password_char(std::string value)
{
    return Set(PropertyId::of("PasswordChar","PasswordBox"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string PasswordBox::password_char() const
{
    return Get(PropertyId::of("PasswordChar","PasswordBox")).get<std::string>();
}

VAML_CORE_EXPORT
void PasswordBox::raise_password_changed()
{
    // S485 — the TextChanged routed event (Bubbling, source==this passwordbox).
    // Mirrors the S402/S463 TextBox raise; a real password edit fires it.
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::TextChangedEvent(), args);
}

VAML_CORE_EXPORT
bool PasswordBox::handle_key(vaml::KeyCode key, bool isDown, bool shift)
{
    (void)shift; // single-line masked edit: caret nav collapses selection
    if (!isDown)
        return false; // a key-down drives an edit; releases are not edits

    std::string s = password();
    const std::string before = s;

    // Navigation: Left/Right/Home/End move the caret (no text change).
    switch (key)
    {
    case vaml::KeyCode::Left:  caret_ = caret_ > 0 ? caret_ - 1 : 0; return true;
    case vaml::KeyCode::Right: caret_ = std::min(caret_ + 1, s.size()); return true;
    case vaml::KeyCode::Home:  caret_ = 0; return true;
    case vaml::KeyCode::End:   caret_ = s.size(); return true;
    default: break;
    }

    // A printable letter/digit/space inserts at the caret (masked — the stored
    // Password is the real content; only the RENDER is masked bullets).
    auto insert = [&](char c) {
        if (max_length() > 0 && s.size() >= static_cast<std::size_t>(max_length()))
            return; // max-length reached: the insert is a no-op
        s.insert(s.begin() + static_cast<std::ptrdiff_t>(caret_), c);
        caret_ = std::min(caret_ + 1, s.size());
    };
    if (key >= vaml::KeyCode::A && key <= vaml::KeyCode::Z)
    {
        insert(static_cast<char>('a' + (static_cast<int>(key) - static_cast<int>(vaml::KeyCode::A))));
    }
    else if (key >= vaml::KeyCode::Digit0 && key <= vaml::KeyCode::Digit9)
    {
        insert(static_cast<char>('0' + (static_cast<int>(key) - static_cast<int>(vaml::KeyCode::Digit0))));
    }
    else if (key == vaml::KeyCode::Space || key == vaml::KeyCode::TextBoxAccept)
    {
        insert(' ');
    }
    else if (key == vaml::KeyCode::Backspace)
    {
        if (caret_ > 0)
        {
            s.erase(s.begin() + static_cast<std::ptrdiff_t>(caret_ - 1));
            caret_ = std::min(caret_ - 1, s.size());
        }
    }
    else if (key == vaml::KeyCode::Enter)
    {
        // Single-line Accept: consume the key, no text change.
        return true;
    }
    else
    {
        return false; // an unhandled key is not an edit
    }

    (void)Set(PropertyId::of("Password","PasswordBox"), Value::String(s));
    if (password() != before)
        raise_password_changed();
    return true;
}

VAML_CORE_EXPORT
Size PasswordBox::MeasureOverride(const Size& available)
{
    // The S485 real PasswordBox algorithm: the masked edit field box (a bounded
    // default; the S123 finalizer applies the stretch-vs-wrap). The masked
    // bullets render via the S400 Text path at the classifier (the edit-field
    // fill box is Solid — mirroring TextBox).
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 120.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 20.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
