// vaml_pch_core.hpp — shared precompiled-header root, CORE TIER.
//
// std tier + EVERY public core-layer header (vaml/core/*, vaml/core/detail/*,
// vaml/core/generated/*, vaml/assert/*, vaml/mvvm/*, vaml/version.h).
//
// WHY ALL 204 AND NOT A CURATED SUBSET (PCH-2 measurement, 548 TUs scanned):
// The core layer is one undifferentiated parse blob, not a set of independently
// priced headers. Measured TRANSITIVE reach (how many TUs actually pay for the
// header, direct or via another vaml header):
//
//   reach direct  header
//     453     71  vaml/core/export.h
//     430    139  vaml/core/Geometry.h
//     430     26  vaml/core/Transform.h
//     427     17  vaml/core/ValueConversionError.h
//     424     45  vaml/core/Color.h
//     422    163  vaml/core/GridLength.h
//     421    234  vaml/core/Value.h
//     406      3  vaml/core/generated/PropertyConstants.h
//     406      1  vaml/core/detail/CompositeKey.h        <- 1 direct, 406 paid
//     395      1  vaml/core/detail/NameTable.h
//     386      2  vaml/core/detail/IdTable.h
//     324      1  vaml/core/generated/property/ids_UIElement.inc
//
// Element.h is an umbrella that pulls nearly the whole layer, so the marginal
// cost of adding core header N+1 is ~zero: 250-430 TUs are already parsing it.
// A curated 20-header list would capture almost none of the win; the whole set
// costs 32,204 lines ONCE per target instead of ~111 vaml headers per TU.
//
// THE TRADEOFF BEING ACCEPTED: this makes the core layer an all-or-nothing
// invalidation unit. Editing ANY core header rebuilds this PCH first (serially,
// once per target) and then the TUs that include it — which today already
// happens for the 400+ TUs behind Element.h/Value.h/Geometry.h, so the net
// effect on the edit-compile loop is close to neutral, and on a cold/clean
// build it is a large win. `-DVAML_PCH_LAYERED=OFF` narrows back to the std
// tier for the inner loop when churning core headers.
//
// DELIBERATELY ABSENT:
//   vaml/presentation/*, vaml/tools/*, vaml/vulkan/* — those headers are NOT on
//     the include path of every core-tier consumer, so including them here would
//     fail to compile for the core library itself. They live in their own tiers.
//   generated/property/*.inc, and the PropertyId*.inc fragments — these are
//     X-macro-style FRAGMENTS that expect an enclosing scope; they already
//     arrive transitively through PropertyConstants.h / Value.h. Listing them
//     directly will not compile.
//   vaml/core/TailValueTypes.h — DUPLICATE DEFINITION HAZARD. It redefines
//     vaml::VirtualizationMode / ScrollUnit / VirtualizationCacheLength, which
//     VirtualizationTypes.h also defines (that is the live one: Scaffolding.h
//     includes it, reach 84). Neither includes nor guards the other, so a TU
//     pulling both is a hard C2011. Nothing includes TailValueTypes.h today
//     (0 includers), which is why it was latent: a PCH is the first and only
//     translation unit that ever sees all public headers at once, so it is the
//     first thing to trip over it. Do NOT add it back; the real fix is to
//     delete or merge the file.
#ifndef VAML_PCH_CORE_HPP
#define VAML_PCH_CORE_HPP

#include "vaml_pch.hpp"

// --- export surface: reach 453, the single most-parsed vaml header. ----------
// Safe in a per-target PCH: VAML_CORE_EXPORT expands to dllexport while building
// vaml-core and dllimport in consumers, and CMake builds ONE PCH PER TARGET, so
// each target gets its own correct expansion. This is precisely why this module
// must never use target_precompile_headers(... REUSE_FROM ...).
#include <vaml/core/export.h>

// --- version + generated tables (all git-tracked; no build-order hazard) ----
#include <vaml/version.h>
#include <vaml/core/generated/OwnerIds.h>
#include <vaml/core/generated/PropertyConstants.h>

// --- core internals (public include tree, but detail-) ----------------------
#include <vaml/core/detail/CompositeKey.h>
#include <vaml/core/detail/ElementDetail.h>
#include <vaml/core/detail/IdTable.h>
#include <vaml/core/detail/NameTable.h>

// --- assert + mvvm convenience layers --------------------------------------
#include <vaml/assert/Shouldly.h>
#include <vaml/mvvm/diagnostics.h>
#include <vaml/mvvm/property_bindable.h>

// --- all public core headers (194; alphabetical) ---------------------------
#include <vaml/core/Adorner.h>
#include <vaml/core/AdornerDecorator.h>
#include <vaml/core/AdornerLayer.h>
#include <vaml/core/Animation.h>
#include <vaml/core/Application.h>
#include <vaml/core/AutomationProperties.h>
#include <vaml/core/BeginStoryboard.h>
#include <vaml/core/Behavior.h>
#include <vaml/core/BehaviorCollection.h>
#include <vaml/core/BindingAccess.h>
#include <vaml/core/BindingBase.h>
#include <vaml/core/BindingDiagnostics.h>
#include <vaml/core/BindingExpression.h>
#include <vaml/core/BindingMarkup.h>
#include <vaml/core/BooleanToVisibilityConverter.h>
#include <vaml/core/Border.h>
#include <vaml/core/Brush.h>
#include <vaml/core/Button.h>
#include <vaml/core/ButtonBase.h>
#include <vaml/core/Calendar.h>
#include <vaml/core/CalendarBlackoutDatesCollection.h>
#include <vaml/core/CalendarButton.h>
#include <vaml/core/CalendarDateRange.h>
#include <vaml/core/CalendarDayButton.h>
#include <vaml/core/CalendarItem.h>
#include <vaml/core/Canvas.h>
#include <vaml/core/CheckBox.h>
#include <vaml/core/CollectionView.h>
#include <vaml/core/Color.h>
#include <vaml/core/ComboBox.h>
#include <vaml/core/CommandManager.h>
#include <vaml/core/ContentControl.h>
#include <vaml/core/ContentPresenter.h>
#include <vaml/core/ContextMenu.h>
#include <vaml/core/Control.h>
#include <vaml/core/ControlTemplate.h>
#include <vaml/core/DataGrid.h>
#include <vaml/core/DataGridColumn.h>
#include <vaml/core/DataTemplate.h>
#include <vaml/core/DatePicker.h>
#include <vaml/core/DatePickerTextBox.h>
#include <vaml/core/DependencyObject.h>
#include <vaml/core/DependencyProperty.h>
#include <vaml/core/DependencyPropertyExpression.h>
#include <vaml/core/DispatcherObject.h>
#include <vaml/core/DockPanel.h>
#include <vaml/core/DocumentViewer.h>
#include <vaml/core/DocumentViewerBase.h>
#include <vaml/core/Effect.h>
#include <vaml/core/Element.h>
#include <vaml/core/ElementFactoryRegistry.h>
#include <vaml/core/ElementResolver.h>
#include <vaml/core/ElementTypes.h>
#include <vaml/core/Ellipse.h>
#include <vaml/core/EnumDomainRegistry.h>
#include <vaml/core/EventTriggerAction.h>
#include <vaml/core/EventTriggerBehavior.h>
#include <vaml/core/Expander.h>
#include <vaml/core/FlowDocument.h>
#include <vaml/core/FlowDocumentReader.h>
#include <vaml/core/FlowDocumentScrollViewer.h>
#include <vaml/core/FocusManager.h>
#include <vaml/core/Frame.h>
#include <vaml/core/FrameworkElement.h>
#include <vaml/core/FrameworkTemplate.h>
#include <vaml/core/Freezable.h>
#include <vaml/core/Geometry.h>
#include <vaml/core/Geometry3D.h>
#include <vaml/core/Grid.h>
#include <vaml/core/GridLength.h>
#include <vaml/core/GridSplitter.h>
#include <vaml/core/GroupBox.h>
#include <vaml/core/HeaderedContentControl.h>
#include <vaml/core/HeaderedItemsControl.h>
#include <vaml/core/HeapStats.h>
#include <vaml/core/ICollectionView.h>
#include <vaml/core/ICommand.h>
#include <vaml/core/ICommandSource.h>
#include <vaml/core/Icon.h>
#include <vaml/core/IconKey.h>
#include <vaml/core/IItemContainerGenerator.h>
#include <vaml/core/Image.h>
#include <vaml/core/InkCanvas.h>
#include <vaml/core/InkPresenter.h>
#include <vaml/core/INotifyCollectionChanged.h>
#include <vaml/core/INotifyPropertyChanged.h>
#include <vaml/core/InputBinding.h>
#include <vaml/core/InputGesture.h>
#include <vaml/core/InputMarshaller.h>
#include <vaml/core/Intern.h>
#include <vaml/core/InvokeCommandAction.h>
#include <vaml/core/IRecyclingItemContainerGenerator.h>
#include <vaml/core/ItemCollection.h>
#include <vaml/core/ItemsChangedEventArgs.h>
#include <vaml/core/ItemsControl.h>
#include <vaml/core/ItemsPanelTemplate.h>
#include <vaml/core/IValueConverter.h>
#include <vaml/core/IWeakEventListener.h>
#include <vaml/core/Label.h>
#include <vaml/core/LayoutContext.h>
#include <vaml/core/LayoutManager.h>
#include <vaml/core/LayoutSlot.h>
#include <vaml/core/Line.h>
#include <vaml/core/ListBox.h>
#include <vaml/core/ListView.h>
#include <vaml/core/Media3D.h>
#include <vaml/core/MediaElement.h>
#include <vaml/core/Menu.h>
#include <vaml/core/MenuItem.h>
#include <vaml/core/Model3D.h>
#include <vaml/core/MultiSelector.h>
#include <vaml/core/ObservableCollection.h>
#include <vaml/core/ObservableObject.h>
#include <vaml/core/Page.h>
#include <vaml/core/Panel.h>
#include <vaml/core/ParsedElement.h>
#include <vaml/core/PasswordBox.h>
#include <vaml/core/Path.h>
#include <vaml/core/Polygon.h>
#include <vaml/core/Polyline.h>
#include <vaml/core/Popup.h>
#include <vaml/core/ProgressBar.h>
#include <vaml/core/PropertyCodec.h>
#include <vaml/core/PropertyFlags.h>
#include <vaml/core/PropertyId.h>
#include <vaml/core/PropertyKey.h>
#include <vaml/core/PropertyMetadata.h>
#include <vaml/core/PropertyPath.h>
#include <vaml/core/PropertyRegistry.h>
#include <vaml/core/RadioButton.h>
#include <vaml/core/RangeBase.h>
#include <vaml/core/Rectangle.h>
#include <vaml/core/RelayCommand.h>
#include <vaml/core/RepeatButton.h>
#include <vaml/core/ResourceDictionary.h>
#include <vaml/core/ResourceDictionaryHolder.h>
#include <vaml/core/ResourceMarkup.h>
#include <vaml/core/ResourceResolver.h>
#include <vaml/core/RichTextBox.h>
#include <vaml/core/RoutedCommand.h>
#include <vaml/core/RoutedEvent.h>
#include <vaml/core/Scaffolding.h>
#include <vaml/core/ScrollBar.h>
#include <vaml/core/ScrollViewer.h>
#include <vaml/core/Selector.h>
#include <vaml/core/Separator.h>
#include <vaml/core/Shape.h>
#include <vaml/core/Signal.h>
#include <vaml/core/SinglePageViewer.h>
#include <vaml/core/Slider.h>
#include <vaml/core/StackPanel.h>
#include <vaml/core/StatusBar.h>
#include <vaml/core/StickyNote.h>
#include <vaml/core/StickyNoteAdorner.h>
#include <vaml/core/StickyNoteContentControl.h>
#include <vaml/core/Storyboard.h>
#include <vaml/core/Style.h>
#include <vaml/core/StyleApplier.h>
#include <vaml/core/TabControl.h>
#include <vaml/core/TabItem.h>
#include <vaml/core/TailMechanism.h>
#include <vaml/core/TextBlock.h>
#include <vaml/core/TextBox.h>
#include <vaml/core/TextLayout.h>
#include <vaml/core/Thickness.h>
#include <vaml/core/TickBar.h>
#include <vaml/core/ToggleButton.h>
#include <vaml/core/ToolBar.h>
#include <vaml/core/ToolBarTray.h>
#include <vaml/core/ToolTip.h>
#include <vaml/core/Track.h>
#include <vaml/core/Transform.h>
#include <vaml/core/TreeView.h>
#include <vaml/core/TreeViewItem.h>
#include <vaml/core/TriggerAction.h>
#include <vaml/core/UIElement.h>
#include <vaml/core/UniformGrid.h>
#include <vaml/core/UserControl.h>
#include <vaml/core/Value.h>
#include <vaml/core/ValueConversionError.h>
#include <vaml/core/ValueConverter.h>
#include <vaml/core/VamlReader.h>
#include <vaml/core/VectorDrawing.h>
#include <vaml/core/Viewbox.h>
#include <vaml/core/Viewport3D.h>
#include <vaml/core/VirtualizationTypes.h>
#include <vaml/core/Visual3D.h>
#include <vaml/core/VisualTreeHelper.h>
#include <vaml/core/WeakEventListener.h>
#include <vaml/core/Window.h>
#include <vaml/core/WrapPanel.h>
#include <vaml/core/XmlScanner.h>

#endif // VAML_PCH_CORE_HPP
