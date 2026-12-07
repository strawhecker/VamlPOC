// S087 — built-in Element MINIMAL REAL seeds + startup registration.
//
// Element subclasses that are still seeds are deliberately a THIN identity
// bearer (empty ctor) deriving DependencyObject. NO members / logic here — the
// real content of each control is authored at its OWN resolution sprint (see
// Element.h sentinels). The controls that have reached their sprints are
// StackPanel (S129), Grid (S131), WrapPanel (S134) and Canvas (S136), which
// RESOLVE here: re-based onto UIElement and delivered as REAL panels. The
// remaining seeds stay thin until their own sprints.
//
// register_builtin_elements() is the single startup registration call that
// populates ElementFactoryRegistry::global() with every roadmap element name the
// S091 runtime reader and S093 sample need. It is idempotent-guarded: a second
// call (e.g. from a test that also calls the user-facing register) is a no-op,
// so startup population can be re-invoked safely.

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
#include "vaml/core/ElementTypeRegistry.h" // S1585 -- D1: ensure_element_types_registered()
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
void register_builtin_elements()
{
    ElementFactoryRegistry& registry = ElementFactoryRegistry::global();

    // register_builtin_elements() is documented single-threaded startup; the
    // bool guards against a stray second call (which would otherwise throw
    // ElementAlreadyRegistered). NO-LAZY: this is a startup-ordering guard, not
    // dead code — a duplicated population is a real double-registration hazard
    // for a process-wide singleton.
    static bool registered = false;
    if (registered)
    {
        return;
    }
    registered = true;

    // Register the roadmap element vocabulary. Factories return a fresh,
    // owned instance of the concrete seed class.
    registry.register_element("Button",       [] { return std::make_unique<Button>(); });
    registry.register_element("StackPanel",   [] { return std::make_unique<StackPanel>(); });
    registry.register_element("Grid",         [] { return std::make_unique<Grid>(); });
    // 11k-1: the S087-invented `Text` name is RETIRED; the authored text leaf is
    // the WPF-true `TextBlock`. Built-in count NET-NEUTRAL (+TextBlock −Text).
    registry.register_element("TextBlock",    [] { return std::make_unique<TextBlock>(); });
    // S400_1: Icon is a REAL control (not a seed) — re-based onto UIElement at
    // its own sprint HERE (S400_1), registered directly. Built-in count 11 -> 12.
    registry.register_element("Icon",         [] { return std::make_unique<Icon>(); });
    registry.register_element("TextBox",      [] { return std::make_unique<TextBox>(); });
    registry.register_element("CheckBox",     [] { return std::make_unique<CheckBox>(); });
    registry.register_element("Slider",       [] { return std::make_unique<Slider>(); });
    registry.register_element("ScrollViewer", [] { return std::make_unique<ScrollViewer>(); });
    registry.register_element("Window",       [] { return std::make_unique<Window>(); });
    // S134: WrapPanel is a REAL panel (not a seed) — it reaches its resolution
    // sprint HERE (same as StackPanel/Grid), so it is registered directly.
    registry.register_element("WrapPanel",    [] { return std::make_unique<WrapPanel>(); });
    // S136: Canvas is a REAL panel (not a seed) — it reaches its resolution
    // sprint HERE (same as StackPanel/Grid/WrapPanel), so it is registered
    // directly. Built-in count 10 -> 11.
    registry.register_element("Canvas",       [] { return std::make_unique<Canvas>(); });
    // --- Sprint 11c (S470–S473): the DockPanel layout container + the
    // selection controls. All are REAL re-based UIElements resolved at their OWN
    // steps (NO-GAP, no MINIMAL REAL added). DockPanel (S470) 16 -> 17;
    // RadioButton (S471) 17 -> 18; ComboBox (S472) 18 -> 19;
    // ListBox + ListView (S473) 19 -> 21.
    registry.register_element("DockPanel",    [] { return std::make_unique<DockPanel>(); });   // 17
    registry.register_element("RadioButton",  [] { return std::make_unique<RadioButton>(); }); // 18
    registry.register_element("ComboBox",     [] { return std::make_unique<ComboBox>(); });    // 19
    registry.register_element("ListBox",      [] { return std::make_unique<ListBox>(); });     // 20
    registry.register_element("ListView",     [] { return std::make_unique<ListView>(); });    // 21
    // --- Sprint 11d (S480–S486): the core display + input controls. All are
    // REAL re-based UIElements resolved at their OWN steps (NO-GAP, no MINIMAL
    // REAL added). Label (S480) 21 -> 22; Border (S481) 22 -> 23; the shapes
    // Rectangle/Ellipse/Line (S482) 23 -> 26; Image (S483) 26 -> 27;
    // ProgressBar (S484) 27 -> 28; the S485 set (PasswordBox/GroupBox/Expander/
    // Separator/StatusBar) 28 -> 33.
    registry.register_element("Label",          [] { return std::make_unique<Label>(); });       // 22
    registry.register_element("Border",         [] { return std::make_unique<Border>(); });      // 23
    registry.register_element("Rectangle",      [] { return std::make_unique<Rectangle>(); });   // 24
    registry.register_element("Ellipse",        [] { return std::make_unique<Ellipse>(); });     // 25
    registry.register_element("Line",           [] { return std::make_unique<Line>(); });        // 26
    registry.register_element("Image",          [] { return std::make_unique<Image>(); });       // 27
    registry.register_element("ProgressBar",    [] { return std::make_unique<ProgressBar>(); }); // 28
    registry.register_element("PasswordBox",    [] { return std::make_unique<PasswordBox>(); }); // 29
    registry.register_element("GroupBox",       [] { return std::make_unique<GroupBox>(); });    // 30
    registry.register_element("Expander",       [] { return std::make_unique<Expander>(); });    // 31
    registry.register_element("Separator",      [] { return std::make_unique<Separator>(); });   // 32
    registry.register_element("StatusBar",      [] { return std::make_unique<StatusBar>(); });   // 33
    // --- Sprint 11j (GAP CLOSE) — the WPF corpus load surface. UserControl
    // (11j-1) 33 -> 34; Application (11j-6) 34 -> 35; ResourceDictionaryHolder
    // (11j-2) 35 -> 36. All are REAL permanent symbols (no MINIMAL REAL added)
    // resolved at their own steps (NO-GAP).
    registry.register_element("UserControl",   [] { return std::make_unique<UserControl>(); });  // 34
    registry.register_element("Application",   [] { return std::make_unique<Application>(); });  // 35
    // 11j-2: the ResourceDictionary ROOT — a DependencyObject HOLDER owning the
    // built dictionary (WPF-faithful: WPF ResourceDictionary is a plain class
    // that is a legal standalone root; the holder lets our DependencyObject-
    // rooted Load API produce it). Previously ResourceDictionary could NOT be
    // produced via the factory (dedicated build path only) — 11j-2 resolves it
    // as a LOADABLE ROOT. A NESTED `<ResourceDictionary>` (under .Resources /
    // .MergedDictionaries) still uses build_resource_dictionary directly.
    registry.register_element("ResourceDictionary", [] { return std::make_unique<ResourceDictionaryHolder>(); }); // 36
    // --- 11k-2 — the missing WPF controls the corpus consumes. All are REAL
    // re-based UIElements resolved at THIS step (NO-GAP, no MINIMAL REAL added).
    // ScrollBar 36 -> 37; RepeatButton 37 -> 38; Viewbox 38 -> 39; ToolBar
    // 39 -> 40; ToolBarTray 40 -> 41.
    registry.register_element("ScrollBar",     [] { return std::make_unique<ScrollBar>(); });     // 37
    registry.register_element("RepeatButton",  [] { return std::make_unique<RepeatButton>(); });  // 38
    registry.register_element("Viewbox",       [] { return std::make_unique<Viewbox>(); });       // 39
    registry.register_element("ToolBar",       [] { return std::make_unique<ToolBar>(); });       // 40
    registry.register_element("ToolBarTray",   [] { return std::make_unique<ToolBarTray>(); });   // 41
    // --- Sprint 11e (S490–S495): the container + menu controls. All are REAL
    // re-based UIElements resolved at their OWN steps (NO-GAP, no MINIMAL REAL
    // added). TabControl + TabItem (S490) 41 -> 43; Menu + MenuItem +
    // ContextMenu (S491) 43 -> 46; ToolTip + Popup (S492) 46 -> 48;
    // GridSplitter (S493) 48 -> 49; DataGrid (S494) 49 -> 50.
    registry.register_element("TabControl",    [] { return std::make_unique<TabControl>(); });    // 42
    registry.register_element("TabItem",       [] { return std::make_unique<TabItem>(); });       // 43
    registry.register_element("Menu",          [] { return std::make_unique<Menu>(); });          // 44
    registry.register_element("MenuItem",      [] { return std::make_unique<MenuItem>(); });      // 45
    registry.register_element("ContextMenu",   [] { return std::make_unique<ContextMenu>(); });   // 46
    registry.register_element("ToolTip",       [] { return std::make_unique<ToolTip>(); });       // 47
    registry.register_element("Popup",         [] { return std::make_unique<Popup>(); });         // 48
    registry.register_element("GridSplitter",  [] { return std::make_unique<GridSplitter>(); });  // 49
    registry.register_element("DataGrid",      [] { return std::make_unique<DataGrid>(); });      // 50
    // --- 11k_12 (the alpha feature end-of-line): RichTextBox — the FIDELITY
    // CLOSURE control (WPF Controls\RichTextBox.cs : TextBoxBase). It hosts a
    // single FlowDocument (its Document — the flow-content model authored in
    // FlowDocument.h). The flow content nodes (FlowDocument/Paragraph/Span/Run/
    // Section) are NON-VISUAL FrameworkContentElement content (NOT registered as
    // bare visual elements — WPF-faithful: they are the Document content, not
    // UIElements you place in a visual tree). Built-in count 50 -> 51 (the only
    // new ELEMENT; the flow content model is not a factory element).
    registry.register_element("RichTextBox",   [] { return std::make_unique<RichTextBox>(); });   // 51
    // --- 11k-A (S-kA-2) — the StickyNote ANNOTATION control. A REAL re-based
    // UIElement (the WPF-faithful annotation facade) registered as a built-in
    // so a corpus/authoring doc can produce it. Built-in count 51 -> 52. The
    // CAF engine (Annotation/AnnotationResource/AnnotationService) is NOT a
    // factory element (plain data — the S556 precedent); the content-host
    // abstraction (StickyNoteContentControl) is NOT a factory element (abstract
    // — the 11k-4 precedent). ZERO MINIMAL REAL.
    registry.register_element("StickyNote",    [] { return std::make_unique<StickyNote>(); });    // 52
    // --- S550 (dep:S554... S550)→ Sprint 11m — the derived-base + scaffolding
    // surface (item-container/header/presenter/panel + collection-value types
    // the closed controls' selector behavior and the DAG's closure-under-ancestry
    // invariant require to be loadable). The abstract BASES (Panel/Decorator/
    // VirtualizingPanel) are NOT registered as factory elements — WPF keeps them
    // abstract (not directly authorable); the 11k-4 precedent documents the same
    // for the abstract Geometry/Drawing bases. The LOADABLE concrete scaffolding
    // types ARE registered (computed as factories). GridViewColumn/Collection,
    // DataTemplate, ItemsPanelTemplate/ItemContainerTemplate are authored
    // resource/value types with a dedicated authoring path (SolidColorBrush/
    // Style precedent) — registered so they RESOLVE as authorable element types.
    registry.register_element("ComboBoxItem",      [] { return std::make_unique<ComboBoxItem>(); });      // 52
    registry.register_element("ListBoxItem",       [] { return std::make_unique<ListBoxItem>(); });       // 53
    registry.register_element("ListViewItem",      [] { return std::make_unique<ListViewItem>(); });      // 54
    registry.register_element("StatusBarItem",     [] { return std::make_unique<StatusBarItem>(); });     // 55
    registry.register_element("GroupItem",         [] { return std::make_unique<GroupItem>(); });         // 56
    registry.register_element("DataGridRow",       [] { return std::make_unique<DataGridRow>(); });       // 57
    registry.register_element("DataGridCell",      [] { return std::make_unique<DataGridCell>(); });      // 58
    registry.register_element("ItemsPresenter",    [] { return std::make_unique<ItemsPresenter>(); });    // 59
    registry.register_element("ItemsPanelTemplate",[] { return std::make_unique<ItemsPanelTemplate>(); }); // 60
    registry.register_element("ItemContainerTemplate", [] { return std::make_unique<ItemContainerTemplate>(); }); // 61
    registry.register_element("GridView",          [] { return std::make_unique<GridView>(); });          // 62
    registry.register_element("GridViewRowPresenter", [] { return std::make_unique<GridViewRowPresenter>(); }); // 63
    registry.register_element("GridViewHeaderRowPresenter", [] { return std::make_unique<GridViewHeaderRowPresenter>(); }); // 64
    registry.register_element("GridViewColumnHeader", [] { return std::make_unique<GridViewColumnHeader>(); }); // 65
    registry.register_element("VirtualizingStackPanel", [] { return std::make_unique<VirtualizingStackPanel>(); }); // 66
    registry.register_element("SelectiveScrollingGrid", [] { return std::make_unique<SelectiveScrollingGrid>(); }); // 67
    // --- S551 (Sprint 11m) — SHAPE + CHANNEL TAIL (DAG `PLANNED`, WPF-real
    // names): Path (Data geometry authoring), Polygon/Polyline (Points/FillRule)
    // + the Shape base consolidation; Track + TickBar (the slider/scrollbar
    // chrome surface). The abstract Shape base is NOT registered (kept abstract
    // — the 11k-4 precedent). The 5 concrete leaves ARE factory elements.
    registry.register_element("Path",          [] { return std::make_unique<Path>(); });          // 68
    registry.register_element("Polygon",       [] { return std::make_unique<Polygon>(); });       // 69
    registry.register_element("Polyline",      [] { return std::make_unique<Polyline>(); });      // 70
    registry.register_element("Track",         [] { return std::make_unique<Track>(); });         // 71
    registry.register_element("TickBar",       [] { return std::make_unique<TickBar>(); });       // 72
    // --- S552 (Sprint 11m) — TREE VIEW CONTROLS (dep:S551): TreeView +
    // TreeViewItem (ItemsControl/HeaderedItemsControl branch). Real + tested.
    registry.register_element("TreeView",     [] { return std::make_unique<TreeView>(); });       // 73
    registry.register_element("TreeViewItem", [] { return std::make_unique<TreeViewItem>(); });   // 74
    // --- S553 (Sprint 11m) — DATE & CALENDAR CONTROLS (dep:S552): DatePicker
    // (+ DatePickerTextBox) + Calendar + the Calendar family (CalendarDayButton/
    // CalendarButton/CalendarItem). CalendarDateRange/CalendarBlackoutDates-
    // Collection are PURE data (no factory element — their DAG rows flip at
    // S559 as consumed). 6 registered below.
    registry.register_element("DatePicker",        [] { return std::make_unique<DatePicker>(); });        // 75
    registry.register_element("DatePickerTextBox", [] { return std::make_unique<DatePickerTextBox>(); }); // 76
    registry.register_element("Calendar",          [] { return std::make_unique<Calendar>(); });          // 77
    registry.register_element("CalendarDayButton", [] { return std::make_unique<CalendarDayButton>(); }); // 78
    registry.register_element("CalendarButton",    [] { return std::make_unique<CalendarButton>(); });    // 79
    registry.register_element("CalendarItem",      [] { return std::make_unique<CalendarItem>(); });      // 80
    // --- S554 (Sprint 11m) — DRAWING/MEDIA/EMBEDDED TAIL (dep:S553):
    // InkCanvas/InkPresenter are DONE-classified (stylus/mouse stroke collection
    // as authored strokes, the Strokes DP); MediaElement (Source/Volume/IsMuted +
    // the Media* events). WebBrowser/ViewPort3D are re-affirmed OUT-OF-SCOPE(11m)
    // (the S520 import/inject seam) — reclassified in the DAG at S559. 3 below.
    registry.register_element("InkCanvas",     [] { return std::make_unique<InkCanvas>(); });     // 81
    registry.register_element("InkPresenter",  [] { return std::make_unique<InkPresenter>(); });  // 82
    registry.register_element("MediaElement",  [] { return std::make_unique<MediaElement>(); });  // 83
    // --- S555 (Sprint 11m) — DOCUMENT/FRAME CONTROLS (dep:S554): Page, Frame
    // (ContentControl source/navigation surface, closing the 11j-6 StartupUri
    // navigation NO-GAP), DocumentViewer + FlowDocumentReader/
    // FlowDocumentScrollViewer (+ SinglePageViewer). DocumentViewerBase is kept
    // abstract (unregistered — the 11k-4 precedent). 6 below.
    registry.register_element("Page",                  [] { return std::make_unique<Page>(); });                  // 84
    registry.register_element("Frame",                 [] { return std::make_unique<Frame>(); });                 // 85
    registry.register_element("DocumentViewer",        [] { return std::make_unique<DocumentViewer>(); });        // 86
    registry.register_element("FlowDocumentReader",    [] { return std::make_unique<FlowDocumentReader>(); });    // 87
    registry.register_element("FlowDocumentScrollViewer", [] { return std::make_unique<FlowDocumentScrollViewer>(); }); // 88
    registry.register_element("SinglePageViewer",      [] { return std::make_unique<SinglePageViewer>(); });      // 89

    // S453 (dep:S452) — RESOURCE/STYLE AUTHORING vocabulary. These are NOT
    // visual controls; they are the authored RESOURCE types the resource-
    // dictionary + style grammar (S453/S454) produce via the S360 Object/Plain
    // resource-value model. They ARE DependencyObjects (valid Object resources)
    // so the NORMAL resolve_element -> build path constructs them + sets their
    // attributes (Color, TargetType, ...) exactly like any control. The
    // non-DependencyObject `ResourceDictionary` container is handled by a
    // dedicated authoring path in VamlReader::build (it cannot be produced via
    // the factory registry, which returns DependencyObjects). Registered here so
    // `<SolidColorBrush>` / `<Style>` are authorable element types.
    registry.register_element("SolidColorBrush", [] { return std::make_unique<SolidColorBrush>(); });
    // S460 (dep:S456) — BRUSH AUTHORING: GradientStop + LinearGradientBrush are
    // authorable element types. GradientStop is a pure value (produced in the
    // authored <LinearGradientBrush.GradientStops> list); LinearGradientBrush is
    // a DependencyObject (a valid Object resource registered under a "Brush:<id>"
    // key, exactly like SolidColorBrush). Built-in count 14 -> 16.
    registry.register_element("GradientStop",       [] { return std::make_unique<GradientStopHost>(); });
    registry.register_element("LinearGradientBrush", [] { return std::make_unique<LinearGradientBrush>(); });
    registry.register_element("Style",           [] { return std::make_unique<Style>(); });
    // --- 11k-4 (dep:11k-3) — VECTOR-DRAWING + BRUSH RESOURCES (the corpus's
    // largest omitted volume — the entire Icons/*.xaml + Icons.xaml/NewIcons.xaml
    // family). All are AUTHORABLE Object resources captured by x:Key into the
    // ResourceDictionary, exactly like SolidColorBrush/LinearGradientBrush
    // (ADR-011: CORE DATA; render stays vulkan). The abstract Geometry/Drawing
    // bases are NOT registered (WPF-faithful — abstract + internal ctor, not
    // authorable as bare elements; the 11k-3 `<Geometry>` deferral RESOLVED here
    // via the concrete leaves). Built-in count 41 -> 49 (8 new authorable
    // resource types: PathGeometry/GeometryGroup/RectangleGeometry/
    // EllipseGeometry + GeometryDrawing/DrawingGroup + DrawingBrush/DrawingImage/
    // ImageBrush).
    registry.register_element("PathGeometry",      [] { return std::make_unique<PathGeometry>(); });
    registry.register_element("GeometryGroup",     [] { return std::make_unique<GeometryGroup>(); });
    registry.register_element("RectangleGeometry", [] { return std::make_unique<RectangleGeometry>(); });
    registry.register_element("EllipseGeometry",   [] { return std::make_unique<EllipseGeometry>(); });
    registry.register_element("GeometryDrawing",   [] { return std::make_unique<GeometryDrawing>(); });
    registry.register_element("DrawingGroup",      [] { return std::make_unique<DrawingGroup>(); });
    registry.register_element("DrawingBrush",      [] { return std::make_unique<DrawingBrush>(); });
    registry.register_element("DrawingImage",      [] { return std::make_unique<DrawingImage>(); });
    registry.register_element("ImageBrush",        [] { return std::make_unique<ImageBrush>(); });
    // --- S502 (dep:S501) — BEHAVIORS vocabulary (the Microsoft.Xaml.Behaviors
    // interactive surface). These are AUTHORABLE elements under the `i:`/
    // `behaviors:`/`dd:` prefixes (the reader resolves a prefixed tag by its
    // LOCAL name, so `<i:EventTrigger>` / `<i:InvokeCommandAction>` resolve
    // these). `EventTrigger` + `InvokeCommandAction` are the interactivity types
    // (NOT the System.Windows Style.Triggers family — the 11k-5 Style.Triggers
    // parser handles that EventTrigger in build_style by checking the LOCAL
    // name, and it is a different EventTrigger target than the interactivity
    // one). `Behavior` + `BehaviorCollection` are NOT authorable element roots
    // (Behavior has a protected ctor; BehaviorCollection is a non-DependencyObject
    // container). Registered so the sample can AUTHOR the trigger + action.
    // Built-in count +2 (EventTrigger/InvokeCommandAction).
    registry.register_element("EventTrigger",         [] { return std::make_unique<InteractivityEventTrigger>(); });
    registry.register_element("InvokeCommandAction",  [] { return std::make_unique<InvokeCommandAction>(); });

    // 11k-9 (dep:11k-8) — DP-FIDELITY CLOSURE: register the FULL audited
    // DP/property/EVENT surface (every row of the 11k-8 audit table) so a corpus
    // document authoring ANY WPF-valid property on a supported control RESOLVES
    // (never UnknownProperty). Guarded/idempotent (TryGet-skipped — safe after
    // the control/bundle registrations above). See ElementDpFidelity.cpp.
    vaml_run_dp_fidelity_closure();

    // --- 11n-5 (dep:11n-2/11k-4) — the 3D SURFACE (Viewport3D/Model3D/
    // Visual3D/Geometry3D). The abstract 3D bases (Visual3D/Model3D/Geometry3D/
    // Camera/Material) are NOT registered as factory elements (WPF-faithful:
    // abstract + internal ctor — the 11k-4 abstract-base precedent). The
    // LOADABLE concrete leaves ARE: the Viewport3D 3D file://ROOT (a UIElement
    // the sample roots a scene in), the ModelVisual3D 3D leaf (a Visual3D that
    // hosts a Model3D content), the model leaves (GeometryModel3D/Model3DGroup),
    // the geometry leaf (MeshGeometry3D), the material identity
    // (DiffuseMaterial), and the camera leaves (PerspectiveCamera/
    // OrthographicCamera). Built-in count 100 -> 108 (+8; bumps authored at the
    // step, never silent). All are REAL permanent symbols (no MINIMAL REAL).
    registry.register_element("Viewport3D",        [] { return std::make_unique<Viewport3D>(); });          // 101
    registry.register_element("ModelVisual3D",     [] { return std::make_unique<ModelVisual3D>(); });       // 102
    registry.register_element("GeometryModel3D",   [] { return std::make_unique<GeometryModel3D>(); });     // 103
    registry.register_element("Model3DGroup",      [] { return std::make_unique<Model3DGroup>(); });        // 104
    registry.register_element("MeshGeometry3D",    [] { return std::make_unique<MeshGeometry3D>(); });      // 105
    registry.register_element("DiffuseMaterial",   [] { return std::make_unique<DiffuseMaterial>(); });     // 106
    registry.register_element("PerspectiveCamera", [] { return std::make_unique<PerspectiveCamera>(); });   // 107
    registry.register_element("OrthographicCamera",[] { return std::make_unique<OrthographicCamera>(); });  // 108
    // --- S1501 (dep:S1500) — UniformGrid (UniformGrid.cs, a `Panel` subclass in
    // System.Windows.Controls.Primitives). Authored HERE because it was ABSENT
    // from VAML entirely. `Panel` itself is deliberately NOT registered: WPF's
    // Panel is `public abstract class Panel` (Panel.cs:22) — never an authored
    // element. Built-in count 109 -> 110 (bump authored at this step).
    registry.register_element("UniformGrid",       [] { return std::make_unique<UniformGrid>(); });        // 109

    // --- S1585 (dep:S1582, S1584) -- D1: the ELEMENT TYPE REGISTRY (the
    // `System.Type` analog of the text stack). LAST statement by contract: the
    // census derives `TypeFlags::Element` from the factory table above, so the
    // factories must all exist first. Idempotent (a second call is a no-op).
    ensure_element_types_registered();
}

} // namespace vaml
