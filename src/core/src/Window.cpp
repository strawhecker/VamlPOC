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
Window::Window()
{
    // 11j-4: Window now owns its real Window-config DP set (AllowsTransparency /
    // WindowStartupLocation / WindowStyle / Topmost / ResizeMode) + inherits the
    // full UIElement surface (Visibility/Opacity/Margin/alignment) + the S121
    // child machinery. The content child slot is plain member state, not a DP.
    ensure_window_properties_registered();
}

VAML_CORE_EXPORT
void Window::set_content(std::unique_ptr<UIElement> child)
{
    // WPF-faithful single-content slot (NOT a panel list): a Window hosts
    // EXACTLY ONE content child. Replace any prior content.
    if (!child)
    {
        InvalidateMeasure();
        InvalidateArrange();
        return;
    }

    // Detach + destroy the prior content child (the parent OWNS its children:
    // remove_child detaches + destroys + clears the S041 scope edge). The
    // [[nodiscard]] size_t return is consumed.
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;

    // Adopt the new content child: TRANSFER ownership into the Window's visual-
    // children list (the S121 attach path wires the parent link + the S041
    // inheritance-scope edge). content_ is a NON-OWNING observer into that list
    // (kept alive by the parent), so there is exactly ONE ownership edge.
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
UIElement* Window::content() const noexcept
{
    return content_;
}

VAML_CORE_EXPORT
Size Window::MeasureOverride(const Size& available)
{
    // The S440 real Window algorithm: a Window sizes to its single content
    // child within the offered box. Measure the content (if present) at the
    // offered bounds and report its desired size.
    if (content_)
    {
        content_->Measure(available);
        return content_->desired_size();
    }
    return Size{ 0.0f, 0.0f };
}

VAML_CORE_EXPORT
vaml::Size Window::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange slot from the anchor + the ink; return the
    // ink (== slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    // The S440 real Window algorithm: arrange the single content child to FILL
    // the Window's final rect (implicit single-child layout). The base clip
    // (LayoutSlot clip_to_bounds) clips content to the window box.
    if (content_)
    {
        content_->Arrange(finalSlot);
    }
    return finalSize;
}

VAML_CORE_EXPORT
bool Window::raise_loaded()
{
    // S463 — the Window Loaded lifecycle event (Bubbling, source==this). A
    // handler may set handled=true to stop the route.
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::LoadedEvent(), args);
    return args.handled;
}

VAML_CORE_EXPORT
bool Window::raise_closing()
{
    // S463 — the Window Closing lifecycle event (Bubbling, source==this).
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::ClosingEvent(), args);
    return args.handled;
}

} // namespace vaml
