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
RichTextBox::RichTextBox()
{
    ensure_richtextbox_properties_registered();
}

VAML_CORE_EXPORT
void RichTextBox::set_document(std::unique_ptr<FlowDocument> doc)
{
    // The S440/S649 single-content slot (generalized at 11k-11): a RichTextBox
    // hosts EXACTLY ONE FlowDocument (its Document). Replace any prior.
    doc_ = std::move(doc);
    docObserver_ = doc_.get();
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
FlowDocument* RichTextBox::document() const noexcept
{
    return docObserver_;
}

VAML_CORE_EXPORT
SetResult RichTextBox::set_text(std::string value)
{
    const SetResult r = Set(PropertyId::of("Text","RichTextBox"), Value::String(std::move(value)));
    if (r == vaml::SetResult::APPLIED)
    {
        // A real Text change fires the TextChanged notification (TextBoxBase
        // surface) — mirrors the S402/S463 TextBox TextChanged.
        onTextChanged_.fire();
        vaml::RoutedEventArgs args;
        args.source = this;
        args.originalSource = this;
        RaiseEvent(vaml::TextChangedEvent(), args);
    }
    return r;
}

VAML_CORE_EXPORT
std::string RichTextBox::text() const
{
    return Get(PropertyId::of("Text","RichTextBox")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult RichTextBox::set_accepts_return(bool value)
{
    return Set(PropertyId::of("AcceptsReturn","RichTextBox"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool RichTextBox::accepts_return() const
{
    return Get(PropertyId::of("AcceptsReturn","RichTextBox")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult RichTextBox::set_is_read_only(bool value)
{
    return Set(PropertyId::of("IsReadOnly","RichTextBox"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool RichTextBox::is_read_only() const
{
    return Get(PropertyId::of("IsReadOnly","RichTextBox")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult RichTextBox::set_is_document_enabled(bool value)
{
    return Set(PropertyId::of("IsDocumentEnabled","RichTextBox"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool RichTextBox::is_document_enabled() const
{
    return Get(PropertyId::of("IsDocumentEnabled","RichTextBox")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult RichTextBox::set_max_length(std::int32_t value)
{
    return Set(PropertyId::of("MaxLength","RichTextBox"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t RichTextBox::max_length() const
{
    return Get(PropertyId::of("MaxLength","RichTextBox")).get<std::int32_t>();
}

VAML_CORE_EXPORT
Size RichTextBox::MeasureOverride(const Size& available)
{
    // 11k_12 real RichTextBox algorithm: the default edit-field box (the
    // TextBox precedent); the S123 finalizer applies the stretch-vs-wrap. The
    // rendered chrome is the vulkan classifier (Solid); the document text via
    // the SDF glyph path is the S409_1/S400 render lane (recorded NO-GAP).
    const float fs = static_cast<float>(Get(PropertyId::of("FontSize", "Control")).get<double>());
    const float lineH = 1.2f * fs;
    // A single-paragraph "glyph box" basis: the Document's text height estimate
    // (the flow measure — the RichTextBox sizes to its content lines).
    float contentH = lineH;
    if (docObserver_)
    {
        // The document's block text: a simple line-count estimate from the
        // ordered blocks (Paragraphs of Runs) — the flow measure basis.
        std::size_t lines = 0;
        for (std::size_t b = 0; b < docObserver_->blocks().size(); ++b)
        {
            ++lines; // each block is at least one line
            const Block* blk = docObserver_->blocks()[b].get();
            if (const Paragraph* p = dynamic_cast<const Paragraph*>(blk))
            {
                if (!p->inlines().empty())
                {
                    ++lines; // inlines count toward the block's line span
                }
            }
        }
        contentH = lineH * static_cast<float>(std::max<std::size_t>(lines, 1));
    }
    else if (!text().empty())
    {
        contentH = lineH;
    }
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width
                                           : (text().empty() ? 200.0f : 200.0f);
    const float h = std::max(contentH, lineH);
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
