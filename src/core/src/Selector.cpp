// S1503 — Selector base (WPF Primitives\Selector.cs:28
// `public abstract class Selector : ItemsControl`). Out-of-line ctor/dtor for
// stable VAML_CORE_EXPORT ABI. Abstract with no pure members -> protected ctor.
// The `"Selector"`-owner selection DPs are registered once under the composite
// (name, ownerType="Selector") identity by the guarded DP-fidelity closure /
// concrete construction path; this real type is the WPF-true owner node they
// key against (no phantom string).
#include "vaml/core/Selector.h"

namespace vaml {

Selector::Selector() = default;
Selector::~Selector() = default;

} // namespace vaml
