// S1501-A — out-of-line bodies for vaml/core/ItemsChangedEventArgs.h
// (WPF Primitives\ItemsChangedEventArgs.cs).
//
// Both ctors are `internal` in C#; the C++ pair exposes them at the class's own
// access boundary (public within the type, reachable only by the generator that
// constructs it — the `internal` visibility is carried by the generator being
// the only construction site, recorded in ItemContainerGenerator's own row).

#include "vaml/core/ItemsChangedEventArgs.h"

namespace vaml {

// Source: `internal ItemsChangedEventArgs(NotifyCollectionChangedAction action,
//          GeneratorPosition position, int itemCount, int itemUICount)`
// which chains `_oldPosition = new GeneratorPosition(-1, 0);`
ItemsChangedEventArgs::ItemsChangedEventArgs(CollectionChangedAction action,
                                             GeneratorPosition position,
                                             std::int32_t item_count,
                                             std::int32_t item_ui_count)
    : action_(action)
    , position_(position)
    , oldPosition_(GeneratorPosition(-1, 0))
    , itemCount_(item_count)
    , itemUICount_(item_ui_count)
{
}

// Source: `internal ItemsChangedEventArgs(NotifyCollectionChangedAction action,
//          GeneratorPosition position, GeneratorPosition oldPosition,
//          int itemCount, int itemUICount)`
ItemsChangedEventArgs::ItemsChangedEventArgs(CollectionChangedAction action,
                                             GeneratorPosition position,
                                             GeneratorPosition old_position,
                                             std::int32_t item_count,
                                             std::int32_t item_ui_count)
    : action_(action)
    , position_(position)
    , oldPosition_(old_position)
    , itemCount_(item_count)
    , itemUICount_(item_ui_count)
{
}

} // namespace vaml
