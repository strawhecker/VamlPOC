#pragma once
// VAML IAcceptInsertion — WPF System.Windows.Documents.IAcceptInsertion (1:1).
// Ground truth: E:\GitRepos\wpf\...\PresentationFramework\System\Windows\Documents\IAcceptInsertion.cs
//   internal interface IAcceptInsertion
//   {
//       int    AcceptInsertion(int insertionIndex);
//       void   InsertionDone();
//       object InsertionParent { get; }
//       int    InsertionIndex  { get; }
//   }
//
// Mapping (established VAML conventions):
//   object -> vaml::Value  (precedent: ICommandSource source_command_parameter)
//   int    -> int
//
// S1505(a) — interface layer for the Table family. Implemented by
// Table, TableRowGroup, TableRow (source-verified: those three only).

#include "vaml/core/Value.h"
#include "vaml/core/export.h"

namespace vaml
{

// WPF System.Windows.Documents.IAcceptInsertion.
class VAML_CORE_EXPORT IAcceptInsertion
{
public:
    virtual ~IAcceptInsertion() = default;

    // WPF IAcceptInsertion.AcceptInsertion(int insertionIndex).
    virtual int accept_insertion(int insertion_index) = 0;

    // WPF IAcceptInsertion.InsertionDone().
    virtual void insertion_done() = 0;

    // WPF IAcceptInsertion.InsertionParent { get; } (object).
    [[nodiscard]] virtual vaml::Value insertion_parent() const = 0;

    // WPF IAcceptInsertion.InsertionIndex { get; } (int).
    [[nodiscard]] virtual int insertion_index() const = 0;
};

} // namespace vaml
