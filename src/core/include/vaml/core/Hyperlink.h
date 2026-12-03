// Hyperlink -- a clickable inline (WPF Documents\Hyperlink.cs,
//   public class Hyperlink : Span, ICommandSource, IUriContext).
//
// S1586: a REAL content-model type with the source-exact base chain
// Hyperlink : Span : Inline : TextElement. It owns no dependency property of
// its own, which is exactly why it needs its own element-type id (a DP-less
// class must not be collapsed onto its DP-owning ancestor).
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Span.h"

#include <string>
#include <utility>

namespace vaml {

class Hyperlink : public Span
{
public:
    Hyperlink() = default;

    // IUriContext.UriBase (Hyperlink.cs: ICommandSource + IUriContext).
    const std::string& uri_base() const { return uri_base_; }
    void set_uri_base(std::string value) { uri_base_ = std::move(value); }

    // The navigate target (Hyperlink.NavigateUri).
    const std::string& navigate_uri() const { return navigate_uri_; }
    void set_navigate_uri(std::string value) { navigate_uri_ = std::move(value); }

private:
    std::string uri_base_;
    std::string navigate_uri_;
};

} // namespace vaml
