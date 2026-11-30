#pragma once
// S1502 — the REAL `ContentControl` base (WPF ContentControl.cs:25
// `public class ContentControl : Control, IAddChild`).
//
// Closes the phantom-owner gap for the `"ContentControl"` DP owner: the
// `Content` / `HasContent` / `ContentTemplate` / `ContentTemplateSelector` /
// `ContentStringFormat` DPs are owned under `(name, ownerType="ContentControl")`
// (11s). This real class is that owner node; `dynamic_cast<ContentControl*>`
// succeeds, and `Button : ButtonBase : ContentControl : Control : FrameworkElement`
// is 1:1 with the WPF source. The `object` Content slot rides the generic
// content-owner routing (11k-11) + the ContentPresenter per-item host (S500).
//
// ZERO new locks (ADR-018). Base type only (not a built-in element).

#include "vaml/core/Control.h"

namespace vaml {

class VAML_CORE_EXPORT ContentControl : public Control
{
public:
    #include "vaml/core/generated/property/ids_ContentControl.inc"
    ContentControl();
    ~ContentControl() override;
};

} // namespace vaml
