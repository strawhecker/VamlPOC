#pragma once
// S1501-A — translated 1:1 from ONE WPF source file:
//   E:\GitRepos\wpf\src\Microsoft.DotNet.Wpf\src\PresentationFramework\System\
//   Windows\Controls\Primitives\IRecyclingItemContainerGenerator.cs
//
// SOURCE (1 member, verbatim):
//   public interface IRecyclingItemContainerGenerator : IItemContainerGenerator
//   {
//       void Recycle(GeneratorPosition position, int count);
//   }
//
// The recycling generator is the CONTAINER-RECYCLING contract: instead of
// destroying the containers at `position`, hand them back for reuse by a later
// GenerateNext. That is why the parameter is a GeneratorPosition + count (the
// same addressing as Remove, :8 of IItemContainerGenerator) and not a container
// pointer: recycling is POSITIONAL, symmetric with removal.
//
// STRIPPED (threading rule): none. GC PLUMBING: none.

#include "vaml/core/IItemContainerGenerator.h"
#include "vaml/core/export.h"

#include <cstdint>

namespace vaml {

class VAML_CORE_EXPORT IRecyclingItemContainerGenerator : public IItemContainerGenerator
{
public:
    ~IRecyclingItemContainerGenerator() override = default;

    // void Recycle(GeneratorPosition position, int count);
    virtual void recycle(GeneratorPosition position, std::int32_t count) = 0;
};

} // namespace vaml
