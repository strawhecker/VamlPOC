#pragma once
// S1500 — per-class header for PasswordBox (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Control.h"     // S1582 C — WPF `PasswordBox : Control` base-fidelity re-base
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// PasswordBox — REAL control (S485). A masked single-line text input: the
// edited content is the Password DP (never the literal text); the on-screen
// glyphs are masked bullets.
//
// S485 surface:
//   - Password (String, default "") — the edited (masked) content.
//   - MaxLength (Int32, default 0 = unlimited).
//   - PasswordChar (String, default "*") — the mask bullet.
//   - Editing mirrors the S402 TextBox handle_key model (single-line Enter
//     accepts; a real change raises TextChanged). Classifier -> Solid (the
//     edit-field fill).
class VAML_CORE_EXPORT PasswordBox final : public Control
{
public:
    #include "vaml/core/generated/property/ids_PasswordBox.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::PasswordBox) }; }
    PasswordBox();

    [[nodiscard]] SetResult set_password(std::string value);
    [[nodiscard]] std::string password() const;
    [[nodiscard]] SetResult set_max_length(std::int32_t value);
    [[nodiscard]] std::int32_t max_length() const;
    [[nodiscard]] SetResult set_password_char(std::string value);
    [[nodiscard]] std::string password_char() const;

    // The S402-faithful single-line editing entry point: returns true when the
    // key drove a real edit/accept.
    [[nodiscard]] bool handle_key(vaml::KeyCode key, bool isDown, bool shift);

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    std::size_t caret_ = 0;
    void raise_password_changed();
};

} // namespace vaml
