#pragma once
// S1500 — per-class header for CalendarDateRange (segmented from Element.h).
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


// Window — REAL container window-type (S440). RESOLVES the S087 MINIMAL REAL
// seed at its own sprint (NO-GAP, not a backfill): re-based onto UIElement (was
// DependencyObject) so it participates in the visual tree + Measure/Arrange +
// the app-shell (SPRINT 11, the in-repo v1 viewer deliverable).
//
// S440 surface (the S440 title: "app-shell = an authored MainView.vaml rendered
// via the public surface"): Window is the thin WPF-faithful WINDOW-TYPE root of
// the app-shell — a UIElement CONTAINER that hosts ONE logical content child
// (the authored MainView.vaml Grid). As a UIElement it lays out its single
// content child to FILL its own box (implicit single-child layout: the child is
// arranged into the Window's full final rect), participates in hit-testing
// (Window IS the hit root of the app-shell tree), and renders through the same
// generic classifier both apps consume.
//
// A Window hosts EXACTLY ONE content child (the WPF ContentControl-faithful
// composition): add_child with a second child replaces the first (an owned
// single-content slot, not a panel list). MeasureOverride measures the single
// child at the window's offered box; ArrangeOverride arranges it to fill.
//
// S440 also authors the app-shell harness (vaml_viewer/app_shell.{h,cpp}, the
// ADR-021 consumer path) + the authored MainView.vaml + the `--app` viewer
// launch mode; Window is this core re-base that lets the app-shell root be a
// real renderable/layoutable UIElement. The Window's real content (the host
// + the app-shell tree) is authored AT THIS STEP in the viewer, not back-filled.
// ===========================================================================
// DATE & CALENDAR CONTROLS (S553, dep:S552) — DatePicker (+ DatePickerTextBox)
// + Calendar + the Calendar family (CalendarDayButton/CalendarButton/
// CalendarItem) + the pure date-range data types (CalendarDateRange/
// CalendarBlackoutDatesCollection) + the routed SelectedDatesChanged/
// SelectedDateChanged surface. WPF-real names.
// ===========================================================================
// A CalendarDateRange is a PURE data type (a bounded date span) — filed
// CONSUMED-BY-THE-CLOSED-SURFACES (its DAG row flips at S559). The date/time
// values ride the S440/S131 day-tick Int64 convention (a "yyyy-MM-dd" string
// is also authored for display; the ticks are the loadable numeric surface).

class VAML_CORE_EXPORT CalendarDateRange
{
public:
    CalendarDateRange() = default;
    explicit CalendarDateRange(std::int64_t startTick, std::int64_t endTick = 0)
        : start_(startTick), end_(endTick ? endTick : startTick) {}

    [[nodiscard]] std::int64_t start() const noexcept { return start_; }
    [[nodiscard]] std::int64_t end() const noexcept { return end_; }
    void set_start(std::int64_t s) noexcept { start_ = s; }
    void set_end(std::int64_t e) noexcept { end_ = e; }

private:
    std::int64_t start_ = 0;
    std::int64_t end_ = 0;
};

} // namespace vaml
