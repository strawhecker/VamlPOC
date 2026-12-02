#pragma once
// VAML IServiceProvider — BCL System.IServiceProvider (1:1).
// Ground truth: E:\GitRepos\runtime\...\system\iserviceprovider.cs  (dotnet/runtime)
//   public interface IServiceProvider
//   {
//       object? GetService(Type serviceType);
//   }
//
// Mapping (established VAML convention — NOT guessed):
//   System.Type -> vaml::DependencyObjectType  (a type IS an OwnerID; see
//                   DependencyObjectType.h — the single type authority derived from
//                   the generated owner graph `parent_of`/`owner_name_of`).
//   object      -> vaml::Value                 (precedent: ICommandSource)
//
// NOTE ON INTERFACE SERVICE KEYS: for a *class* key, `DependencyObjectType::FromId(
// OwnerIDS::X)` is exact. Where the WPF source passes a genuinely *interface* key
// (e.g. typeof(ITextView)), an interface-token is introduced at the consuming
// call site — resolved by reading that call site, per contract, not stubbed here.
//
// S1505(a) — service-provider surface used by IAddChild/IServiceProvider-bearing
// content types (FlowDocument, DocumentViewerBase, FlowDocumentScrollViewer).

#include "vaml/core/DependencyObjectType.h"
#include "vaml/core/Value.h"
#include "vaml/core/export.h"

namespace vaml
{

// BCL System.IServiceProvider.
class VAML_CORE_EXPORT IServiceProvider
{
public:
    virtual ~IServiceProvider() = default;

    // WPF/BCL IServiceProvider.GetService(Type serviceType) -> object.
    [[nodiscard]] virtual vaml::Value get_service(
        const DependencyObjectType& service_type) const = 0;
};

} // namespace vaml
