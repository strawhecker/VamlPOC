// S1503 — MultiSelector base (WPF Primitives\MultiSelector.cs:20
// `public abstract class MultiSelector : Selector`). Out-of-line ctor/dtor for
// stable VAML_CORE_EXPORT ABI. Abstract with no pure members -> protected ctor.
#include "vaml/core/MultiSelector.h"

namespace vaml {

MultiSelector::MultiSelector() = default;
MultiSelector::~MultiSelector() = default;

} // namespace vaml
