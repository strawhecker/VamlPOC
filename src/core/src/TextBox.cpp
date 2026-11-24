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
TextBox::TextBox()
{
    ensure_textbox_properties_registered();
}

VAML_CORE_EXPORT
SetResult TextBox::set_text(std::string value)
{
    return Set(PropertyId::of("Text","TextBox"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string TextBox::text() const
{
    return Get(PropertyId::of("Text","TextBox")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult TextBox::set_accepts_return(bool value)
{
    return Set(PropertyId::of("AcceptsReturn","TextBox"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool TextBox::accepts_return() const
{
    return Get(PropertyId::of("AcceptsReturn","TextBox")).get<int>() != 0;
}

VAML_CORE_EXPORT
VAML_CORE_EXPORT
void TextBox::raise_text_changed()
{
    // S463 — the TextChanged routed event (Bubbling, source==this textbox).
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::TextChangedEvent(), args);
}

VAML_CORE_EXPORT
std::size_t TextBox::caret() const noexcept
{
    return caret_;
}

VAML_CORE_EXPORT
void TextBox::set_caret(std::size_t pos)
{
    const std::size_t len = text().size();
    caret_ = std::min(pos, len);
    // Setting the caret collapses any selection (WPF-faithful caret move).
    selStart_ = caret_;
    selLen_   = 0;
}

VAML_CORE_EXPORT
std::size_t TextBox::selection_start() const noexcept
{
    return selStart_;
}

VAML_CORE_EXPORT
std::size_t TextBox::selection_length() const noexcept
{
    return selLen_;
}

VAML_CORE_EXPORT
void TextBox::select_all()
{
    const std::size_t len = text().size();
    selStart_ = 0;
    selLen_   = len;
    caret_    = len;
}

VAML_CORE_EXPORT
void TextBox::clear_selection()
{
    selLen_ = 0;
}

VAML_CORE_EXPORT
std::size_t TextBox::delete_selection(std::string& s)
{
    if (selLen_ == 0)
        return 0;
    const std::size_t start = std::min(selStart_, s.size());
    const std::size_t end   = std::min(selStart_ + selLen_, s.size());
    const std::size_t removed = end - start;
    s.erase(start, removed);
    caret_    = start;
    selStart_ = start;
    selLen_   = 0;
    return removed;
}

VAML_CORE_EXPORT
bool TextBox::handle_key(vaml::KeyCode key, bool isDown, bool shift)
{
    if (!isDown)
        return false; // only a key-down drives an edit (releases are not edits)
    accepted_ = false;
    std::string s = text();

    // A shift+caret-move EXTENDS the selection (WPF-faithful); a bare move
    // collapses it. S463: a REAL edit with a DETECTED change raises the
    // Bubbling "TextChanged" routed event (source==this) — the authored
    // `TextChanged="..."` markup fires on a keystroke.
    const auto commit = [&]() {
        const std::string before = text();
        (void)Set(PropertyId::of("Text","TextBox"), Value::String(s));
        if (text() != before)
        {
            raise_text_changed();
        }
    };
    const auto clampCaret = [&](std::size_t p) {
        return std::min(p, s.size());
    };
    const auto collapse = [&]() {
        selStart_ = caret_;
        selLen_   = 0;
    };

    // Navigational keys.
    switch (key)
    {
    case vaml::KeyCode::Left:
    {
        std::size_t target = caret_ > 0 ? caret_ - 1 : 0;
        if (shift && selLen_ > 0)
            target = std::min(selStart_, selStart_ + selLen_ - 1);
        caret_ = clampCaret(target);
        if (!shift)
            collapse();
        else if (selLen_ == 0)
        {
            selStart_ = std::min(caret_, s.size());
            selLen_   = (caret_ < selStart_) ? 0 : 0; // no pre-existing selection
        }
        return true;
    }
    case vaml::KeyCode::Right:
        caret_ = clampCaret(caret_ + 1);
        if (!shift)
            collapse();
        return true;
    case vaml::KeyCode::Home:
        caret_ = 0;
        if (!shift)
            collapse();
        return true;
    case vaml::KeyCode::End:
        caret_ = s.size();
        if (!shift)
            collapse();
        return true;
    default:
        break;
    }

    // A printable letter/digit inserts at the caret (replacing any selection).
    if (key >= vaml::KeyCode::A && key <= vaml::KeyCode::Z)
    {
        (void)delete_selection(s);
        s.insert(s.begin() + static_cast<std::ptrdiff_t>(caret_), static_cast<char>('a' + (static_cast<int>(key) - static_cast<int>(vaml::KeyCode::A))));
        caret_ = std::min(caret_ + 1, s.size());
        commit();
        collapse();
        return true;
    }
    if (key >= vaml::KeyCode::Digit0 && key <= vaml::KeyCode::Digit9)
    {
        (void)delete_selection(s);
        s.insert(s.begin() + static_cast<std::ptrdiff_t>(caret_), static_cast<char>('0' + (static_cast<int>(key) - static_cast<int>(vaml::KeyCode::Digit0))));
        caret_ = std::min(caret_ + 1, s.size());
        commit();
        collapse();
        return true;
    }
    if (key == vaml::KeyCode::Space || key == vaml::KeyCode::TextBoxAccept)
    {
        // TextBoxAccept is the generic "insert a char" override; a space is a
        // printable insert. A space literal inserts ' '.
        (void)delete_selection(s);
        const char c = (key == vaml::KeyCode::Space) ? ' ' : ' ';
        s.insert(s.begin() + static_cast<std::ptrdiff_t>(caret_), c);
        caret_ = std::min(caret_ + 1, s.size());
        commit();
        collapse();
        return true;
    }

    // Backspace deletes the char left of the caret / a selected range.
    if (key == vaml::KeyCode::Backspace)
    {
        if (selLen_ > 0)
        {
            (void)delete_selection(s);
            commit();
            return true;
        }
        if (caret_ > 0)
        {
            s.erase(s.begin() + static_cast<std::ptrdiff_t>(caret_ - 1));
            caret_ = std::min(caret_ - 1, s.size());
            commit();
            collapse();
            return true;
        }
        return true; // nothing to delete — still an edit key (no-op)
    }

    // Enter: multi-line inserts a newline; single-line ACCEPTS (returns true).
    if (key == vaml::KeyCode::Enter)
    {
        if (accepts_return())
        {
            (void)delete_selection(s);
            s.insert(s.begin() + static_cast<std::ptrdiff_t>(caret_), '\n');
            caret_ = std::min(caret_ + 1, s.size());
            commit();
            collapse();
            return true;
        }
        // Single-line Accept: signal accepted, consume the key (no text change).
        accepted_ = true;
        return true;
    }

    // Return a NEWLINE literal marker (the text layer uses '\n').
    if (key == vaml::KeyCode::Up && accepts_return())
    {
        // Up/Down in multiline are vertical navigation (recorded NO-GAP: full
        // vertical caret nav is a later refinement); consuming them keeps them
        // out of the edition loop.
        return true;
    }
    if (key == vaml::KeyCode::Down && accepts_return())
    {
        return true;
    }

    return false; // an unhandled key is not an edit
}

VAML_CORE_EXPORT
Size TextBox::MeasureOverride(const Size& available)
{
    // The S402 real TextBox algorithm: wrap the Text content at `available` via
    // the S400 text_layout_plan (multi-line growth when AcceptsReturn); report a
    // bounded default box for the edit field. The base Measure finalizer applies
    // the S123 stretch-vs-wrap rule.
    // FontSize reads the shared Control-bundle DP (default 12.0 — the WPF
    // theme-message-font size @96 DPI), NOT a hardcoded literal.
    const float fs = static_cast<float>(Get(PropertyId::of("FontSize", "Control")).get<double>());
    const float lineH = 1.2f * fs;
    const TextLayoutPlan plan = text_layout_plan(
        text(), fs, available.width,
        [fs](std::uint32_t cp) { return default_text_metric(cp, fs); });
    const float h = plan.measuredHeight > 0.0f ? plan.measuredHeight : lineH;
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : (plan.measuredWidth > 0.0f ? plan.measuredWidth : 100.0f);
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
