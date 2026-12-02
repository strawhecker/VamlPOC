// TextContainerChangeEventArgs — concrete bodies (WPF TextContainerChangeEventArgs.cs).
#include "vaml/core/TextContainerChangeEventArgs.h"

namespace vaml {

// WPF: 4-arg ctor delegates to the 6-arg ctor with property=null, affectsRenderOnly=false.
TextContainerChangeEventArgs::TextContainerChangeEventArgs(ITextPointer* textPosition, int count,
                                                           int charCount, TextChangeType textChange)
    : TextContainerChangeEventArgs(textPosition, count, charCount, textChange, nullptr, false)
{
}

// TextContainerChangeEventArgs.cs: _textPosition = textPosition.GetFrozenPointer(Forward).
TextContainerChangeEventArgs::TextContainerChangeEventArgs(ITextPointer* textPosition, int count,
                                                           int charCount, TextChangeType textChange,
                                                           DependencyProperty* property,
                                                           bool affectsRenderOnly)
    : count_(count),
      charCount_(charCount),
      textChange_(textChange),
      property_(property),
      affectsRenderOnly_(affectsRenderOnly)
{
    textPosition_.reset(textPosition->GetFrozenPointer(LogicalDirection::Forward));
}

TextContainerChangeEventArgs::~TextContainerChangeEventArgs() = default;

} // namespace vaml
