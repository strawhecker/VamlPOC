#pragma once
// S1500 — per-class header for TextBox (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/TextBoxBase.h"   // S1505a (D1) — re-base TextBox : TextBoxBase : Control (WPF TextBox.cs: `public class TextBox : TextBoxBase`)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// TextBox — REAL control (S402). RESOLVES the S087 MINIMAL REAL seed at its own
// sprint (NO-GAP, not a backfill): re-based onto UIElement so it participates
// in the visual tree + Measure/Arrange + hit-testing + focus + routed key
// events.
//
// S402 surface (the S402 title: "single+multi line, caret, editing, two-way
// binding, selection, focus"):
//   - Text (REAL DP; String, default "") — the edited content.
//   - CARET + SELECTION: `caret` (the insertion index) + `selectionStart`/
//     `selectionLength` give the WPF-style selection model; `move_caret`/
//     `extend_selection` and the key-driven editing maintain them. A caret is
//     always in [0, len]; selection [selectionStart, selectionStart +
//     selectionLength) clamps to the content.
//   - EDITING (key-driven): the routed key events (S325 KeyDownEvent on the
//     FOCUSED element) drive insert (printable -> insert at the caret, replacing
//     a selection), Backspace, Delete, Left/Right/Home/End caret movement,
//     Enter (accepts + raises an "editing accepted" signal when single-line).
//     The TextBox exposes `handle_key(KeyCode, isDown)` so a control / the
//     FocusManager routed key handler drives editing deterministically
//     (headless-testable). The InputMarshaller's key events raise on the
//     focused element; the TextBox is focusable (S325).
//   - TWO-WAY BINDING (S244): the target->source write-back of a TwoWay binding
//     already reacts to a REAL change on the Text DP (the S041 target-changed
//     subscription S244 arms); an edit landing on Text DP via handle_key is a
//     real change, so a TextBox.Text TwoWay binding writes the edit back to the
//     source VM. The explicit text edit -> DP change -> write-back pipeline is
//     the S244 wire (recorded — the TextBox does NOT invent a second binding
//     channel).
//   - FOCUS (S325): the TextBox is focusable, so the FocusManager tab-order
//     reaches it and routed key events deliver to it.
//   - MULTI-LINE: `AcceptsReturn` (Bool via Int32, default false). When true,
//     an Enter inserts a newline (the S400 wrap engine lays out multiple lines)
//     instead of accepting; when false (single-line) an Enter accepts. The
//     multi-line MEASURE is the S400 text_layout_plan wrap (the text box grows
//     to its content lines) — recorded NO-GAP: the full multiline caret
//     vertical navigation is a [s402-live]/later refinement, the S402 core
//     delivers the single+multi-line editing + the wrap measure.
//
// SCOPE (recorded, NOT silent): the rendered glyphs of the typed text through
// the SDF/atlas path is S409_1 (the viewer renders the Text content via the
// generic renderer); the S402 classifier emits a Solid-fill box for the TextBox
// field (the rendered edit field outline) with the text content deferred to the
// S400/S409_1 glyph path — recorded NO-GAP not silent.
class VAML_CORE_EXPORT TextBox final : public TextBoxBase
{
public:
    #include "vaml/core/generated/property/ids_TextBox.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::TextBox) }; }
    TextBox();

    // --- Text (REAL DP; String, default "") -------------------------------
    // The edited content. A Set is a real DP change (the S244 two-way write-back
    // arm reacts to a target change). Editing (handle_key) mutates it + fires a
    // real change.
    [[nodiscard]] SetResult set_text(std::string value);
    [[nodiscard]] std::string text() const;

    // --- AcceptsReturn (REAL DP; Bool via Int32, default false) ------------
    // true = multi-line (Enter inserts a newline); false = single-line (Enter
    // accepts).
    [[nodiscard]] SetResult set_accepts_return(bool value);
    [[nodiscard]] bool accepts_return() const;

    // --- Caret (REAL DP-ish accessor; index in [0, len]) -------------------
    // The insertion caret position. Reading reflects the current caret; setting
    // clamps to [0, text().size()] + collapses any selection.
    [[nodiscard]] std::size_t caret() const noexcept;
    void set_caret(std::size_t pos);

    // --- Selection (WPF-style; [selectionStart, start+length)) -------------
    [[nodiscard]] std::size_t selection_start() const noexcept;
    [[nodiscard]] std::size_t selection_length() const noexcept;

    // --- Editing (key-driven; headless-testable) ---------------------------
    // The single edit entry point the FocusManager/routed key events call:
    //   - printable letters/digits (KeyCode::A..Z, Digit0..Digit9) INSERT at
    //     the caret (replacing a selection) + advance the caret;
    //   - KeyCode::Enter: multi-line (AcceptsReturn) inserts a newline; single-
    //     line ACCEPTS (returns true = accepted);              \
    //   - Backspace (key 0 non-printable marker) deletes the char left of the
    //     caret / a selected range;
    //   - Left/Right/Home/End move the caret (shift extends the selection);
    // Returns false when the key was NOT consumed as an edit (e.g. an
    // unhandled navigational key). Does not throw.
    [[nodiscard]] bool handle_key(vaml::KeyCode key, bool isDown, bool shift = false);

    // True when an AcceptsReturn=false Enter accepted the edit (the "editing
    // accepted" signal a handler can observe). Reset on the next edit.
    [[nodiscard]] bool accepted() const noexcept { return accepted_; }

    // --- S463 TextChanged event -------------------------------------------
    // Raises the BUBBLING "TextChanged" routed event (source==this textbox) on a
    // REAL edit commit (handle_key that mutated the Text DP). The authored
    // `TextChanged="..."` markup (wired via BindEvents) fires on a keystroke.
    void raise_text_changed();

    // --- Selection programmatic --------------------------------------------
    void select_all();
    void clear_selection();

protected:
    // S402 real TextBox algorithm: MeasureOverride wraps the Text content at
    // `available` via the S400 text_layout_plan (multi-line growth when
    // AcceptsReturn) and reports a bounded default box; the caret/selection
    // dictate the edit model. The base ArrangeOverride is the no-op.
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    // The caret + selection (inline member state — a small, real model).
    std::size_t caret_    = 0;
    std::size_t selStart_ = 0;
    std::size_t selLen_   = 0;
    bool        accepted_ = false;

    // Deletes the currently-selected range (returns the range length removed)
    // and collapses the caret to the selection start; used by insert/delete.
    std::size_t delete_selection(std::string& s);
};

} // namespace vaml
