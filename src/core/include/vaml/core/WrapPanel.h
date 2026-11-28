#pragma once
// S1500 - per-class header for WrapPanel (segmented from Element.h).
// S1580_1.0 - WPF-faithful WrapPanel remediation. The invented wrap-direction
// scaffolding is RETIRED (no WPF member); the REAL WPF DP set is authored:
//   * Orientation  - StackPanel.OrientationProperty.AddOwner(typeof(WrapPanel),
//                    new FrameworkPropertyMetadata(Orientation.Horizontal,
//                    AffectsMeasure, OnOrientationChanged))  WrapPanel.cs:132-138
//   * ItemWidth    - Register("ItemWidth", typeof(double), typeof(WrapPanel),
//   * ItemHeight     new FrameworkPropertyMetadata(Double.NaN, AffectsMeasure),
//                    new ValidateValueCallback(IsWidthHeightValid))  WrapPanel.cs:74-127
// MeasureOverride / ArrangeOverride mirror WrapPanel.cs:210-350 (UV-size line
// packing + arrangeLine, honoring ItemWidth/ItemHeight per layout slot).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h"
#include "vaml/core/GridLength.h"
#include "vaml/core/TextLayout.h"
#include "vaml/core/UIElement.h"
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/Panel.h" // S1501 - WPF: `public class WrapPanel : Panel` (WrapPanel.cs:22)
#include "vaml/core/ICommand.h"
#include "vaml/core/ICommandSource.h"
#include "vaml/core/Value.h"
#include "vaml/core/StickyNote.h"
#include "vaml/core/generated/OwnerIds.h" // OwnerIDS (per-owner metadata resolution)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {

// WrapPanel - REAL panel control (WPF WrapPanel.cs). Flows children along the
// Orientation axis (Horizontal: left-to-right rows; Vertical: top-to-bottom
// columns), wrapping when the constraint/finalSize is exceeded. Measure packs
// children in UV space at childConstraint = (ItemWidth|constraint.Width,
// ItemHeight|constraint.Height) (WrapPanel.cs:220-232); Arrange re-packs and
// places each child via arrangeLine (WrapPanel.cs:329-350). ItemWidth/ItemHeight
// reserve each child's layout partition; NaN means "use the child DesiredSize".
class VAML_CORE_EXPORT WrapPanel : public Panel
{
public:
    #include "vaml/core/generated/property/ids_WrapPanel.inc"
    WrapPanel();

    // --- WPF WrapPanel DPs (WrapPanel.cs:74-162) --------------------------
    // Orientation: AddOwner of StackPanel.OrientationProperty (Horizontal,
    // AffectsMeasure, OnOrientationChanged) - WrapPanel.cs:132-138.
    // ItemWidth/ItemHeight: double, NaN, AffectsMeasure, IsWidthHeightValid -
    // WrapPanel.cs:74-127.
    [[nodiscard]] SetResult set_orientation(Orientation o);
    [[nodiscard]] Orientation orientation() const;
    [[nodiscard]] SetResult set_item_width(double width);
    [[nodiscard]] double item_width() const;
    [[nodiscard]] SetResult set_item_height(double height);
    [[nodiscard]] double item_height() const;

    // S1580_1.0 - the object's owner type, so Get resolves per-owner metadata
    // (Orientation default Horizontal via the AddOwner override installed by
    // PropertyAddOwnerBindings). WPF: WrapPanel has its own DependencyObjectType.
    [[nodiscard]] OwnerID owner_type_id() const noexcept override;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    // WrapPanel.cs:329-350 - arrange one packed line [start,end) at V=v.
    void arrange_line(float v, float lineV, std::size_t start, std::size_t end,
                      bool useItemU, float itemU);
};

} // namespace vaml