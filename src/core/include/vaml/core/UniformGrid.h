#pragma once
// S1501 (dep:S1500) — UniformGrid, the WPF uniform-cell panel, authored in its
// OWN header (one WPF *.cs file = one C++ .h/.cpp pair). Source of truth:
// PresentationFramework\System\Windows\Controls\Primitives\UniformGrid.cs
// (310 lines). UniformGrid was ABSENT from VAML entirely before this step.
//
// WPF declaration (UniformGrid.cs:17-22):
//   namespace System.Windows.Controls.Primitives
//   public class UniformGrid : Panel
// NOT sealed, and its base is Panel — not FrameworkElement.
//
// Three dependency properties, every one AffectsMeasure with a `>= 0` validator
// (ValidateFirstColumn :73-76, ValidateColumns :103-106, ValidateRows :133-136):
//   FirstColumnProperty  int, default 0   (UniformGrid.cs:63-71)
//   ColumnsProperty      int, default 0   (:93-101)
//   RowsProperty         int, default 0   (:123-131)
// A zero axis means AUTO — UpdateComputedValues derives it (:244-302).

#include "vaml/core/Panel.h" // WPF: UniformGrid : Panel (UniformGrid.cs:22)

#include <cstdint>
#include <memory>

namespace vaml {

namespace detail {
void ensure_uniformgrid_properties_registered();
} // namespace detail

class VAML_CORE_EXPORT UniformGrid : public Panel
{
public:
    #include "vaml/core/generated/property/ids_UniformGrid.inc"
    UniformGrid();

    // --- FirstColumn (UniformGrid.cs:54-76) -------------------------------
    [[nodiscard]] SetResult set_first_column(std::int32_t value);
    [[nodiscard]] std::int32_t first_column() const;
    [[nodiscard]] static const DependencyProperty& first_column_property();

    // --- Columns (UniformGrid.cs:84-106) ---------------------------------
    [[nodiscard]] SetResult set_columns(std::int32_t value);
    [[nodiscard]] std::int32_t columns() const;
    [[nodiscard]] static const DependencyProperty& columns_property();

    // --- Rows (UniformGrid.cs:114-136) -----------------------------------
    [[nodiscard]] SetResult set_rows(std::int32_t value);
    [[nodiscard]] std::int32_t rows() const;
    [[nodiscard]] static const DependencyProperty& rows_property();

    // Test-facing mirrors of the private WPF fields (:306-307) so the derived
    // row/column count the algorithm computed is observable.
    [[nodiscard]] std::int32_t computed_rows() const noexcept { return rows_; }
    [[nodiscard]] std::int32_t computed_columns() const noexcept { return columns_; }

protected:
    // UniformGrid.cs:161-190 / :199-225.
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    // UniformGrid.cs:244-302 — the auto-axis derivation. NOTE: it WRITES the
    // FirstColumn DP (`if (FirstColumn >= _columns) FirstColumn = 0;`, :254) —
    // a DP write from inside Measure, preserved exactly.
    void update_computed_values();

    // UniformGrid.cs:306-307.
    std::int32_t rows_    = 0;
    std::int32_t columns_ = 0;
};

} // namespace vaml
