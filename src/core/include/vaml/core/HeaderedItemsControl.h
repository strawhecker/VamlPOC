#pragma once
// S1503 — the REAL `HeaderedItemsControl` base (WPF
// Controls\HeaderedItemsControl.cs:22
// `public class HeaderedItemsControl : ItemsControl`).
//
// Closes the phantom-owner gap for `"HeaderedItemsControl"` — the header DPs it
// shares live under its OWN composite owner, distinct from
// HeaderedContentControl's (WPF AddOwner pattern: HeaderedItemsControl owns its
// own Header/HasHeader/HeaderTemplate/… registration, HeaderedContentControl owns
// a separate one). This real type makes the header-owner registration name a
// real class and gives `TreeViewItem`/`MenuItem` (HeaderedItemsControl branch) a
// real WPF-true base:
//   <headered items control> : HeaderedItemsControl : ItemsControl : Control
//
// NOT abstract in WPF — normal public constructor.
//
// ZERO new locks (ADR-018). Base type only (not a built-in element).

#include "vaml/core/ItemsControl.h"

namespace vaml {

class VAML_CORE_EXPORT HeaderedItemsControl : public ItemsControl
{
public:
    HeaderedItemsControl();
    ~HeaderedItemsControl() override;
};

} // namespace vaml
