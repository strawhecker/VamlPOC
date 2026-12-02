#pragma once
// VAML IUriContext — WPF System.Windows.Markup.IUriContext (1:1).
// Ground truth: E:\GitRepos\wpf\...\PresentationFramework\System\Windows\Markup\IUriContext.cs
//   public interface IUriContext
//   {
//       Uri BaseUri { get; set; }
//   }
//
// System.Uri -> vaml::Uri. vaml::Uri is the source-faithful translation of BCL
// System.Uri (dotnet/runtime E:\GitRepos\runtime). It is forward-declared here so
// this interface is complete-by-reference; the vaml::Uri pair is authored in the
// Value/foundation increment with a binding NO-GAP (it is a real BCL class, not a
// stub): the only consumers in this family are Hyperlink (IUriContext) and the
// XAML base-uri plumbing.
//
// S1505(a) — interface layer. Implemented by Hyperlink (Hyperlink : Span,
// ICommandSource, IUriContext — source-verified Hyperlink.cs:27).

#include "vaml/core/export.h"

namespace vaml
{

class Uri;  // vaml::Uri — BCL System.Uri translation (foundation increment)

// WPF System.Windows.Markup.IUriContext.
class VAML_CORE_EXPORT IUriContext
{
public:
    virtual ~IUriContext() = default;

    // WPF IUriContext.BaseUri { get; set; } (Uri).
    [[nodiscard]] virtual const ::vaml::Uri& base_uri() const = 0;
    virtual void set_base_uri(const ::vaml::Uri& base_uri) = 0;
};

} // namespace vaml
