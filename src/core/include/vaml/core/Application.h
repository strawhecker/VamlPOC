#pragma once
// S1500 — per-class header for Application (segmented from Element.h).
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


// Application — REAL document-root element (11j-6, GAP CLOSE, dep:S450_1).
// RESOLVES the canonical WPF app entry `<Application ... StartupUri="...">`,
// which previously threw `unknown element 'Application'`. A thin, permanent,
// loadable no-op content shell (owner type `"Application"`).
//
// WPF-FAITHFUL: `Application` is NOT a FrameworkElement/UIElement — it is the
// app-level object (a DocumentApplication in XAML), so `Application final :
// DependencyObject` (NOT UIElement). It carries a REAL `"StartupUri"` DP
// (String) for the most-common `<Application StartupUri="...">` case; the
// loader resolves it without throwing. The reader's build() already handles a
// non-visual DependencyObject element as a root (returns it, nothing retained
// as a visual child; finalize_visual_tree skips a non-UIElement root).
//
// RECORDED NO-GAP (not silent): `StartupUri` is a record-only DP at this step —
// the NAVIGATION (actually opening the referenced window) is a later app-host
// concern. The loader only needs it to PARSE the app root.
class VAML_CORE_EXPORT Application final : public DependencyObject
{
public:
    #include "vaml/core/generated/property/ids_Application.inc"
    Application();

    // --- StartupUri (REAL DP; String, default "") -------------------------
    [[nodiscard]] SetResult set_startup_uri(std::string value);
    [[nodiscard]] std::string startup_uri() const;
};

} // namespace vaml
