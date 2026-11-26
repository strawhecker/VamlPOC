// S1503 — HeaderedItemsControl base (WPF Controls\HeaderedItemsControl.cs:22
// `public class HeaderedItemsControl : ItemsControl`). Out-of-line ctor/dtor for
// stable VAML_CORE_EXPORT ABI. This real type gives the headered-items branch
// (TreeViewItem/MenuItem) a WPF-true base node.
#include "vaml/core/HeaderedItemsControl.h"

namespace vaml {

HeaderedItemsControl::HeaderedItemsControl() = default;
HeaderedItemsControl::~HeaderedItemsControl() = default;

} // namespace vaml
