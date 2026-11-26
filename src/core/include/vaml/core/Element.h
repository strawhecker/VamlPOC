#pragma once
#pragma once
// VAML built-in element classes — MINIMAL REAL seeds (S087) + the real
// re-based controls (StackPanel, S129; Grid, S131).
//
// The remaining seeds are THIN, PERMANENT, LINKABLE concrete classes deriving
// DependencyObject that give the S087 ElementFactoryRegistry real registered
// type names to produce. They exist because S088 must Resolve "Button" ->
// instance and S091 must build a StackPanel+Button from text BEFORE any real
// control logic is implemented (UIElement = S120, controls = S400+). The first
// control to reach its resolution sprint is `StackPanel` (S129), which is
// RE-BASED onto UIElement at its own resolution step (NO-GAP, not a backfill).
//
// MINIMAL REAL contract (see docs/roadmap.md "Guard Rails"):
//   - Each class is a seed for the REAL control of the same name; it is KEPT and
//     EXTENDED into that control at its resolution sprint. It is NOT a stub
//     (throwaway) — it is a deliberate, declared, forward-resolvable seed.
//   - Each carries a searchable sentinel comment naming its resolution sprint.
//     A seed may ONLY be removed/replaced by the step that explicitly declares
//     its resolution.
//   - No seed is silently extended or backfilled; its real content (members,
//     logic) is authored at its OWN resolution sprint.
//
// Resolution sprints are already declared in docs/roadmap.md (verified):
//     StackPanel -> S129 (RESOLVED — re-based onto UIElement here)
//     Grid       -> S131 (RESOLVED — re-based onto UIElement here)
//     Button      -> S401   Text -> S400
//     TextBox     -> S402   CheckBox   -> S404   Slider -> S403
//     ScrollViewer-> S405   Window     -> S440
//
// Element.obj (Element.cpp) hosts register_builtin_elements() — the startup
// registration call that populates ElementFactoryRegistry::global() once.

// S1500 — UMBRELLA header. The 74 Element.h classes are now one file
// per class (../core/<Class>.h); this umbrella preserves the original
// single-include public contract for every existing consumer.

#include "vaml/core/ElementTypes.h"
#include "vaml/core/Button.h"
#include "vaml/core/StackPanel.h"
#include "vaml/core/Grid.h"
#include "vaml/core/Panel.h"       // S1501 — the real abstract Panel base (Background/IsItemsHost/ZIndex)
#include "vaml/core/UniformGrid.h" // S1501 — UniformGrid (FirstColumn/Columns/Rows + uniform cell layout)
#include "vaml/core/WrapPanel.h"
#include "vaml/core/Canvas.h"
#include "vaml/core/DockPanel.h"
#include "vaml/core/TextBlock.h"
#include "vaml/core/Icon.h"
#include "vaml/core/TextBox.h"
#include "vaml/core/CheckBox.h"
#include "vaml/core/RadioButton.h"
#include "vaml/core/RangeBase.h" // S1504 — the REAL RangeBase base (RangeBase : Control); Slider/ProgressBar/ScrollBar : RangeBase
#include "vaml/core/Slider.h"
#include "vaml/core/ScrollViewer.h"
#include "vaml/core/ComboBox.h"
#include "vaml/core/ListBox.h"
#include "vaml/core/ListView.h"
#include "vaml/core/TreeView.h"
#include "vaml/core/TreeViewItem.h"
#include "vaml/core/CalendarDateRange.h"
#include "vaml/core/CalendarBlackoutDatesCollection.h"
#include "vaml/core/CalendarDayButton.h"
#include "vaml/core/CalendarButton.h"
#include "vaml/core/CalendarItem.h"
#include "vaml/core/Calendar.h"
#include "vaml/core/DatePickerTextBox.h"
#include "vaml/core/DatePicker.h"
#include "vaml/core/InkCanvas.h"
#include "vaml/core/InkPresenter.h"
#include "vaml/core/MediaElement.h"
#include "vaml/core/Page.h"
#include "vaml/core/Frame.h"
#include "vaml/core/DocumentViewerBase.h"
#include "vaml/core/DocumentViewer.h"
#include "vaml/core/FlowDocumentScrollViewer.h"
#include "vaml/core/FlowDocumentReader.h"
#include "vaml/core/SinglePageViewer.h"
#include "vaml/core/Window.h"
#include "vaml/core/UserControl.h"
#include "vaml/core/Application.h"
#include "vaml/core/ResourceDictionaryHolder.h"
#include "vaml/core/Label.h"
#include "vaml/core/Border.h"
#include "vaml/core/Rectangle.h"
#include "vaml/core/Ellipse.h"
#include "vaml/core/Line.h"
#include "vaml/core/Shape.h"
#include "vaml/core/Path.h"
#include "vaml/core/Polygon.h"
#include "vaml/core/Polyline.h"
#include "vaml/core/Track.h"
#include "vaml/core/TickBar.h"
#include "vaml/core/Image.h"
#include "vaml/core/ProgressBar.h"
#include "vaml/core/PasswordBox.h"
#include "vaml/core/GroupBox.h"
#include "vaml/core/Expander.h"
#include "vaml/core/Separator.h"
#include "vaml/core/StatusBar.h"
#include "vaml/core/ScrollBar.h"
#include "vaml/core/RepeatButton.h"
#include "vaml/core/Viewbox.h"
#include "vaml/core/ToolBar.h"
#include "vaml/core/ToolBarTray.h"
#include "vaml/core/TabItem.h"
#include "vaml/core/TabControl.h"
#include "vaml/core/MenuItem.h"
#include "vaml/core/Menu.h"
#include "vaml/core/ContextMenu.h"
#include "vaml/core/ToolTip.h"
#include "vaml/core/Popup.h"
#include "vaml/core/GridSplitter.h"
#include "vaml/core/DataGridColumn.h"
#include "vaml/core/DataGrid.h"
#include "vaml/core/RichTextBox.h"

namespace vaml {


// Startup registration: registers every built-in element type name into
// ElementFactoryRegistry::global(). Called once at process startup (single-
// threaded) before any VAML document is parsed; S092/S286 reader paths consume
// it. Registering twice is a no-op guard against double startup population.
void VAML_CORE_EXPORT register_builtin_elements();


// 11k-9 — DP-FIDELITY CLOSURE (dep:11k-8): registers the FULL audited
// DP/property/EVENT surface (the 11k-8 audit table) so a corpus document
// authoring ANY WPF-valid property on a supported control RESOLVES (never
// UnknownProperty). Guarded/idempotent (TryGet-skipped; safe to call at any
// startup order). Declared here so register_builtin_elements() (Element.cpp)
// can invoke it once; defined in ElementDpFidelity.cpp. NO MINIMAL REAL.
void VAML_CORE_EXPORT vaml_run_dp_fidelity_closure();

} // namespace vaml
