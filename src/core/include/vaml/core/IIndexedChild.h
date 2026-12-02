#pragma once
// VAML IIndexedChild<TParent> — WPF System.Windows.Documents.IIndexedChild<TParent> (1:1).
// Ground truth: E:\GitRepos\wpf\...\PresentationFramework\System\Windows\Documents\IIndexedChild.cs
//   internal interface IIndexedChild<TParent>
//   {
//       int     Index  { get; }
//       TParent Parent { get; }
//       void    OnParentChanged(TParent parent);
//   }
//
// The generic parameter is the PARENT CONTAINER type, not IIndexedChild<T>:
//   TableCell    : IIndexedChild<TableRow>
//   TableRow     : IIndexedChild<TableRowGroup>
//   TableRowGroup: IIndexedChild<Table>
//   TableColumn  : IIndexedChild<Table>
// (source-verified). TParent is a class-type, so pointers are used for the
// incomplete-at-declaration parent reference.
//
// S1505(a) — interface layer for the Table family.

namespace vaml
{

// WPF System.Windows.Documents.IIndexedChild<TParent>.
template <typename TParent>
class IIndexedChild
{
public:
    virtual ~IIndexedChild() = default;

    // WPF IIndexedChild<TParent>.Index { get; } (int).
    [[nodiscard]] virtual int index() const = 0;

    // WPF IIndexedChild<TParent>.Parent { get; } (TParent).
    [[nodiscard]] virtual TParent* parent() const = 0;

    // WPF IIndexedChild<TParent>.OnParentChanged(TParent parent).
    virtual void on_parent_changed(TParent* parent) = 0;
};

} // namespace vaml
