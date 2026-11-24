// S1501-A — out-of-line bodies for the value type declared in
// vaml/core/IItemContainerGenerator.h (WPF
// Primitives\IItemContainerGenerator.cs). The interface itself has no body;
// only GeneratorPosition's three non-constexpr members live here.

#include "vaml/core/IItemContainerGenerator.h"

namespace vaml {

// IItemContainerGenerator.cs — `public override int GetHashCode() { return
// _index + 29 * _offset; }`. The C# return type is int; the C++ signature is
// size_t (hash domain), and the VALUE is the source int expression, so a
// negative Index (-1, the fictitious-element sentinel) keeps its C#-observable
// bit pattern through the cast.
std::size_t GeneratorPosition::get_hash_code() const noexcept
{
    const std::int32_t hash = index_ + 29 * offset_;
    return static_cast<std::size_t>(hash);
}

// IItemContainerGenerator.cs — `public override string ToString() { return
// "GeneratorPosition (" + _index + "," + _offset + ")"; }` — two spaces before
// the paren, no space after the comma. Reproduced byte for byte because tests
// and diagnostics may assert on it.
std::string GeneratorPosition::to_string() const
{
    return "GeneratorPosition (" + std::to_string(index_) + "," +
           std::to_string(offset_) + ")";
}

} // namespace vaml
