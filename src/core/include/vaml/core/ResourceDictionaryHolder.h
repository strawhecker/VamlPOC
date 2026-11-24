#pragma once
// S1500 — per-class header for ResourceDictionaryHolder (segmented from Element.h).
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


// ResourceDictionaryHolder — REAL document-root element (11j-2, GAP CLOSE,
// dep:S453). RESOLVES the corpus blocker where a standalone `.xaml` doc is a
// THEME/ICON/DataTemplate RESOURCE file whose root is `<ResourceDictionary>`.
//
// WPF-FAITHFUL (confirmed from the WPF source, ResourceDictionary.cs): WPF's
// `ResourceDictionary` is a PLAIN class (implements IDictionary /
// ISupportInitialize — it is NOT a DependencyObject), and it is the legal root
// of a standalone resource `.xaml`. Our Load API returns
// `std::unique_ptr<DependencyObject>`, so a root RD cannot be returned directly.
// The READ-only DependencyObject host below OWNS the built dictionary — the
// faithful mapping that lets `<ResourceDictionary>` be a loadable ROOT while
// reusing S453's capture (build_resource_dictionary) verbatim. The host is REAL
// + permanent (mirrors the S460 `GradientStopHost` pretscedent — a DependencyObject
// that hosts a non-elementary authored value); it is registered as the element
// name "ResourceDictionary" in the factory. A NESTED `<ResourceDictionary>` inside
// a legal container (`.Resources` / `.MergedDictionaries`) stays handled by
// build_resource_dictionary as before (no host needed there).
//
// The owned dictionary is accessible via dictionary() (non-owning) and retrieved
// by the reader per-Load (the host owns it; the reader keeps it alive). The full
// WPF resource-scope wiring (app/system) is the S360 lane, unchanged — this step
// only unblocks PARSING/LOADING the RD root.
class VAML_CORE_EXPORT ResourceDictionaryHolder final : public DependencyObject
{
public:
    ResourceDictionaryHolder();
    // Out-of-line destructor: the owned std::unique_ptr<ResourceDictionary>
    // member can only be destroyed where ResourceDictionary is COMPLETE
    // (Element.cpp includes ResourceDictionary.h). Declaring it out-of-line
    // keeps the holder usable via by-value/factory in any TU that only
    // forward-declares ResourceDictionary (clang requirement).
    ~ResourceDictionaryHolder() override;

    // The OWNED ResourceDictionary (set by the reader's build_resource_dictionary
    // root path). `dictionary()` returns the non-owning pointer (nullptr when the
    // holder has none).
    void set_dictionary(std::unique_ptr<ResourceDictionary> dict);
    [[nodiscard]] const ResourceDictionary* dictionary() const noexcept;
    [[nodiscard]] ResourceDictionary* dictionary() noexcept;

private:
    std::unique_ptr<ResourceDictionary> dict_;
};

} // namespace vaml
