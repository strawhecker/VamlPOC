#pragma once
// S1500 — per-class header for DataGridColumn (segmented from Element.h).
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


// DataGrid — REAL control (S494). A NATIVE VAML analog (NOT a 3rd-party clone):
// ItemsSource/Items + the typed DataGrid*Column set + the editing/selection
// surface (CurrentCell, SelectionUnit, IsReadOnly) + the header/grid-lines
// rendering. classify -> the list/grid fill (Solid).
class VAML_CORE_EXPORT DataGridColumn
{
public:
    // The column kind (TextColumn / CheckBoxColumn / ComboBoxColumn /
    // TemplateColumn). Header is the column header text; Width is the column
    // track width.
    enum class Kind : std::uint8_t
    {
        Text        = 0,
        CheckBox    = 1,
        ComboBox    = 2,
        Template    = 3,
    };

    DataGridColumn() = default;
    DataGridColumn(Kind k, std::string header, float width)
        : kind_(k), header_(std::move(header)), width_(width) {}

    [[nodiscard]] Kind kind() const noexcept { return kind_; }
    [[nodiscard]] const std::string& header() const noexcept { return header_; }
    [[nodiscard]] float width() const noexcept { return width_; }
    void set_width(float w) noexcept { width_ = w; }

private:
    Kind        kind_   = Kind::Text;
    std::string header_ = {};
    float       width_  = 100.0f;
};

} // namespace vaml
