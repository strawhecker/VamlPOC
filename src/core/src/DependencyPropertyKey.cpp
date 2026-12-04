// VAML DependencyPropertyKey — out-of-line bodies (1:1 with
// WindowsBase/System/Windows/DependencyPropertyKey.cs). See the header for the
// DependencyPropertyKey vs PropertyKey identity/capability distinction.

#include "vaml/core/DependencyPropertyKey.h"

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyMetadata.h"

#include <stdexcept>
#include <utility>

namespace vaml {

// WPF `public void OverrideMetadata(Type forType, PropertyMetadata typeMetadata)`.
void DependencyPropertyKey::OverrideMetadata(OwnerID forType, PropertyMetadata typeMetadata)
{
    if (dp_ == nullptr)
    {
        // WPF `if( _dp == null ) { throw new InvalidOperationException(); }` — a
        // placeholder key that never bound to a property unlocks nothing.
        throw std::logic_error(
            "DependencyPropertyKey::OverrideMetadata: this key is not bound to a property "
            "(null placeholder / NoAccess)");
    }
    dp_->OverrideMetadata(forType, std::move(typeMetadata), *this);
}

} // namespace vaml
