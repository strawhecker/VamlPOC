#pragma once

// 1:1 translation of WPF
//   PresentationCore/System/Windows/Documents/IDocumentPaginatorSource.cs
// namespace System.Windows.Documents
//
// Implemented by elements that support paginated layout of their content.

#include "vaml/core/export.h"

namespace vaml {

class DocumentPaginator;

class VAML_CORE_EXPORT IDocumentPaginatorSource
{
public:
    virtual ~IDocumentPaginatorSource() = default;

    // IDocumentPaginatorSource.DocumentPaginator { get; }
    [[nodiscard]] virtual DocumentPaginator* document_paginator() const = 0;
};

} // namespace vaml
