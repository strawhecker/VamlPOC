#pragma once
// S1500 — per-class header for GroupBox (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/HeaderedContentControl.h" // S1582 C — WPF `GroupBox : HeaderedContentControl` base-fidelity re-base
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


// GroupBox / Expander — REAL header+content containers (S485).
//   - GroupBox: a bordered group with a Header (String) + a single content
//     child. Classifier -> Solid + Border.
//   - Expander: a header + expandable content, with IsExpanded (Int32 bool,
//     WPF-faithful). Classifier -> Solid (the expand chevron = S649).
class VAML_CORE_EXPORT GroupBox final : public HeaderedContentControl
{
public:
    #include "vaml/core/generated/property/ids_GroupBox.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::GroupBox) }; }
    GroupBox();

    [[nodiscard]] SetResult set_header(std::string value);
    [[nodiscard]] std::string header() const;
    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

} // namespace vaml
