#pragma once
// S1503 — the REAL `HeaderedContentControl` base (WPF
// Controls\HeaderedContentControl.cs:24
// `public class HeaderedContentControl : ContentControl`).
//
// Closes the phantom-owner gap for the `"HeaderedContentControl"` DP owner:
// `HeaderedContentControl.cpp`-time the shared header DPs (HasHeader /
// HeaderTemplate / HeaderTemplateSelector / HeaderStringFormat, and the `Header`
// object slot) were registered under the owner string "HeaderedContentControl"
// while NO such class existed — the phantom the project forbids. With this real
// type in the tree, `TabItem : HeaderedContentControl : ContentControl : Control`
// is a 1:1 translation of the WPF hierarchy and every header-owner registration
// names a REAL class.
//
// NOT abstract in WPF (`public class HeaderedContentControl`), so a normal
// public constructor. The `Header` object slot rides the generic content-owner
// routing (11k-11); the header template DPs are the honest OBJECT/String types
// keyed under the composite `(name, ownerType="HeaderedContentControl")`.
//
// ZERO new locks (ADR-018). Base type only (not a built-in element).

#include "vaml/core/ContentControl.h"

namespace vaml {

class VAML_CORE_EXPORT HeaderedContentControl : public ContentControl
{
public:
    #include "vaml/core/generated/property/ids_HeaderedContentControl.inc"
    HeaderedContentControl();
    ~HeaderedContentControl() override;
};

} // namespace vaml
