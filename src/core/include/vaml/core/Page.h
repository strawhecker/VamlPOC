#pragma once
// S1500 — per-class header for Page (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ===========================================================================
// DOCUMENT / FRAME CONTROLS (S555, dep:S554). Page, Frame (ContentControl
// source/navigation surface, closing the S11j6 StartupUri navigation NO-GAP),
// DocumentViewer/DocumentViewerBase + FlowDocumentReader/
// FlowDocumentScrollViewer (+ SinglePageViewer). Real + tested; document-flow/
// text rendering depth bounded per the S649/11k-11 control-material
// continuation (recorded NO-GAP not silent). StartupUri NAVIGATION (11j-6)
// resolved here.
// ===========================================================================
class VAML_CORE_EXPORT Page final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Page.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Page) }; }
    Page();
    [[nodiscard]] SetResult set_content(std::string value);
    [[nodiscard]] std::string content() const;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

} // namespace vaml
