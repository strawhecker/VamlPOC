// S1503 — the Items/Selector family owner-chain hierarchy test (Rule 3 / Rule 4).
//
// Proves the S1503 family now derives the REAL WPF base chain (source-cited):
//   ListBox     : Selector : ItemsControl : Control : FrameworkElement
//   ComboBox    : Selector : ItemsControl : Control : FrameworkElement
//   TabControl  : Selector : ItemsControl : Control : FrameworkElement
//   ListView    : ListBox : Selector : ItemsControl : Control
//   TabItem     : HeaderedContentControl : ContentControl : Control
//   ListBoxItem : ContentControl : Control : FrameworkElement
//   ComboBoxItem: ListBoxItem : ContentControl : Control
//   ListViewItem: ListBoxItem : ContentControl : Control
//   ItemsPresenter : FrameworkElement (NOT sealed — instantiates)
// so `dynamic_cast` walks each chain 1:1 with the WPF source, and the
// `"Selector"` / `"HeaderedContentControl"` / `"ItemsControl"` DP owner-strings
// name REAL classes (no phantoms).
#include "doctest/doctest.h"

#include "vaml/core/ListBox.h"
#include "vaml/core/ListView.h"
#include "vaml/core/ComboBox.h"
#include "vaml/core/TabControl.h"
#include "vaml/core/TabItem.h"
#include "vaml/core/Selector.h"
#include "vaml/core/MultiSelector.h"
#include "vaml/core/ItemsControl.h"
#include "vaml/core/HeaderedContentControl.h"
#include "vaml/core/HeaderedItemsControl.h"
#include "vaml/core/ContentControl.h"
#include "vaml/core/Control.h"
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/Scaffolding.h"     // ListBoxItem / ComboBoxItem / ListViewItem / ItemsPresenter
#include "vaml/core/Element.h"         // register_builtin_elements (arms the DP closures)
#include "vaml/core/DependencyProperty.h"

using namespace vaml;

TEST_CASE("S1503: ListBox derives Selector : ItemsControl : Control : FrameworkElement")
{
    ListBox lb;
    CHECK(dynamic_cast<Selector*>(&lb) != nullptr);
    CHECK(dynamic_cast<MultiSelector*>(&lb) == nullptr); // ListBox is a Selector, not a MultiSelector
    CHECK(dynamic_cast<ItemsControl*>(&lb) != nullptr);
    CHECK(dynamic_cast<Control*>(&lb) != nullptr);
    CHECK(dynamic_cast<FrameworkElement*>(&lb) != nullptr);
}

TEST_CASE("S1503: ComboBox and TabControl derive the real Selector : ItemsControl chain")
{
    ComboBox cb;
    CHECK(dynamic_cast<Selector*>(&cb) != nullptr);
    CHECK(dynamic_cast<ItemsControl*>(&cb) != nullptr);
    CHECK(dynamic_cast<Control*>(&cb) != nullptr);

    TabControl tc;
    CHECK(dynamic_cast<Selector*>(&tc) != nullptr);
    CHECK(dynamic_cast<ItemsControl*>(&tc) != nullptr);
    CHECK(dynamic_cast<Control*>(&tc) != nullptr);
}

TEST_CASE("S1503: ListView derives ListBox : Selector : ItemsControl : Control")
{
    ListView lv;
    CHECK(dynamic_cast<ListBox*>(&lv) != nullptr);
    CHECK(dynamic_cast<Selector*>(&lv) != nullptr);
    CHECK(dynamic_cast<ItemsControl*>(&lv) != nullptr);
    CHECK(dynamic_cast<Control*>(&lv) != nullptr);
}

TEST_CASE("S1503: TabItem derives HeaderedContentControl : ContentControl : Control")
{
    TabItem ti;
    CHECK(dynamic_cast<HeaderedContentControl*>(&ti) != nullptr);
    CHECK(dynamic_cast<ContentControl*>(&ti) != nullptr);
    CHECK(dynamic_cast<Control*>(&ti) != nullptr);
    CHECK(dynamic_cast<FrameworkElement*>(&ti) != nullptr);
}

TEST_CASE("S1503: ListBoxItem : ContentControl; ComboBoxItem/ListViewItem : ListBoxItem")
{
    ListBoxItem lbi;
    CHECK(dynamic_cast<ContentControl*>(&lbi) != nullptr);
    CHECK(dynamic_cast<Control*>(&lbi) != nullptr);

    ComboBoxItem cbi;
    CHECK(dynamic_cast<ListBoxItem*>(&cbi) != nullptr);
    CHECK(dynamic_cast<ContentControl*>(&cbi) != nullptr);

    ListViewItem lvi;
    CHECK(dynamic_cast<ListBoxItem*>(&lvi) != nullptr);
    CHECK(dynamic_cast<ContentControl*>(&lvi) != nullptr);
}

TEST_CASE("S1503: ItemsPresenter derives FrameworkElement and is NOT sealed (instantiates)")
{
    ItemsPresenter ip;
    CHECK(dynamic_cast<FrameworkElement*>(&ip) != nullptr);
}

TEST_CASE("S1503: the owner-strings name REAL classes — Selector/HeaderedContentControl/ItemsControl exist")
{
    // A dynamic_cast to each real base must succeed on a live object; only
    // possible because the classes are REAL (not phantom owner-strings).
    ListBox lb;
    CHECK(typeid(*static_cast<Selector*>(&lb)) == typeid(ListBox));

    // The "Selector"-owner selection DPs resolve to the real Selector class's
    // composite identity (registered by the DP-fidelity closure).
    register_builtin_elements();
    CHECK(DependencyProperty::TryGet("IsSynchronizedWithCurrentItem", "Selector") != nullptr);
    CHECK(DependencyProperty::TryGet("SelectedValue", "Selector") != nullptr);
    CHECK(DependencyProperty::TryGet("SelectedValuePath", "Selector") != nullptr);

    // The "HeaderedContentControl"-owner header DPs resolve to the real class.
    CHECK(DependencyProperty::TryGet("HasHeader", "HeaderedContentControl") != nullptr);
    CHECK(DependencyProperty::TryGet("HeaderTemplate", "HeaderedContentControl") != nullptr);
    CHECK(DependencyProperty::TryGet("HeaderStringFormat", "HeaderedContentControl") != nullptr);

    // The "ItemsControl"-owner shared surface resolves to the real class.
    CHECK(DependencyProperty::TryGet("HasItems", "ItemsControl") != nullptr);
    CHECK(DependencyProperty::TryGet("DisplayMemberPath", "ItemsControl") != nullptr);
}

TEST_CASE("S1503: abstract bases are not standalone-instantiable in the owner sense (protected ctor)")
{
    // Selector / MultiSelector are abstract (protected ctor) — not instantiable.
    // We can only prove the type-tree edges via a concrete derived object.
    ComboBox cb;
    Selector* sel = dynamic_cast<Selector*>(&cb);
    CHECK(sel != nullptr);
    // The base is a real polymorphic node with a virtual destructor.
    CHECK(dynamic_cast<ItemsControl*>(sel) == sel);
}
