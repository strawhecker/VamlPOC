#pragma once
// VAML IAddChild — WPF System.Windows.Markup.IAddChild (1:1).
// Ground truth: E:\GitRepos\wpf\...\PresentationFramework\System\Windows\Markup\IAddChild.cs
//   void AddChild(object value);
//   void AddText(string text);
//
// Mapping (established VAML conventions, not guessed):
//   object -> vaml::Value  (precedent: ICommandSource source_command_parameter,
//                           WPF `object CommandParameter` -> vaml::Value)
//   string -> std::string  (VAML string convention; e.g. DocumentViewerBase::set_document)
//
// S1505(a) — interface layer for the text/document family (TextBox, FlowDocument,
// FlowDocumentScrollViewer, List, Table, ...). Replaces the comment-only
// "WPF IAddChild behavior" references present today.

#include "vaml/core/Value.h"
#include "vaml/core/export.h"

#include <string>

namespace vaml
{

// WPF System.Windows.Markup.IAddChild.
class VAML_CORE_EXPORT IAddChild
{
public:
    virtual ~IAddChild() = default;

    // WPF IAddChild.AddChild(object value) — adds a child content node.
    virtual void add_child(vaml::Value value) = 0;

    // WPF IAddChild.AddText(string text) — adds a text run to the content.
    virtual void add_text(const std::string& text) = 0;
};

} // namespace vaml
