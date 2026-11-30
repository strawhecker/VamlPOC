// vaml_viewer -- Sprint 11dg (S1582_9') VIEWER-GROWTH seam:
// SAME-NAME x DIFFERENT-OWNER THROUGH THE **NUMERIC** STORE.
//
// The 11s seam (viewer_growth_s11s.h, dep:S803) proved coexistence through the
// composite (name, owner) COLD key. This seam proves the SAME coexistence on the
// NUMERIC identity that S1582_1'..S1582_8' landed: every declared-twice name is
// two DISTINCT `PropertyId` values (owner<<16|slot), the authored value is stored
// under that numeric id, the read path is the numeric store
// (`DependencyObject::Get(PropertyId)`), and `DependencyProperty::FromId`
// round-trips the id back to the one DP that owns it.
//
// GROUND TRUTH (E:\GitRepos\wpf), the identity contract demonstrated here:
//   DependencyProperty.cs:1050-1064  GetUniqueGlobalIndex -- the numeric global
//                                    index that IS a DP's identity (unique per
//                                    process, independent of the text name).
//   DependencyProperty.cs:1169       `PropertyFromName` -- the COLD
//                                    Dictionary<FromNameKey, DependencyProperty>
//                                    keyed by the (name, ownerType) STRING pair.
//   DependencyProperty.cs:975        `FromName` -- read by that pair, walking
//                                    ownerType.BaseType for the nearest owner.
//   DependencyProperty.cs:250-300    AddOwner -- the SECONDARY (name, ownerType)
//                                    key points at the DECLARER's DP: ONE id,
//                                    MANY pairs (ADR-022 shared identity).
// So the faithful shape has BOTH faces and this seam proves each on its own axis:
//   (i)  DECLARED-TWICE names -> DISTINCT numeric ids  (Slider.Delay vs
//        RepeatButton.Delay; ComboBox.IsOpen vs Popup.IsOpen; Image.
//        StretchDirection vs Viewbox.StretchDirection; Border.Padding vs
//        Control.Padding);
//   (ii) AddOwner ALIASES     -> the SAME numeric id    (StretchDirection
//        Viewbox->MediaElement; StaysOpen Popup->ContextMenu).
// Conflating those two is exactly what a name-only key does (the abolished
// hosing); the assertions below fail if either face collapses.
//
// The real plan runner (`run_viewer_growth_s11dg_plan`) wires the sample through
// a RETAINED VamlReader, Loads + finalizes (so the declared children render),
// resolves each same-name pair to its numeric id, asserts the two ids are
// DISTINCT (or SHARED for an alias row), asserts `FromId(id)->property_id()==id`
// (the numeric store's one-authority round-trip), and reads each control's
// authored value through that numeric id.
//
// The render-plan seam (`viewer_growth_s11dg_render_plan`) wraps the S212
// `encode_visual_slice` so a test asserts the coexisting tree RENDERS.
//
// ADR-021 consumer path (the S503/S512/S11q/S11s precedent). NO MINIMAL REAL.
// ADR-018: ZERO new locks (single-threaded on the viewer's UI thread).

#pragma once

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/Element.h"        // Slider/RepeatButton/ComboBox/Popup/Image/Viewbox/Border
#include "vaml/core/PropertyCodec.h"  // cold_of / resolve_attribute (the cold + numeric seams)
#include "vaml/core/PropertyId.h"     // PropertyId / OwnerID / find_owner_id
#include "vaml/core/UIElement.h"
#include "vaml/core/Value.h"
#include "vaml/core/VamlReader.h"
#include <vaml/presentation/VamlRenderer.h> // encode_visual_slice + default_visual_of
#include <vaml/vulkan/ui/UiScene.h>          // DrawItem + ui_item_degenerate

#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace vaml::viewer {

// The outcome of the 11dg (numeric-store) viewer growth plan run.
struct ViewerGrowthS11dgPlanResult
{
    bool ok = false;                               // loaded + finalized cleanly
    std::unique_ptr<vaml::DependencyObject> root;  // the loaded live tree
    std::unique_ptr<vaml::VamlReader> reader;      // RETAINED -- keeps named() armed
    std::string detail;                            // the structured failure reason (never silent)

    // --- (i) DECLARED-TWICE names: DISTINCT numeric identity ----------------
    bool delayIdsDistinct = false;   // id(Slider.Delay) != id(RepeatButton.Delay), both valid
    bool delayIdsExact = false;      // each id's OWNER half is its declaring owner
    bool delaySlider = false;        // Slider reads 500 through ITS numeric id
    bool delayRepeat = false;        // RepeatButton reads 120 through ITS numeric id

    bool isOpenIdsDistinct = false;  // id(ComboBox.IsOpen) != id(Popup.IsOpen)
    bool isOpenCombo = false;        // ComboBox reads its authored IsOpen through its id
    bool isOpenPopup = false;        // Popup reads its authored IsOpen through its id

    bool stretchIdsDistinct = false; // id(Image.StretchDirection) != id(Viewbox.StretchDirection)
    bool imageSD = false;            // Image reads 1 through its id
    bool viewboxSD = false;          // Viewbox reads 2 through its id

    bool paddingIdsDistinct = false; // id(Border.Padding) != id(Control.Padding)
    bool borderPad = false;          // Border reads 4 through its own id
    bool controlPadSeparate = false; // Control's OWN id does NOT carry the Border-authored value

    // --- (ii) AddOwner ALIASES: ONE id, MANY pairs (ADR-022) ----------------
    bool stretchAliasShared = false;   // cold_of("StretchDirection",MediaElement) == Viewbox's id
    bool staysOpenAliasShared = false; // cold_of("StaysOpen",ContextMenu) == Popup's id
    bool aliasDeclarerIsOwner = false; // the shared id's DP owner() is the DECLARER

    // --- the numeric store's ONE authority ---------------------------------
    bool resolverAgrees = false;     // resolve_attribute(name, owner) == the pair's numeric id
    bool fromIdRoundTrip = false;    // FromId(id)->property_id() == id for every id used above
    bool walkFindsNearest = false;   // the walk lands on the NEAREST owner, not a distant one
};

// Reads an authored DP under an EXPLICIT numeric id -- the same generic store
// path a typed accessor uses (`DependencyObject::Get(PropertyId)`).
template <typename T>
inline bool reads_as(const vaml::DependencyObject& o, PropertyId id, T want)
{
    if (id == PropertyId{})
    {
        return false;
    }
    try
    {
        const vaml::Value v = o.Get(id);
        if constexpr (std::is_same_v<T, bool>)
        {
            return v.type() == vaml::ValueType::Bool && v.get<bool>() == want;
        }
        else
        {
            return v.get<T>() == want;
        }
    }
    catch (...)
    {
        return false;
    }
}

// `FromId(id)` resolves to exactly one DP, and that DP carries the same numeric
// identity back -- the "one id, one DP" round-trip.
[[nodiscard]] inline bool from_id_round_trips(PropertyId id)
{
    if (id == PropertyId{})
    {
        return false;
    }
    const vaml::DependencyProperty* dp = vaml::DependencyProperty::FromId(id);
    return dp != nullptr && dp->property_id() == id;
}

// THE REAL PLAN RUNNER (headless -- the exact code the live viewer runs on the
// numeric-store coexistence sample).
[[nodiscard]] inline ViewerGrowthS11dgPlanResult
run_viewer_growth_s11dg_plan(const std::string& text)
{
    ViewerGrowthS11dgPlanResult r;
    try
    {
        r.reader = std::make_unique<vaml::VamlReader>();
        r.root = r.reader->Load(text);
        if (r.root == nullptr)
        {
            throw std::runtime_error("sample.s11dg.vaml did not produce a root");
        }
        // The S120/S121 hand-off: transfer the declared children into their
        // parents' S121 visual-children lists so the tree RENDERS them.
        (void)r.reader->finalize_visual_tree();

        const std::optional<OwnerID> sliderOwner = ::vaml::find_owner_id("Slider");
        const std::optional<OwnerID> repeatOwner = ::vaml::find_owner_id("RepeatButton");
        const std::optional<OwnerID> comboOwner = ::vaml::find_owner_id("ComboBox");
        const std::optional<OwnerID> popupOwner = ::vaml::find_owner_id("Popup");
        const std::optional<OwnerID> imageOwner = ::vaml::find_owner_id("Image");
        const std::optional<OwnerID> viewboxOwner = ::vaml::find_owner_id("Viewbox");
        const std::optional<OwnerID> mediaOwner = ::vaml::find_owner_id("MediaElement");
        const std::optional<OwnerID> borderOwner = ::vaml::find_owner_id("Border");
        const std::optional<OwnerID> controlOwner = ::vaml::find_owner_id("Control");
        const std::optional<OwnerID> menuOwner = ::vaml::find_owner_id("ContextMenu");
        if (!sliderOwner || !repeatOwner || !comboOwner || !popupOwner || !imageOwner ||
            !viewboxOwner || !mediaOwner || !borderOwner || !controlOwner || !menuOwner)
        {
            throw std::runtime_error(
                "11dg sample: an owner used by the numeric proof is not in the owner map");
        }

        // --- (i) Slider.Delay vs RepeatButton.Delay -----------------------
        auto* slider = dynamic_cast<vaml::Slider*>(r.reader->named("NumericSliderDelay"));
        auto* repeat = dynamic_cast<vaml::RepeatButton*>(r.reader->named("NumericRepeatDelay"));
        if (slider == nullptr || repeat == nullptr)
        {
            throw std::runtime_error("11dg sample: Slider/RepeatButton not reachable by x:Name");
        }
        const PropertyId sliderDelayId = ::vaml::codec::cold_of("Delay", *sliderOwner);
        const PropertyId repeatDelayId = ::vaml::codec::cold_of("Delay", *repeatOwner);
        r.delayIdsDistinct = sliderDelayId != PropertyId{} &&
                             repeatDelayId != PropertyId{} &&
                             sliderDelayId != repeatDelayId;
        r.delayIdsExact = sliderDelayId.owner() == *sliderOwner &&
                          repeatDelayId.owner() == *repeatOwner;
        r.delaySlider = reads_as<int>(*slider, sliderDelayId, 500);
        r.delayRepeat = reads_as<int>(*repeat, repeatDelayId, 120);

        // --- (i) ComboBox.IsOpen vs Popup.IsOpen --------------------------
        auto* combo = dynamic_cast<vaml::ComboBox*>(r.reader->named("NumericComboIsOpen"));
        auto* popup = dynamic_cast<vaml::Popup*>(r.reader->named("NumericPopupIsOpen"));
        if (combo == nullptr || popup == nullptr)
        {
            throw std::runtime_error("11dg sample: ComboBox/Popup not reachable by x:Name");
        }
        const PropertyId comboIsOpenId = ::vaml::codec::cold_of("IsOpen", *comboOwner);
        const PropertyId popupIsOpenId = ::vaml::codec::cold_of("IsOpen", *popupOwner);
        r.isOpenIdsDistinct = comboIsOpenId != PropertyId{} &&
                              popupIsOpenId != PropertyId{} &&
                              comboIsOpenId != popupIsOpenId;
        // IsOpen is ValueType::Int32 (default 0) on ComboBox/Popup, so the
        // authored value is the numeric 1 (the S206 Int32 convention) -- the
        // same-name pair is compared on the STORE, not on a text form.
        r.isOpenCombo = reads_as<int>(*combo, comboIsOpenId, 1);
        r.isOpenPopup = reads_as<int>(*popup, popupIsOpenId, 1);

        // --- (i) Image.StretchDirection vs Viewbox.StretchDirection --------
        auto* img = dynamic_cast<vaml::Image*>(r.reader->named("NumericImageSD"));
        auto* vb = dynamic_cast<vaml::Viewbox*>(r.reader->named("NumericViewboxSD"));
        if (img == nullptr || vb == nullptr)
        {
            throw std::runtime_error("11dg sample: Image/Viewbox not reachable by x:Name");
        }
        const PropertyId imageSDId = ::vaml::codec::cold_of("StretchDirection", *imageOwner);
        const PropertyId viewboxSDId = ::vaml::codec::cold_of("StretchDirection", *viewboxOwner);
        r.stretchIdsDistinct = imageSDId != PropertyId{} &&
                               viewboxSDId != PropertyId{} &&
                               imageSDId != viewboxSDId;
        r.imageSD = reads_as<int>(*img, imageSDId, 1);
        r.viewboxSD = reads_as<int>(*vb, viewboxSDId, 2);

        // --- (i) Border.Padding vs Control.Padding ------------------------
        auto* brd = dynamic_cast<vaml::Border*>(r.reader->named("NumericBorderPad"));
        if (brd == nullptr)
        {
            throw std::runtime_error("11dg sample: Border not reachable by x:Name");
        }
        const PropertyId borderPadId = ::vaml::codec::cold_of("Padding", *borderOwner);
        const PropertyId controlPadId = ::vaml::codec::cold_of("Padding", *controlOwner);
        r.paddingIdsDistinct = borderPadId != PropertyId{} &&
                               controlPadId != PropertyId{} &&
                               borderPadId != controlPadId;
        r.borderPad = reads_as<vaml::Thickness>(*brd, borderPadId, vaml::Thickness{4, 4, 4, 4});
        // Control's OWN numeric id must NOT carry the value authored for Border's.
        r.controlPadSeparate =
            !reads_as<vaml::Thickness>(*brd, controlPadId, vaml::Thickness{4, 4, 4, 4});

        // --- (ii) AddOwner aliases: ONE id, MANY pairs --------------------
        const PropertyId mediaSDId = ::vaml::codec::cold_of("StretchDirection", *mediaOwner);
        r.stretchAliasShared = mediaSDId != PropertyId{} &&
                               mediaSDId == viewboxSDId &&  // Viewbox StretchDirection = AddOwner
                               mediaSDId != imageSDId;      // Image StretchDirection = its own pair
        const PropertyId menuStaysOpenId = ::vaml::codec::cold_of("StaysOpen", *menuOwner);
        const PropertyId popupStaysOpenId = ::vaml::codec::cold_of("StaysOpen", *popupOwner);
        r.staysOpenAliasShared = menuStaysOpenId != PropertyId{} &&
                                 menuStaysOpenId == popupStaysOpenId;
        // The shared id belongs to the DECLARER (owner() is the declarer, never
        // the secondary that merely aliases it).
        if (r.stretchAliasShared)
        {
            const vaml::DependencyProperty* dp = vaml::DependencyProperty::FromId(mediaSDId);
            r.aliasDeclarerIsOwner = dp != nullptr && dp->owner_type_id() == *viewboxOwner &&
                                     *mediaOwner != *viewboxOwner;
        }

        // --- the numeric store's ONE authority ----------------------------
        r.resolverAgrees =
            ::vaml::codec::resolve_attribute("StretchDirection", *imageOwner) == imageSDId &&
            ::vaml::codec::resolve_attribute("StretchDirection", *viewboxOwner) == viewboxSDId &&
            ::vaml::codec::resolve_attribute("IsOpen", *comboOwner) == comboIsOpenId &&
            ::vaml::codec::resolve_attribute("IsOpen", *popupOwner) == popupIsOpenId &&
            ::vaml::codec::resolve_attribute("Delay", *sliderOwner) == sliderDelayId &&
            ::vaml::codec::resolve_attribute("Padding", *borderOwner) == borderPadId;
        r.fromIdRoundTrip = from_id_round_trips(sliderDelayId) &&
                            from_id_round_trips(repeatDelayId) &&
                            from_id_round_trips(comboIsOpenId) &&
                            from_id_round_trips(popupIsOpenId) &&
                            from_id_round_trips(imageSDId) &&
                            from_id_round_trips(viewboxSDId) &&
                            from_id_round_trips(borderPadId) &&
                            from_id_round_trips(controlPadId);
        // The WPF FromName walk must land on the NEAREST owner that has the name:
        // ComboBox declares IsOpen itself, so the walk stops there -- never at a
        // farther ancestor's same-name pair.
        r.walkFindsNearest =
            ::vaml::codec::resolve_attribute("IsOpen", *comboOwner) == comboIsOpenId &&
            comboIsOpenId != popupIsOpenId;

        r.ok = true;
    }
    catch (const std::exception& e)
    {
        r.ok = false;
        r.detail = e.what();               // never silent
    }
    return r;
}

// The RENDER-PLAN seam: wraps the S212 `encode_visual_slice` over the default
// classifier. Arranges the root at `width`x`height` (so the S122/S124 layout
// rects are real) then encodes into `out`. Returns the number of DrawItems
// emitted -- the RENDER-SURFACE proof a test asserts draw counts against (the
// coexisting numeric-store tree renders non-degenerate items).
[[nodiscard]] inline std::size_t
viewer_growth_s11dg_render_plan(vaml::DependencyObject* root,
                                std::vector<vaml::vulkan::ui::DrawItem>& out,
                                float width = 760.0f, float height = 560.0f)
{
    if (root == nullptr)
    {
        return 0;
    }
    vaml::UIElement* ui = dynamic_cast<vaml::UIElement*>(root);
    if (ui == nullptr)
    {
        return 0;
    }
    ui->Measure(vaml::Size{width, height});
    ui->Arrange(vaml::Rect{0, 0, width, height});
    vaml::presentation::encode_visual_slice(
        *ui, vaml::presentation::default_visual_of(), out);
    return out.size();
}

} // namespace vaml::viewer
