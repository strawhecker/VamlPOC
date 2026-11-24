#pragma once
// S1501-A — translated 1:1 from ONE WPF source file:
//   E:\GitRepos\wpf\src\Microsoft.DotNet.Wpf\src\PresentationFramework\System\
//   Windows\Controls\Primitives\ItemsChangedEventArgs.cs
//
// SOURCE SHAPE (verbatim structure):
//   public delegate void ItemsChangedEventHandler(object sender, ItemsChangedEventArgs args);
//
//   public sealed class ItemsChangedEventArgs : EventArgs
//   {
//       private NotifyCollectionChangedAction _action;
//       private GeneratorPosition _position;
//       private GeneratorPosition _oldPosition;
//       private int _itemCount;
//       private int _itemUICount;
//
//       internal ItemsChangedEventArgs(NotifyCollectionChangedAction action,
//                                      GeneratorPosition position,
//                                      int itemCount, int itemUICount);
//       internal ItemsChangedEventArgs(NotifyCollectionChangedAction action,
//                                      GeneratorPosition position,
//                                      GeneratorPosition oldPosition,
//                                      int itemCount, int itemUICount);
//
//       public NotifyCollectionChangedAction Action      { get; }
//       public GeneratorPosition              Position  { get; }
//       public GeneratorPosition              OldPosition { get; }
//       public int                            ItemCount   { get; }
//       public int                            ItemUICount { get; }
//   }
//
// COUNT: 5 fields + 2 ctors + 5 properties + 1 delegate = 13 rows.
//
// NAME MAPPING (recorded, not silent): WPF's `NotifyCollectionChangedAction`
// is spelled `CollectionChangedAction` in VAML (vaml/core/INotifyCollectionChanged.h),
// with the SAME ordinals — Add=0, Remove=1, Replace=2, Move=3, Reset=4 — so the
// action carried by this args type is wire-identical to WPF's.
//
// `: EventArgs` has no VAML analogue (there is no System.EventArgs base in the
// value domain); the observation is recorded here rather than inventing a base
// class WPF does not require of consumers.
//
// STRIPPED (threading rule): none — ItemsChangedEventArgs is pure data and is
// raised synchronously by the generator on the affinity thread. GC PLUMBING:
// none (the WPF `object sender` is the generator instance; VAML's handler type
// carries the args only, and the generator passes itself at the call site).
//
// The 1-arg ctor's `_oldPosition = new GeneratorPosition(-1, 0)` default is a
// REAL source behaviour: a plain Add/Remove has no old position, and consumers
// distinguish that by Index == -1.

#include "vaml/core/INotifyCollectionChanged.h" // CollectionChangedAction (WPF NotifyCollectionChangedAction)
#include "vaml/core/IItemContainerGenerator.h"  // GeneratorPosition
#include "vaml/core/export.h"

#include <cstdint>
#include <functional>

namespace vaml {

// public delegate void ItemsChangedEventHandler(object sender,
//                                               ItemsChangedEventArgs args);
// The WPF `sender` is the ItemContainerGenerator; VAML's std::function carries
// the args and the caller binds the sender at subscription time.
class ItemsChangedEventArgs;

using ItemsChangedEventHandler = std::function<void(ItemsChangedEventArgs&)>;

class VAML_CORE_EXPORT ItemsChangedEventArgs final
{
public:
    // internal ItemsChangedEventArgs(NotifyCollectionChangedAction action,
    //                                GeneratorPosition position,
    //                                int itemCount, int itemUICount);
    ItemsChangedEventArgs(CollectionChangedAction action,
                          GeneratorPosition position,
                          std::int32_t item_count,
                          std::int32_t item_ui_count);

    // internal ItemsChangedEventArgs(NotifyCollectionChangedAction action,
    //                                GeneratorPosition position,
    //                                GeneratorPosition oldPosition,
    //                                int itemCount, int itemUICount);
    ItemsChangedEventArgs(CollectionChangedAction action,
                          GeneratorPosition position,
                          GeneratorPosition old_position,
                          std::int32_t item_count,
                          std::int32_t item_ui_count);

    [[nodiscard]] CollectionChangedAction action() const noexcept { return action_; }
    [[nodiscard]] GeneratorPosition position() const noexcept { return position_; }
    [[nodiscard]] GeneratorPosition old_position() const noexcept { return oldPosition_; }
    [[nodiscard]] std::int32_t item_count() const noexcept { return itemCount_; }
    [[nodiscard]] std::int32_t item_ui_count() const noexcept { return itemUICount_; }

private:
    // The 5 source fields, in source order and with the source names.
    CollectionChangedAction action_;
    GeneratorPosition       position_;
    GeneratorPosition       oldPosition_;
    std::int32_t            itemCount_   = 0;
    std::int32_t            itemUICount_ = 0;
};

} // namespace vaml
