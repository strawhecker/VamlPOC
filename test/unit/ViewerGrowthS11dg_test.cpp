// 11dg (S1582_9') -- VIEWER-GROWTH(11dg): SAME-NAME x DIFFERENT-OWNER THROUGH
// THE NUMERIC STORE (the headless half of sample.s11dg.vaml).
//
// The 11s test (ViewerGrowthS11s_test.cpp) proved coexistence on the COLD
// composite (name, owner) key. This one proves the SAME coexistence on the
// NUMERIC identity that S1582_1'..S1582_8' landed, and it pins BOTH faces of
// the WPF contract that a name-only key conflates:
//
//   (i)  DECLARED-TWICE names -> DISTINCT numeric ids
//          Slider.Delay / RepeatButton.Delay
//          ComboBox.IsOpen / Popup.IsOpen
//          Image.StretchDirection / Viewbox.StretchDirection
//          Border.Padding / Control.Padding
//   (ii) AddOwner ALIASES -> the SAME numeric id (ADR-022 shared identity)
//          Viewbox.StretchDirection == MediaElement.StretchDirection
//          Popup.StaysOpen == ContextMenu.StaysOpen
//
// WPF ground truth: DependencyProperty.cs:1050-1064 (GetUniqueGlobalIndex = the
// numeric identity), :1169 (PropertyFromName = the cold (name,ownerType) map),
// :975 (FromName = the BaseType walk), :250-300 (AddOwner = one id, many pairs).
//
// Under test (vaml-presentation-tests -- links vaml-presentation so the S212
// encode_visual_slice render-plan is provable):
//   1. LOAD -- the numeric-store sample loads + finalizes; every control is
//      reachable by x:Name.
//   2. NUMERIC IDENTITY -- the four declared-twice pairs are DISTINCT ids whose
//      OWNER half is the declaring owner; every id round-trips through
//      DependencyProperty::FromId; `codec::resolve_attribute` agrees with the
//      committed pair id and lands on the NEAREST owner.
//   3. SHARED IDENTITY -- the two AddOwner rows SHARE the declarer's id while a
//      same-name DECLARED sibling does not; the shared id's owner() is the
//      DECLARER.
//   4. VALUES -- each control reads its OWN authored value through its OWN
//      numeric id, and never the sibling owner's value.
//   5. RENDER-PLAN -- the S212 encode_visual_slice emits NON-DEGENERATE items
//      for the coexisting numeric-store tree.
//
// NO-GAP (recorded, not silent): the LIVE WINDOW display of the sample (the
// [both-apps] proof) stays the on-machine local gate; this headless seam is the
// exact code path's CI-checkable half. ADR-018 zero locks. NO MINIMAL REAL.

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/Element.h"            // Slider/RepeatButton/ComboBox/Popup/Image/Viewbox/Border
#include "vaml/core/DependencyObject.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/UIElement.h"
#include "vaml/core/Value.h"
#include "vaml/core/VamlReader.h"
#include <vaml/vulkan/ui/UiScene.h>       // DrawItem / DrawItemKind
#include "viewer_growth_s11dg.h"          // the 11dg numeric-store ADR-021 seam

#include <memory>
#include <string>
#include <vector>

using vaml::Border;
using vaml::ComboBox;
using vaml::Image;
using vaml::Popup;
using vaml::RepeatButton;
using vaml::Slider;
using vaml::UIElement;
using vaml::VamlReader;
using vaml::Viewbox;
using vaml::vulkan::ui::DrawItemKind;
using vaml::viewer::run_viewer_growth_s11dg_plan;
using vaml::viewer::viewer_growth_s11dg_render_plan;

// The authored sample under test -- mirrors vaml_viewer/sample.s11dg.vaml (the
// [both-apps] live-display proof) byte-for-byte on the MARKUP. Kept as a
// verbatim inline copy so the headless test exercises EXACTLY what the LIVE
// viewer loads (no drift).
const std::string kSampleS11dg =
    "<StackPanel xmlns:x=\"http://schemas.microsoft.com/winfx/2006/xaml\" "
    "x:Name=\"Root\" Width=\"720\" Height=\"520\" Margin=\"6\" "
    "Background=\"#F0F0F0\">"
    "<TextBlock Text=\"11dg -- same-name x different-owner through the numeric store\" "
    "FontSize=\"16\" Margin=\"4\"/>"
    "<StackPanel Orientation=\"0\" Margin=\"4\">"
    "<Slider x:Name=\"NumericSliderDelay\" Minimum=\"0\" Maximum=\"1000\" Value=\"40\" "
    "Width=\"300\" Height=\"28\" Delay=\"500\"/>"
    "<RepeatButton x:Name=\"NumericRepeatDelay\" Delay=\"120\" Interval=\"80\" "
    "Width=\"300\" Height=\"24\" Margin=\"2\"/>"
    "</StackPanel>"
    "<StackPanel Orientation=\"1\" Margin=\"4\">"
    "<ComboBox x:Name=\"NumericComboIsOpen\" IsOpen=\"1\" Width=\"160\" Height=\"26\"/>"
    "<Popup x:Name=\"NumericPopupIsOpen\" IsOpen=\"1\" AllowsTransparency=\"true\" "
    "Width=\"140\" Height=\"60\" HorizontalOffset=\"4\" VerticalOffset=\"4\"/>"
    "</StackPanel>"
    "<StackPanel Orientation=\"0\" Margin=\"4\">"
    "<Image x:Name=\"NumericImageSD\" StretchDirection=\"1\" Source=\"11dg-sample.png\" "
    "Width=\"80\" Height=\"60\"/>"
    "<Viewbox x:Name=\"NumericViewboxSD\" StretchDirection=\"2\" Width=\"100\" Height=\"60\">"
    "<Border x:Name=\"NumericBorderPad\" Padding=\"4\" BorderThickness=\"2\" "
    "CornerRadius=\"2\" Width=\"80\" Height=\"40\" Background=\"#CCCCFF\"/>"
    "</Viewbox>"
    "</StackPanel>"
    "</StackPanel>";

namespace {

int count_kind(const std::vector<vaml::vulkan::ui::DrawItem>& items, DrawItemKind kind)
{
    int n = 0;
    for (const auto& it : items)
    {
        if (it.kind == kind)
        {
            ++n;
        }
    }
    return n;
}

} // namespace

// ---------------------------------------------------------------------------
// 1. LOAD -- the numeric-store sample loads + finalizes; controls reachable.
// ---------------------------------------------------------------------------

TEST_CASE("11dg: the numeric-store sample (4 same-name/different-owner pairs) loads cleanly")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_s11dg_plan(kSampleS11dg);
    SHOULD(ShouldlyString(r.detail).ShouldBe(std::string{}));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    SHOULD(ShouldlyIntegral(dynamic_cast<Slider*>(r.reader->named("NumericSliderDelay")) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(dynamic_cast<RepeatButton*>(r.reader->named("NumericRepeatDelay")) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(dynamic_cast<ComboBox*>(r.reader->named("NumericComboIsOpen")) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(dynamic_cast<Popup*>(r.reader->named("NumericPopupIsOpen")) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(dynamic_cast<Image*>(r.reader->named("NumericImageSD")) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(dynamic_cast<Viewbox*>(r.reader->named("NumericViewboxSD")) != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(dynamic_cast<Border*>(r.reader->named("NumericBorderPad")) != nullptr).ShouldBe(1));
}

// ---------------------------------------------------------------------------
// 2. NUMERIC IDENTITY -- declared-twice names own DISTINCT numeric ids, each
//    round-tripping through FromId, each agreeing with resolve_attribute.
// ---------------------------------------------------------------------------

TEST_CASE("11dg: same-name declared-twice pairs are DISTINCT numeric ids (not a name) ")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_s11dg_plan(kSampleS11dg);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    // (i) distinct identity, owner half = the DECLARING owner.
    SHOULD(ShouldlyIntegral(static_cast<int>(r.delayIdsDistinct)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.delayIdsExact)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.isOpenIdsDistinct)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stretchIdsDistinct)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.paddingIdsDistinct)).ShouldBe(1));

    // one id <-> one DP (the numeric store's one authority).
    SHOULD(ShouldlyIntegral(static_cast<int>(r.fromIdRoundTrip)).ShouldBe(1));

    // the numeric resolver agrees with the committed pair id, and the WPF
    // BaseType walk stops at the NEAREST owner.
    SHOULD(ShouldlyIntegral(static_cast<int>(r.resolverAgrees)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.walkFindsNearest)).ShouldBe(1));
}

// ---------------------------------------------------------------------------
// 3. SHARED IDENTITY -- AddOwner aliases share the DECLARER's id (ADR-022).
// ---------------------------------------------------------------------------

TEST_CASE("11dg: AddOwner aliases SHARE the declarer's numeric id (one id, many pairs)")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_s11dg_plan(kSampleS11dg);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    // Viewbox.StretchDirection == MediaElement.StretchDirection, while the
    // DECLARED sibling Image.StretchDirection has its own id.
    SHOULD(ShouldlyIntegral(static_cast<int>(r.stretchAliasShared)).ShouldBe(1));
    // Popup.StaysOpen == ContextMenu.StaysOpen.
    SHOULD(ShouldlyIntegral(static_cast<int>(r.staysOpenAliasShared)).ShouldBe(1));
    // The shared id belongs to the DECLARER, never to the secondary.
    SHOULD(ShouldlyIntegral(static_cast<int>(r.aliasDeclarerIsOwner)).ShouldBe(1));
}

// ---------------------------------------------------------------------------
// 4. VALUES -- each control reads its OWN authored value through its OWN id.
// ---------------------------------------------------------------------------

TEST_CASE("11dg: each same-name pair reads its OWN value through its OWN numeric id")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_s11dg_plan(kSampleS11dg);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    // Pair 1 -- Slider.Delay=500 (own id) vs RepeatButton.Delay=120 (own id).
    SHOULD(ShouldlyIntegral(static_cast<int>(r.delaySlider)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.delayRepeat)).ShouldBe(1));

    // Pair 2 -- ComboBox.IsOpen vs Popup.IsOpen, both authored 1 (Int32 store).
    SHOULD(ShouldlyIntegral(static_cast<int>(r.isOpenCombo)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.isOpenPopup)).ShouldBe(1));

    // Pair 3 -- Image.StretchDirection=1 (DownOnly) vs Viewbox.=2 (Both).
    SHOULD(ShouldlyIntegral(static_cast<int>(r.imageSD)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.viewboxSD)).ShouldBe(1));

    // Pair 4 -- Border.Padding=4 under Border's id; Control's id does NOT carry
    // the Border-authored value (the stores are physically separate).
    SHOULD(ShouldlyIntegral(static_cast<int>(r.borderPad)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.controlPadSeparate)).ShouldBe(1));
}

// ---------------------------------------------------------------------------
// 5. RENDER-PLAN -- the S212 encode_visual_slice renders the coexisting tree.
// ---------------------------------------------------------------------------

TEST_CASE("11dg: the render-plan emits NON-DEGENERATE items for the numeric-store tree")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_s11dg_plan(kSampleS11dg);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    std::vector<vaml::vulkan::ui::DrawItem> items;
    const std::size_t n = viewer_growth_s11dg_render_plan(r.root.get(), items, 760.0f, 560.0f);
    SHOULD(ShouldlyIntegral(n > 0u ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(count_kind(items, DrawItemKind::TextGlyph) == 0 ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(count_kind(items, DrawItemKind::SolidRect) >= 1 ? 1 : 0).ShouldBe(1));
}
