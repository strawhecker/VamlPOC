#pragma once
// S1580_1a — the REAL `TextBoxBase` base
// (WPF TextBoxBase.cs: `public abstract class TextBoxBase : Control`).
//
// MINIMAL REAL: the TYPE lands now as the permanent, forward-resolvable owner
// node; it is extended at S1505 (the AutoWordSelection declarer, the
// AddOwner(AcceptsReturn, none) from KeyboardNavigation, and re-parenting
// TextBox / RichTextBox onto TextBoxBase per WPF). Concrete-vs-abstract at the
// C++ level is irrelevant here (Control supplies no pure virtuals); what
// matters is that a real class exists so the S1580_1b owner literal
// "TextBoxBase" names a real type in the tree (the phantom-owner rule).
//
// 1a scope: the TYPE ONLY. NO DependencyProperty registration, NO owner-name
// literal, NO generated-ids include — the id space and every artifact under
// generated/ stay byte-identical until the S1580_1b renumber unit.
//
// [MINIMAL REAL] TextBoxBase — RESOLVED BY S1505. Do NOT extend silently; do NOT backfill.

#include "vaml/core/Control.h"   // Control (WPF Control : FrameworkElement)

namespace vaml {

// WPF TextBoxBase : Control. Base type only (no concrete instance); subclasses
// (TextBox / RichTextBox / PasswordBox / DocumentViewerBase) are translated at
// their own steps.
class VAML_CORE_EXPORT TextBoxBase : public Control
{
public:
    #include "vaml/core/generated/property/ids_TextBoxBase.inc"
    TextBoxBase();
    ~TextBoxBase() override;
};

} // namespace vaml
