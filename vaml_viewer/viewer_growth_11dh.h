// vaml_viewer -- Sprint 11dh (S1584b) VIEWER-GROWTH seam:
// STRING<->NUMERIC AT REST (char-array blob, resolve at load) -- LIVE PARITY.
//
// The sprint's storage decision is UNIFORM CHAR-ARRAY: the persisted `.vbaml`
// carries the authored NAMES (self-describing, diffable, survives a block
// renumber) and resolves them to numeric ids at LOAD via the S1578_7 codec; the
// runtime object model stays numeric-only. This seam proves the compiled reader
// (VBamlReader over the char-array blob, the RELEASE path) produces the SAME
// numeric identity + authored values as the S2 text reader (VamlReader, the DEV
// path) for the same declaration, and that the loaded tree RENDERS.
//
//   * `run_viewer_growth_11dh_plan(text)`:
//       - compiles `text` -> char-array .vbaml bytes (compile_to_bytes),
//       - LOADS them through the compiled VBamlReader (the release path),
//       - LOADS the SAME text through the S2 VamlReader (the dev path),
//       - asserts each is reachable by x:Name and reads the SAME authored value
//         through the SAME numeric DP id (name -> id is the codec, applied at
//         load on the compiled side) -- including a SAME-NAME / DIFFERENT-OWNER
//         pair (Slider.Delay vs RepeatButton.Delay) that must hold DISTINCT ids
//         with their OWN values.
//   * `viewer_growth_11dh_render_plan` wraps the S212 `encode_visual_slice` so a
//     test asserts the compiled char-array tree RENDERS (non-degenerate).
//
// GROUND TRUTH (E:\\GitRepos\\wpf): DependencyProperty.cs:959/:975 (FromName by
// (name, ownerType) -- the codec's cold resolution at load), :1050-1064 (the
// numeric global index that IS the runtime identity). ADR-021 consumer path;
// NO MINIMAL REAL; ADR-018 zero locks.

#pragma once

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/Element.h"          // TextBlock / Slider / RepeatButton
#include "vaml/core/PropertyCodec.h"    // resolve_for_element / cold_of
#include "vaml/core/PropertyId.h"
#include "vaml/core/UIElement.h"
#include "vaml/core/Value.h"
#include "vaml/core/VamlReader.h"       // the S2 text reader (dev path)
#include "vaml/tools/Vamlc.h"           // compile_to_bytes
#include "vaml/tools/VBamlReader.h"     // the S7 compiled reader (release path)

#include <vaml/presentation/VamlRenderer.h> // encode_visual_slice + default_visual_of
#include <vaml/vulkan/ui/UiScene.h>          // DrawItem + ui_item_degenerate

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace vaml::viewer {

// The outcome of the 11dh (char-array-at-rest / dual-path-numeric) plan run.
struct ViewerGrowthS11dhPlanResult
{
    bool ok = false;

    // The COMPILED (release) tree + its retained reader + the on-disk-style
    // char-array bytes it was loaded from.
    std::unique_ptr<vaml::DependencyObject> compiledRoot;
    std::unique_ptr<vaml::tools::VBamlReader> compiledReader;
    std::vector<std::uint8_t> blob; // the char-array .vbaml the compiled path loaded

    // The TEXT (dev) tree + its retained reader (the parity reference).
    std::unique_ptr<vaml::DependencyObject> textRoot;
    std::unique_ptr<vaml::VamlReader> textReader;

    // Parity facts (all must be true for `ok`).
    bool compiledLoads = false;   // the char-array blob decoded + built + finalized
    bool textLoads = false;       // the text path built + finalized
    bool namedReachable = false;  // both trees expose the x:Names
    bool textValue = false;       // compiled tree reads the authored Text value under its id
    bool dualPathAgree = false;   // both paths read the SAME value for the same (name, owner)
    bool pairDistinctIds = false; // Slider.Delay and RepeatButton.Delay are DISTINCT numeric ids
    bool pairOwnValues = false;   // each same-name side reads its OWN authored value

    std::string detail;           // the structured failure reason (never silent)
};

namespace detail11dh {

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
        else if constexpr (std::is_same_v<T, std::string>)
        {
            return v.type() == vaml::ValueType::String && v.get<std::string>() == want;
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

template <typename T>
inline T read_or(const vaml::DependencyObject& o, PropertyId id, T dflt)
{
    if (id == PropertyId{})
    {
        return dflt;
    }
    try
    {
        return o.Get(id).get<T>();
    }
    catch (...)
    {
        return dflt;
    }
}

} // namespace detail11dh

// THE REAL PLAN RUNNER (headless -- the exact code the live viewer runs on the
// char-array-at-rest sample).
[[nodiscard]] inline ViewerGrowthS11dhPlanResult
run_viewer_growth_11dh_plan(const std::string& text)
{
    using namespace detail11dh;
    ViewerGrowthS11dhPlanResult r;
    try
    {
        vaml::register_builtin_elements();
        vaml::register_builtin_converters();

        // 1) Compile to the CHAR-ARRAY blob, then LOAD through the compiled
        //    reader (the release path; names resolved to numeric ids at load).
        r.blob = vaml::tools::compile_to_bytes(text);
        r.compiledReader = std::make_unique<vaml::tools::VBamlReader>();
        r.compiledRoot = r.compiledReader->Load(r.blob);
        if (r.compiledRoot == nullptr)
        {
            throw std::runtime_error("11dh sample: compiled blob produced no root");
        }
        (void)r.compiledReader->finalize_visual_tree();
        r.compiledLoads = true;

        // 2) LOAD the SAME text through the S2 dev reader (the parity reference).
        r.textReader = std::make_unique<vaml::VamlReader>();
        r.textRoot = r.textReader->Load(text);
        if (r.textRoot == nullptr)
        {
            throw std::runtime_error("11dh sample: text produced no root");
        }
        (void)r.textReader->finalize_visual_tree();
        r.textLoads = true;

        // 3) Reachability by x:Name on BOTH paths.
        vaml::DependencyObject* cText = r.compiledReader->named("S1583Text");
        vaml::DependencyObject* tText = r.textReader->named("S1583Text");
        vaml::DependencyObject* cSlider = r.compiledReader->named("S1583Slider");
        vaml::DependencyObject* cRepeat = r.compiledReader->named("S1583Repeat");
        r.namedReachable = cText != nullptr && tText != nullptr &&
                           cSlider != nullptr && cRepeat != nullptr;
        if (!r.namedReachable)
        {
            throw std::runtime_error("11dh sample: an x:Name is not reachable on a path");
        }

        // 4) The authored Text value read through the (name -> id) codec on the
        //    compiled tree.
        const vaml::DependencyProperty* textDp =
            vaml::codec::resolve_for_element("Text", "TextBlock");
        const vaml::DependencyProperty* delaySliderDp =
            vaml::codec::resolve_for_element("Delay", "Slider");
        const vaml::DependencyProperty* delayRepeatDp =
            vaml::codec::resolve_for_element("Delay", "RepeatButton");
        if (textDp == nullptr || delaySliderDp == nullptr || delayRepeatDp == nullptr)
        {
            throw std::runtime_error("11dh sample: a codec pair did not resolve");
        }
        const PropertyId textId = textDp->property_id();
        const PropertyId delaySliderId = delaySliderDp->property_id();
        const PropertyId delayRepeatId = delayRepeatDp->property_id();
        r.textValue = reads_as<std::string>(*cText, textId, std::string("char-array at rest"));

        // 5) DUAL-PATH numeric parity: the compiled tree and the text tree read
        //    the SAME value for the same (name, owner) through the same numeric id.
        r.dualPathAgree =
            read_or<std::string>(*cText, textId, std::string{}) ==
            read_or<std::string>(*tText, textId, std::string{});

        // 6) SAME-NAME / DIFFERENT-OWNER: Slider.Delay vs RepeatButton.Delay are
        //    DISTINCT numeric ids, each holding its OWN authored value (the blob
        //    carried the NAMES, resolved to distinct ids at load).
        r.pairDistinctIds = delaySliderId != delayRepeatId;
        r.pairOwnValues = reads_as<std::int32_t>(*cSlider, delaySliderId, 500) &&
                          reads_as<std::int32_t>(*cRepeat, delayRepeatId, 120);

        r.ok = r.compiledLoads && r.textLoads && r.namedReachable && r.textValue &&
               r.dualPathAgree && r.pairDistinctIds && r.pairOwnValues;
        if (!r.ok)
        {
            r.detail = "11dh sample: a parity assertion failed "
                       "(textValue/dualPath/pairDistinct/pairOwnValues)";
        }
    }
    catch (const std::exception& e)
    {
        r.ok = false;
        r.detail = e.what(); // never silent
    }
    return r;
}

// The RENDER-PLAN seam: wraps the S212 `encode_visual_slice` over the COMPILED
// (char-array-at-rest) tree. Returns the number of DrawItems emitted.
[[nodiscard]] inline std::size_t
viewer_growth_11dh_render_plan(vaml::DependencyObject* root,
                               std::vector<vaml::vulkan::ui::DrawItem>& out,
                               float width = 640.0f, float height = 420.0f)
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
