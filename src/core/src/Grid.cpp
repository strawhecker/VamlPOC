#include "vaml/core/Element.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/Element.h"
#include "vaml/core/ControlTemplate.h"   // S364/S365 — the Button's default template + visual states
#include "vaml/core/ContentPresenter.h"  // S500 — the per-item ContentPresenter host
#include "vaml/core/DataTemplate.h"      // S500 — the authored per-item DataTemplate
#include "vaml/core/Scaffolding.h"       // S550 — derived-base + scaffolding types (item/header/presenter/panel)
#include "vaml/core/EventTriggerBehavior.h" // S502 — the interactivity EventTrigger (authorable element)
#include "vaml/core/InvokeCommandAction.h"  // S502 — the InvokeCommandAction (authorable element)
#include "vaml/core/BindingExpression.h" // S500 — per-item live binding intents
#include "vaml/core/Brush.h"             // S453 — SolidColorBrush (authored resource type)
#include "vaml/core/VectorDrawing.h"     // 11k-4 — the vector/drawing/geometry resource types
#include "vaml/core/Viewport3D.h"        // 11n-5 — the 3D scene root + camera family
#include "vaml/core/Geometry3D.h"        // 11n-5 — Geometry3D / MeshGeometry3D
#include "vaml/core/Model3D.h"           // 11n-5 — Model3D / GeometryModel3D / Model3DGroup
#include "vaml/core/Visual3D.h"          // 11n-5 — Visual3D / ModelVisual3D
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/FocusManager.h"      // S325/S402 — KeyCode (the TextBox edits on)
#include "vaml/core/Geometry.h"
#include "vaml/core/GridLength.h"
#include "vaml/core/LayoutSlot.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/ResourceDictionary.h" // 11j-2 — ResourceDictionaryHolder owns a ResourceDictionary
#include "vaml/core/RoutedEvent.h"       // S320/S321 — ClickEvent (the Button's routed event)
#include "vaml/core/Style.h"             // S453/S454 — Style (authored resource type)
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
Grid::Grid()
    : rows_{ RowDefinition{} } // one implicit Auto row
    , cols_{ ColumnDefinition{} } // one implicit Auto column
{
    ensure_grid_properties_registered();
}

VAML_CORE_EXPORT
Grid::~Grid() = default;

VAML_CORE_EXPORT
void Grid::set_row_definitions(std::vector<RowDefinition> rows_in)
{
    rows_ = std::move(rows_in);
    // Empty definition list collapses to the single implicit Auto row.
    if (rows_.empty())
    {
        rows_.emplace_back();
    }
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
void Grid::set_column_definitions(std::vector<ColumnDefinition> cols_in)
{
    cols_ = std::move(cols_in);
    if (cols_.empty())
    {
        cols_.emplace_back();
    }
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
const std::vector<RowDefinition>& Grid::row_definitions() const noexcept
{
    return rows_;
}

VAML_CORE_EXPORT
const std::vector<ColumnDefinition>& Grid::column_definitions() const noexcept
{
    return cols_;
}

VAML_CORE_EXPORT
SetResult Grid::set_row(DependencyObject& obj, std::int32_t value)
{
    // Value rides the Int32 path on the attached name (S043 attached-aware:
    // the key is owned by Grid, stored on `obj`).
    return obj.Set(PropertyId::of("Row","Grid"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Grid::row(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("Row","Grid")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult Grid::set_column(DependencyObject& obj, std::int32_t value)
{
    return obj.Set(PropertyId::of("Column","Grid"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Grid::column(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("Column","Grid")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult Grid::set_row_span(DependencyObject& obj, std::int32_t value)
{
    return obj.Set(PropertyId::of("RowSpan","Grid"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Grid::row_span(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("RowSpan","Grid")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult Grid::set_column_span(DependencyObject& obj, std::int32_t value)
{
    return obj.Set(PropertyId::of("ColumnSpan","Grid"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Grid::column_span(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("ColumnSpan","Grid")).get<std::int32_t>();
}

VAML_CORE_EXPORT
Size Grid::MeasureOverride(const Size& available)
{
    const std::size_t nRows = rows_.size();
    const std::size_t nCols = cols_.size();

    // First measure pass: content-based offer (unbounded width, finite height)
    // so desired extents reflect content (S123 infinity-aware).
    for (std::size_t i = 0; i < child_count(); ++i)
    {
        UIElement* c = child_at(i);
        c->Measure(Size{ Size::Infinite().width, available.height });
    }

    const GridTrackResolution res =
        resolve_grid_with_spans(*this, nRows, nCols, available.width, available.height);

    // Second pass: re-measure ONLY dirty children at their resolved MERGED cell
    // slot (S128 dirty-respect; a Stretch child fills its whole spanned cell).
    for (std::size_t i = 0; i < child_count(); ++i)
    {
        UIElement* c = child_at(i);
        
        const std::size_t col = static_cast<std::size_t>(
            std::min<std::int32_t>(std::max(Grid::column(*c), 0), static_cast<std::int32_t>(nCols) - 1));
        const std::size_t r = static_cast<std::size_t>(
            std::min<std::int32_t>(std::max(Grid::row(*c), 0), static_cast<std::int32_t>(nRows) - 1));
        // Merged (spanned) cell extent: sum of the resolved tracks the child's
        // span covers.
        const std::int32_t cspanRaw = std::max<std::int32_t>(Grid::column_span(*c), 1);
        const std::int32_t rspanRaw = std::max<std::int32_t>(Grid::row_span(*c), 1);
        const std::size_t cspan = static_cast<std::size_t>(
            std::min<std::int32_t>(cspanRaw, static_cast<std::int32_t>(nCols) - static_cast<std::int32_t>(col)));
        const std::size_t rspan = static_cast<std::size_t>(
            std::min<std::int32_t>(rspanRaw, static_cast<std::int32_t>(nRows) - static_cast<std::int32_t>(r)));

        float mergedW = 0.0f;
        float mergedH = 0.0f;
        for (std::size_t k = col; k < col + cspan; ++k)
        {
            mergedW += res.col[k];
        }
        for (std::size_t k = r; k < r + rspan; ++k)
        {
            mergedH += res.row[k];
        }
        c->Measure(Size{ mergedW, mergedH });
    }

    // Panel DesiredSize = Σ(non-star resolved) + Σ(star content-minima) on each
    // axis — the content-natural extent (S131 basic scope delivered star=0
    // minimum; S132 upgrades to the star content-minimum, NO-GAP).
    float desiredW = 0.0f;
    float desiredH = 0.0f;
    for (std::size_t c = 0; c < nCols; ++c)
    {
        if (cols_[c].width.unitType != GridUnitType::Star)
        {
            desiredW += res.col[c];
        }
        else
        {
            desiredW += res.starMinCol[c];
        }
    }
    for (std::size_t r = 0; r < nRows; ++r)
    {
        if (rows_[r].height.unitType != GridUnitType::Star)
        {
            desiredH += res.row[r];
        }
        else
        {
            desiredH += res.starMinRow[r];
        }
    }
    desiredW = std::max(0.0f, desiredW);
    desiredH = std::max(0.0f, desiredH);

    // The panel's own desired extent (the natural). Compute_measured_desired
    // (parent Measure finalizes with alignment/margin) turns this into the
    // returned DesiredSize, so return the natural content extent here.
    return Size{ desiredW, desiredH };
}

VAML_CORE_EXPORT
vaml::Size Grid::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    const std::size_t nRows = rows_.size();
    const std::size_t nCols = cols_.size();

    const GridTrackResolution res =
        resolve_grid_with_spans(*this, nRows, nCols, finalSlot.width, finalSlot.height);

    // Cell origins: cumulative track sums from the slot origin.
    std::vector<float> colX(nCols + 1, finalSlot.x);
    std::vector<float> rowY(nRows + 1, finalSlot.y);
    for (std::size_t c = 0; c < nCols; ++c)
    {
        colX[c + 1] = colX[c] + res.col[c];
    }
    for (std::size_t r = 0; r < nRows; ++r)
    {
        rowY[r + 1] = rowY[r] + res.row[r];
    }

    for (std::size_t i = 0; i < child_count(); ++i)
    {
        UIElement* c = child_at(i);
        const std::size_t col = static_cast<std::size_t>(
            std::min<std::int32_t>(std::max(Grid::column(*c), 0), static_cast<std::int32_t>(nCols) - 1));
        const std::size_t r = static_cast<std::size_t>(
            std::min<std::int32_t>(std::max(Grid::row(*c), 0), static_cast<std::int32_t>(nRows) - 1));
        const std::int32_t cspanRaw = std::max<std::int32_t>(Grid::column_span(*c), 1);
        const std::int32_t rspanRaw = std::max<std::int32_t>(Grid::row_span(*c), 1);
        const std::size_t cspan = static_cast<std::size_t>(
            std::min<std::int32_t>(cspanRaw, static_cast<std::int32_t>(nCols) - static_cast<std::int32_t>(col)));
        const std::size_t rspan = static_cast<std::size_t>(
            std::min<std::int32_t>(rspanRaw, static_cast<std::int32_t>(nRows) - static_cast<std::int32_t>(r)));

        // Merged span rect: anchor origin + Σ spanned track extents.
        const Rect cell{
            colX[col],
            rowY[r],
            colX[col + cspan] - colX[col],
            rowY[r + rspan] - rowY[r],
        };
        c->Arrange(cell);
    }
    return finalSize;
}

} // namespace vaml
