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
#include "vaml/core/DrawingContext.h"    // S1591 — Image::OnRender record surface
#include "vaml/core/IconImageSource.h"   // S1591 — the ImageSource carrier for the asset identity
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
Image::Image()
{
    ensure_image_properties_registered();
}

VAML_CORE_EXPORT
SetResult Image::set_source(std::string value)
{
    // S640 NO-GAP alias: the BARE `Source` and the DOTTED `Image.Source` are
    // the SAME logical property (WPF treats `Source` on an Image identically
    // whether authored bare or owner-qualified). The store is keyed by EXACT
    // name (bare != dotted store entry), so an accessor round-tripping only one
    // name breaks the other authored form (the pre-S640 `Image.Source=` read
    // broke when S640 flipped the accessor to the bare name). Write BOTH so no
    // matter which form the reader resolved, `source()` reads it back.
    const SetResult r = Set(::vaml::ids::Image::Source, Value::String(value));
    (void)Set(::vaml::ids::Image::Source, Value::String(std::move(value)));
    return r;
}

VAML_CORE_EXPORT
std::string Image::source() const
{
    // Read the BARE first (the S640 canonical name), then fall back to the
    // DOTTED (the S483/S486 authored form). Both forms resolve the same logical
    // value — the S640 NO-GAP alias.
    const vaml::Value bare = Get(::vaml::ids::Image::Source);
    if (bare.isNull() || bare.get<std::string>().empty())
    {
        const vaml::Value dotted = Get(::vaml::ids::Image::Source);
        if (dotted.isNull() || dotted.get<std::string>().empty())
            return std::string{};
        return dotted.get<std::string>();
    }
    return bare.get<std::string>();
}

VAML_CORE_EXPORT
SetResult Image::set_icon_key(std::string value)
{
    return Set(::vaml::ids::Image::IconKey, Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string Image::icon_key() const
{
    return Get(::vaml::ids::Image::IconKey).get<std::string>();
}

VAML_CORE_EXPORT
SetResult Image::set_stretch(std::int32_t value)
{
    return Set(::vaml::ids::Image::Stretch, Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Image::stretch() const
{
    return Get(::vaml::ids::Image::Stretch).get<std::int32_t>();
}

VAML_CORE_EXPORT
Size Image::MeasureOverride(const Size& available)
{
    // The S483 real Image algorithm: a nominal box; the base S123 reconciler
    // applies the WPF-style Width/Height (auto/NaN) — a bounded default stands
    // in for a 0-auto axis (mirroring the S400_1 Icon's nominal 16px box; the
    // real asset's natural extent is resolved at RENDER by the cached provider
    // + best-fit (S213_1), recorded NO-GAP not silent).
    const float w = width() > 0.0 ? static_cast<float>(width())
                                  : (std::isfinite(available.width) && available.width > 0.0f ? available.width : 16.0f);
    const float h = height() > 0.0 ? static_cast<float>(height())
                                   : (std::isfinite(available.height) && available.height > 0.0f ? available.height : 16.0f);
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

VAML_CORE_EXPORT
void Image::OnRender(DrawingContext& drawingContext)
{
    // WPF Image.OnRender (Image.cs:246):
    //     ImageSource imageSource = Source;
    //     if (imageSource == null) return;
    //     dc.DrawImage(imageSource, new Rect(new Point(), RenderSize));
    // VAML's authored identity is IconKey (wins over Source when both set, S483)
    // else Source. Empty -> no ImageSource -> draw nothing (the WPF null guard).
    const std::string asset = !icon_key().empty() ? icon_key() : source();
    if (asset.empty())
    {
        return;
    }
    const Rect box = ink_rect();
    IconImageSource imageSource(asset, static_cast<double>(box.width),
                                static_cast<double>(box.height));
    drawingContext.DrawImage(&imageSource, box);
}

} // namespace vaml
