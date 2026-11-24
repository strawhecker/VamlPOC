// S1501 (dep:S1500) — UniformGrid implementation, translated literally from
// PresentationFramework\System\Windows\Controls\Primitives\UniformGrid.cs.
// The four source quirks preserved verbatim (they are observable):
//   * Arrange uses `xBound = arrangeSize.Width - 1.0` (:203) — the strict
//     comparison means a child exactly at the right edge wraps.
//   * `childBounds.X += childBounds.Width * FirstColumn` is applied ONCE,
//     before the loop (:205), and the wrap resets X to 0 (:219).
//   * a Collapsed child IS arranged but does NOT advance the cell (:213-221).
//   * UpdateComputedValues WRITES the FirstColumn DP when
//     `FirstColumn >= _columns` (:254).

#include "vaml/core/UniformGrid.h"

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Value.h"

#include <cmath>
#include <cstdint>

namespace vaml {

namespace {

bool validate_non_negative(const Value& value)
{
    // UniformGrid.cs:73-76 / :103-106 / :133-136 — `(int)o >= 0`.
    return value.get<std::int32_t>() >= 0;
}

void register_uniformgrid_properties()
{
    // UniformGrid.cs:63-71
    if (DependencyProperty::TryGet("FirstColumn", "UniformGrid") == nullptr)
    {
        (void)DependencyProperty::Register(
            "FirstColumn", ValueType::Int32, "UniformGrid",
            std::move(PropertyMetadata::WithDefault(
                          Value::Int32(0), PropertyFlags::AffectsMeasure))
                .with_validate(&validate_non_negative));
    }
    // UniformGrid.cs:93-101
    if (DependencyProperty::TryGet("Columns", "UniformGrid") == nullptr)
    {
        (void)DependencyProperty::Register(
            "Columns", ValueType::Int32, "UniformGrid",
            std::move(PropertyMetadata::WithDefault(
                          Value::Int32(0), PropertyFlags::AffectsMeasure))
                .with_validate(&validate_non_negative));
    }
    // UniformGrid.cs:123-131
    if (DependencyProperty::TryGet("Rows", "UniformGrid") == nullptr)
    {
        (void)DependencyProperty::Register(
            "Rows", ValueType::Int32, "UniformGrid",
            std::move(PropertyMetadata::WithDefault(
                          Value::Int32(0), PropertyFlags::AffectsMeasure))
                .with_validate(&validate_non_negative));
    }
}

} // namespace

void detail::ensure_uniformgrid_properties_registered()
{
    static bool registered = false;
    if (!registered)
    {
        registered = true;
        register_uniformgrid_properties();
    }
}

UniformGrid::UniformGrid()
{
    detail::ensure_panel_properties_registered();
    detail::ensure_uniformgrid_properties_registered();
}

SetResult UniformGrid::set_first_column(std::int32_t value)
{
    return Set(PropertyId::of("FirstColumn", "UniformGrid"), Value::Int32(value));
}

std::int32_t UniformGrid::first_column() const
{
    return Get(PropertyId::of("FirstColumn", "UniformGrid")).get<std::int32_t>();
}

const DependencyProperty& UniformGrid::first_column_property()
{
    detail::ensure_uniformgrid_properties_registered();
    return DependencyProperty::Get("FirstColumn", "UniformGrid");
}

SetResult UniformGrid::set_columns(std::int32_t value)
{
    return Set(PropertyId::of("Columns", "UniformGrid"), Value::Int32(value));
}

std::int32_t UniformGrid::columns() const
{
    return Get(PropertyId::of("Columns", "UniformGrid")).get<std::int32_t>();
}

const DependencyProperty& UniformGrid::columns_property()
{
    detail::ensure_uniformgrid_properties_registered();
    return DependencyProperty::Get("Columns", "UniformGrid");
}

SetResult UniformGrid::set_rows(std::int32_t value)
{
    return Set(PropertyId::of("Rows", "UniformGrid"), Value::Int32(value));
}

std::int32_t UniformGrid::rows() const
{
    return Get(PropertyId::of("Rows", "UniformGrid")).get<std::int32_t>();
}

const DependencyProperty& UniformGrid::rows_property()
{
    detail::ensure_uniformgrid_properties_registered();
    return DependencyProperty::Get("Rows", "UniformGrid");
}

// UniformGrid.cs:244-302
void UniformGrid::update_computed_values()
{
    // UniformGrid.cs:249-250 — `_columns = Columns; _rows = Rows;`
    columns_ = columns();
    rows_    = rows();

    // UniformGrid.cs:252-256 — `if (FirstColumn >= _columns) { FirstColumn = 0; }`
    if (first_column() >= columns_)
    {
        (void)set_first_column(0);
    }

    if (rows_ == 0 || columns_ == 0)
    {
        std::int32_t non_collapsed_count = 0;
        for (std::size_t i = 0; i < child_count(); ++i)
        {
            const UIElement* child = child_at(i);
            if (child != nullptr && child->visibility() != Visibility::Collapsed)
            {
                ++non_collapsed_count;
            }
        }
        if (non_collapsed_count == 0)
        {
            non_collapsed_count = 1; // UniformGrid.cs:273-276
        }

        if (rows_ == 0)
        {
            if (columns_ > 0)
            {
                // UniformGrid.cs:279-283
                rows_ = (non_collapsed_count + first_column() + (columns_ - 1)) / columns_;
            }
            else
            {
                // UniformGrid.cs:286-293 — the integer square, then ceil.
                rows_ = static_cast<std::int32_t>(std::sqrt(static_cast<double>(non_collapsed_count)));
                if ((rows_ * rows_) < non_collapsed_count)
                {
                    ++rows_;
                }
                columns_ = rows_;
            }
        }
        else if (columns_ == 0)
        {
            // UniformGrid.cs:295-299
            columns_ = (non_collapsed_count + (rows_ - 1)) / rows_;
        }
    }
}

// UniformGrid.cs:161-190
Size UniformGrid::MeasureOverride(const Size& available)
{
    update_computed_values();

    const float child_width  = columns_ > 0 ? available.width / static_cast<float>(columns_) : available.width;
    const float child_height = rows_ > 0 ? available.height / static_cast<float>(rows_) : available.height;

    float max_child_desired_width  = 0.0f;
    float max_child_desired_height = 0.0f;

    for (std::size_t i = 0; i < child_count(); ++i)
    {
        UIElement* child = child_at(i);
        if (child == nullptr)
        {
            continue;
        }
        child->Measure(Size{ child_width, child_height });
        if (child->desired_size().width > max_child_desired_width)
        {
            max_child_desired_width = child->desired_size().width;
        }
        if (child->desired_size().height > max_child_desired_height)
        {
            max_child_desired_height = child->desired_size().height;
        }
    }

    return Size{ max_child_desired_width * static_cast<float>(columns_),
                 max_child_desired_height * static_cast<float>(rows_) };
}

// UniformGrid.cs:199-225
Size UniformGrid::ArrangeOverride(Size finalSize)
{
    const float cell_width  = columns_ > 0 ? finalSize.width / static_cast<float>(columns_) : finalSize.width;
    const float cell_height = rows_ > 0 ? finalSize.height / static_cast<float>(rows_) : finalSize.height;

    const float origin_x = layout_offset().x;
    const float origin_y = layout_offset().y;

    // UniformGrid.cs:201-203
    Rect child_bounds{ origin_x, origin_y, cell_width, cell_height };
    const float x_bound = finalSize.width - 1.0f;

    // UniformGrid.cs:205 — the FirstColumn pre-offset, applied EXACTLY ONCE.
    child_bounds.x += cell_width * static_cast<float>(first_column());

    for (std::size_t i = 0; i < child_count(); ++i)
    {
        UIElement* child = child_at(i);
        if (child == nullptr)
        {
            continue;
        }
        child->Arrange(child_bounds);

        // UniformGrid.cs:213-221 — a Collapsed child is arranged but does not
        // consume the cell.
        if (child->visibility() != Visibility::Collapsed)
        {
            child_bounds.x += cell_width;
            if (child_bounds.x - origin_x >= x_bound)
            {
                child_bounds.y += cell_height;
                // UniformGrid.cs:219 — the wrap resets X to the panel origin.
                child_bounds.x = origin_x;
            }
        }
    }

    return finalSize; // ink == slot
}

} // namespace vaml
