# src/core — vaml-core library (no Vulkan deps; ADR-011 layer rule).
# S001 scope: a buildable library baseline with the version API + a smoke symbol.
# S003: created via vaml_add_library() so the artifact model (VAML_BUILD_SHARED,
# export header, /WX policy, ADR-011 layer tag) applies uniformly. The version
# API is real (non-stub). Property system begins at S030 (Sprint 1).
vaml_add_library(core
    src/version.cpp
    src/Intern.cpp
    src/InternStore.cpp
    src/ObjectPool.cpp
    src/HeapStats.cpp
    src/Value.cpp
    src/Visual.cpp # S1591 / D7 — Visual composition/hint register
    src/ItemCollection.cpp
    src/PropertyFlags.cpp
    src/PropertyKey.cpp
    src/PropertyId.cpp # S1574 - the COLD name<->id seam over the build-time tables
    src/PropertyCodec.cpp # S1579 - the ALIAS domain (AddOwner pair -> declarer id; file-local lookup)
    src/ElementTypeRegistry.cpp # S1585 - D1: the element-type registry (the System.Type analog)
    src/TextSchema.cpp # S1587 - D3: TextSchema, numeric (the WPF TextSchema base-chain walks)
    src/PropertyAddOwnerBindings.cpp # S1579 - the runtime AddOwner binding table (WPF AddOwner order)
    src/PropertyAddOwnerRegistration.cpp # S1580_1.0 - ensure_all_element_properties_registered + production AddOwner metadata factory
    src/PropertyRegistry.cpp
    src/PropertyMetadata.cpp
    src/DependencyObject.cpp
    src/DependencyProperty.cpp
    src/DependencyPropertyKey.cpp # S1588c - the read-only authorization key (WPF DependencyPropertyKey.cs)
    src/DependencyPropertyExpression.cpp # S811 — the expression-as-value interface (WPF Expression)
    src/XmlScanner.cpp
    src/ParsedElement.cpp
    src/ElementFactoryRegistry.cpp
    src/Element.cpp
    # S1500 — segmented Element family: one .cpp per class (umbrella Element.h/.cpp retained as registry)
    src/Button.cpp
    src/StackPanel.cpp
    src/Grid.cpp
    # S1501 — the panel spine: the REAL abstract Panel base + UniformGrid (own
    # .h/.cpp pair each, one WPF *.cs file = one C++ pair).
    src/Panel.cpp
    src/UniformGrid.cpp
    src/WrapPanel.cpp
    src/Canvas.cpp
    src/DockPanel.cpp
    src/TextBlock.cpp
    src/Icon.cpp
    src/TextBox.cpp
    src/CheckBox.cpp
    src/RadioButton.cpp
    src/Slider.cpp
    src/ScrollViewer.cpp
    src/ComboBox.cpp
    src/ListBox.cpp
    src/ListView.cpp
    src/TreeView.cpp
    src/TreeViewItem.cpp
    src/CalendarDateRange.cpp
    src/CalendarBlackoutDatesCollection.cpp
    src/CalendarDayButton.cpp
    src/CalendarButton.cpp
    src/CalendarItem.cpp
    src/Calendar.cpp
    src/DatePickerTextBox.cpp
    src/DatePicker.cpp
    src/InkCanvas.cpp
    src/InkPresenter.cpp
    src/MediaElement.cpp
    src/Page.cpp
    src/Frame.cpp
    src/DocumentViewerBase.cpp
    src/DocumentViewer.cpp
    src/FlowDocumentScrollViewer.cpp
    src/FlowDocumentReader.cpp
    src/SinglePageViewer.cpp
    src/Window.cpp
    src/UserControl.cpp
    src/Application.cpp
    src/ResourceDictionaryHolder.cpp
    src/Label.cpp
    src/Border.cpp
    src/Rectangle.cpp
    src/Ellipse.cpp
    src/Line.cpp
    src/Shape.cpp
    src/Path.cpp
    src/Polygon.cpp
    src/Polyline.cpp
    src/Track.cpp
    src/TickBar.cpp
    src/Image.cpp
    src/ProgressBar.cpp
    src/PasswordBox.cpp
    src/GroupBox.cpp
    src/Expander.cpp
    src/Separator.cpp
    src/StatusBar.cpp
    src/ScrollBar.cpp
    src/RepeatButton.cpp
    src/Viewbox.cpp
    src/ToolBar.cpp
    src/ToolBarTray.cpp
    src/TabItem.cpp
    src/TabControl.cpp
    src/MenuItem.cpp
    src/Menu.cpp
    src/ContextMenu.cpp
    src/ToolTip.cpp
    src/Popup.cpp
    src/GridSplitter.cpp
    src/DataGridColumn.cpp
    src/DataGrid.cpp
    src/RichTextBox.cpp
    src/ElementDpFidelity.cpp    # 11k-9 — the DP-FIDELITY CLOSURE (the 11k-8 audit table → code; guarded/idempotent)
    src/ElementResolver.cpp
    src/UIElement.cpp
    src/FrameworkElement.cpp   # S824 — the REAL FrameworkElement base (layout-slot + FE-surface owner)
    src/Control.cpp            # S1502 - the REAL Control base (WPF Control : FrameworkElement)
    src/TextBoxBase.cpp        # S1580_1a - the REAL TextBoxBase base (WPF TextBoxBase : Control), MINIMAL REAL -> S1505
    src/SplayTreeNode.cpp      # S1505 - the splay-tree core (WPF SplayTreeNode.cs), concrete bodies over abstract node accessors
    src/TextTreeNode.cpp       # S1505 - TextTreeNode concrete bodies (WPF TextTreeNode.cs), accessor-pure members
    src/TextTreeTextBlock.cpp  # S1505 - gap-buffer text block (WPF TextTreeTextBlock.cs), char16_t gap buffer over SplayTreeNode
    src/TextTreeRootTextBlock.cpp  # S1505 - root of text-block run (WPF TextTreeRootTextBlock.cs), SplayTreeNode-based
    src/TextTreeText.cpp  # S1505 - block-array manager (WPF TextTreeText.cs)
    src/TextTreeTextNode.cpp  # S1505 - concrete text leaf node (WPF TextTreeTextNode.cs)
    src/TextTreeRootNode.cpp  # S1505 - document root node (WPF TextTreeRootNode.cs)
    src/TextTreeObjectNode.cpp  # S1505 - embedded-object leaf node (WPF TextTreeObjectNode.cs)
    src/TextTreeTextElementNode.cpp  # S1505 - TextElement wrapper node (WPF TextTreeTextElementNode.cs)
    src/TextTreeFixupNode.cpp  # S1505 - deleted-content parent guiding orphaned TextPositions (WPF TextTreeFixupNode.cs)
    src/TextContainerChangeEventArgs.cpp  # S1505 - Change event args; freezes the position (WPF TextContainerChangeEventArgs.cs)
    src/TextContainerChangedEventArgs.cpp  # S1505 - Changed event args + aggregate merge (WPF TextContainerChangedEventArgs.cs)
    src/KeyboardNavigation.cpp # S1580_1a - the non-DO KeyboardNavigation attached-DP holder (WPF static class), MINIMAL REAL -> S1580_1b
    src/RangeBase.cpp          # S1504 - the REAL RangeBase base (WPF RangeBase : Control)
    src/ContentControl.cpp     # S1502 - the REAL ContentControl base (WPF ContentControl : Control)
    src/ButtonBase.cpp         # S1502 - the REAL ButtonBase base (WPF ButtonBase : ContentControl, ICommandSource)
    src/ToggleButton.cpp       # S1502 - the REAL ToggleButton base (WPF ToggleButton : ButtonBase)
    src/Selector.cpp           # S1503 - the REAL Selector base (WPF Primitives Selector : ItemsControl)
    src/MultiSelector.cpp      # S1503 - the REAL MultiSelector base (WPF MultiSelector : Selector)
    src/HeaderedContentControl.cpp # S1503 - the REAL HeaderedContentControl base (WPF : ContentControl)
    src/HeaderedItemsControl.cpp   # S1503 - the REAL HeaderedItemsControl base (WPF : ItemsControl)
    src/VamlReader.cpp
    src/ValueConverter.cpp
    src/EnumDomainRegistry.cpp    # S600 — per-DP enum-domain table (replaces the S440 cross-cut enum_name_to_int32)
    src/Color.cpp
    src/Thickness.cpp
    src/GridLength.cpp    # 11k-3 — parse_grid_length (hoisted public; value-type element)
    src/Transform.cpp
    src/LayoutSlot.cpp
    src/LayoutManager.cpp
    src/LayoutContext.cpp     # S839 — the per-thread layout need-queue driver (WPF ContextLayoutManager analogue)
    src/ResourceDictionary.cpp    # S360 — ResourceDictionary + merged + three-scope lookup
    src/IconKey.cpp               # S360_1 — IconKey resource entry (ADR-015)
    src/ResourceMarkup.cpp        # S361 — {StaticResource}/{DynamicResource} parse + resolution seams
    src/ResourceResolver.cpp      # S361 — static/dynamic resource resolution over the S360 lookup
    src/Style.cpp                 # S362 — Style + Setter + BasedOn + PropertyTrigger + DataTrigger
    src/StyleApplier.cpp          # S363 — style application to typed elements (setters + triggers)
    src/Brush.cpp                 # S364 — SolidColorBrush (core data brush + Color DP, ADR-011)
    src/VectorDrawing.cpp         # 11k-4 — geometry/drawing/vector-brush resources (core data)
    src/ControlTemplate.cpp       # S364/S365 — ControlTemplate + visual states + TemplateBinding
    src/DataTemplate.cpp          # S500 (11f) — DataTemplate + clone_element + load_content
    src/ContentPresenter.cpp      # S500 (11f) — the minimal per-item ContentPresenter host
    src/Scaffolding.cpp           # S550 (11m) — the derived-base + scaffolding surface
    src/TailMechanism.cpp         # S556 (11m) - the service/mechanism + U+ support types (converters + validation + item-container contracts)
    src/IItemContainerGenerator.cpp   # S1501-A - GeneratorPosition bodies (WPF Primitives IItemContainerGenerator.cs)
    src/ItemsChangedEventArgs.cpp     # S1501-A - ItemsChangedEventArgs ctors (WPF Primitives ItemsChangedEventArgs.cs)
    src/PropertyPath.cpp
    src/BindingDiagnostics.cpp
    src/ObservableObject.cpp
    src/BindingExpression.cpp
    src/BindingMarkup.cpp
    src/IValueConverter.cpp            # S501 — IValueConverter + the binding-converter adapter
    src/BooleanToVisibilityConverter.cpp  # S501 — the sole framework bool->Visibility converter
    src/RelayCommand.cpp
    src/AutomationProperties.cpp     # 11n-1 — the AutomationProperties static attached-property class
    src/Freezable.cpp                # 11n-2 — the immutable Freezable base (InputBinding/Animatable base)
    src/ImageMetadata.cpp            # S1591 / D7 dep — WPF ImageMetadata (abstract : Freezable + typed Clone)
    src/ImageSource.cpp              # S1591 / D7 dep — WPF ImageSource (abstract : Animatable)
    src/GlyphRun.cpp                 # S1591 / D7 dep — WPF GlyphRun (data contract; geometry/ink via GlyphTypeface seam)
    src/FormattedText.cpp           # S1591 / D7 dep — WPF FormattedText (data contract; metrics via S400 TextLayout seam)
    src/MediaPlayer.cpp             # S1591 / D7 dep — WPF MediaPlayer (state + transport; MediaBackend seam)
    src/RoutedCommand.cpp            # 11n-2 — the routed command (DAG ICommand->RoutedCommand+CommandManager)
    src/CommandManager.cpp           # 11n-2 — the routed-command table + RequerySuggested hub
    src/InputGesture.cpp             # 11n-2 — KeyGesture/MouseGesture
    src/InputBinding.cpp             # 11n-2 — InputBinding(Freezable,ICommandSource)->KeyBinding/MouseBinding
    src/FrameworkTemplate.cpp        # 11n-3 — the shared FrameworkTemplate base
    src/ObservableCollection.cpp     # 11n-4 — the reactive-spine ObservableCollection core
    src/BindingBase.cpp              # 11n-4 — BindingBase/MarkupExtension + Binding/MultiBinding/PriorityBinding recipes
    src/CollectionView.cpp           # 11n-4 — CollectionView (DispatcherObject, ICollectionView) + DECISION-2 change-log/drain
    src/ItemsControl.cpp             # 11n-4 — ItemsControl incremental per-item containers on CollectionChanged
    src/Behavior.cpp                 # S502 (11f) — Behavior base attach/detach
    src/BehaviorCollection.cpp       # S502 (11f) — BehaviorCollection + i:Interaction.Behaviors
    src/TriggerAction.cpp            # S502 (11f) — TriggerAction base
    src/InvokeCommandAction.cpp      # S502 (11f) — InvokeCommandAction : TriggerAction
    src/EventTriggerBehavior.cpp     # S502 (11f) — EventTrigger : Behavior (the i: surface)
    src/RoutedEvent.cpp
    src/Animation.cpp                # S510 (11g) — the animation engine primitives
    src/Storyboard.cpp               # S510 (11g) — the Storyboard container + fused clock
    src/Effect.cpp                   # S511 (11g) — the effects model + pure shadow seams
    src/BeginStoryboard.cpp          # S512a (11g) — the TriggerAction that begins a Storyboard
    src/EventTriggerAction.cpp       # S512a (11g) — LIVE evaluation of the EventTrigger Actions payload
    src/InputMarshaller.cpp
    src/FocusManager.cpp
    src/TextLayout.cpp          # S400 — TextLayout (pure CPU text layout + wrap engine)
    src/Media3D.cpp             # 11n-5 — the 3D value/base spine (Point3D/Matrix3D + Animatable : Freezable + projection)
    src/Geometry3D.cpp          # 11n-5 — Geometry3D + MeshGeometry3D
    src/Model3D.cpp             # 11n-5 — Model3D + GeometryModel3D + Model3DGroup + Material
    src/Visual3D.cpp            # 11n-5 — Visual3D + ModelVisual3D + IVisual3DContainer
    src/Viewport3D.cpp          # 11n-5 — Viewport3D + the Camera family
    src/VisualTreeHelper.cpp    # 11n-6 — the static visual-tree navigation helper
    src/Adorner.cpp             # 11n-6 — the abstract Adorner base (WPF Adorner.cs)
    src/AdornerLayer.cpp        # 11n-6 — the AdornerLayer owner (WPF AdornerLayer.cs)
    src/AdornerDecorator.cpp    # 11n-6 — the AdornerDecorator host (WPF AdornerDecorator.cs)
    src/StickyNote.cpp          # 11k-A S-kA-1/2 — the CAF annotation engine + StickyNote control
    src/StickyNoteContentControl.cpp # 11k-A S-kA-3 — the content-host abstraction
    src/StickyNoteAdorner.cpp   # 11k-A S-kA-4 — the StickyNote adorner + AdornerHitTest + page seam
)

# Core must never pull in Vulkan/GLFW (ADR-011). vaml_validate_layer_rules()
# (top-level) fails the build if this target ever links vaml-vulkan.
