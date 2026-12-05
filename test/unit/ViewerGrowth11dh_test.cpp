// 11dh (S1584b) -- VIEWER-GROWTH(11dh): STRING<->NUMERIC AT REST, LIVE PARITY
// (the headless half of sample.s11dh.vaml).
//
// The persisted `.vbaml` is a UNIFORM CHAR-ARRAY blob (authored names, resolved
// to numeric ids at load via the S1578_7 codec; the runtime object model is
// numeric-only). This suite proves the COMPILED/release reader (VBamlReader over
// the char-array bytes) is behaviorally IDENTICAL to the S2 dev reader
// (VamlReader over the same text) -- same numeric identity, same authored
// values, including a SAME-NAME / DIFFERENT-OWNER pair (Slider.Delay vs
// RepeatButton.Delay) that holds DISTINCT ids with its OWN values -- and that the
// compiled tree RENDERS.
//
// Under test (vaml-presentation-tests -- links vaml-presentation so the S212
// encode_visual_slice render-plan is provable):
//   1. LOAD -- the char-array blob compiles + loads + finalizes; the text path
//      loads + finalizes; every x:Name is reachable on BOTH.
//   2. AT-REST VALUE -- the compiled tree reads the authored Text value through
//      its (name -> id) codec id; both paths agree.
//   3. PAIR DISTINCT IDS -- Slider.Delay vs RepeatButton.Delay resolve to two
//      DISTINCT numeric ids, each reading its OWN authored value through the
//      char-array round-trip.
//   4. RENDER-PLAN -- the S212 encoder emits NON-DEGENERATE items for the loaded
//      compiled tree.
//
// The LIVE WINDOW display (the sample .vaml) is the on-machine local gate; this
// is the exact code path's CI-checkable half. ADR-018 zero locks. NO MINIMAL REAL.

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/Element.h"
#include "vaml/core/DependencyObject.h"
#include "vaml/core/UIElement.h"
#include "vaml/core/Value.h"
#include <vaml/vulkan/ui/UiScene.h>       // DrawItem / DrawItemKind
#include "viewer_growth_11dh.h"           // the 11dh char-array-at-rest ADR-021 seam

#include <string>
#include <vector>

using vaml::vulkan::ui::DrawItemKind;
using vaml::viewer::run_viewer_growth_11dh_plan;
using vaml::viewer::viewer_growth_11dh_render_plan;

// The authored sample under test -- mirrors vaml_viewer/sample.s11dh.vaml on the
// MARKUP so the headless test exercises EXACTLY what the LIVE viewer loads.
const std::string kSampleS11dh =
    "<StackPanel xmlns:x=\"http://schemas.microsoft.com/winfx/2006/xaml\" "
    "x:Name=\"Root\" Width=\"640\" Height=\"420\" Margin=\"6\" Background=\"#F0F0F0\">"
    "<TextBlock x:Name=\"S1583Text\" Text=\"char-array at rest\" FontSize=\"16\" Margin=\"6\"/>"
    "<StackPanel Orientation=\"0\" Margin=\"4\">"
    "<Slider x:Name=\"S1583Slider\" Minimum=\"0\" Maximum=\"1000\" Value=\"40\" Delay=\"500\" "
    "Width=\"300\" Height=\"28\"/>"
    "<RepeatButton x:Name=\"S1583Repeat\" Delay=\"120\" Interval=\"80\" "
    "Width=\"300\" Height=\"24\" Margin=\"4\"/>"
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

// 1. LOAD -- the char-array blob + the text both load + finalize; names reachable.
TEST_CASE("11dh: the char-array .vbaml compiles + loads + finalizes like the text path")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_11dh_plan(kSampleS11dh);
    SHOULD(ShouldlyString(r.detail).ShouldBe(std::string{}));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.compiledLoads)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.textLoads)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.namedReachable)).ShouldBe(1));
    // The blob is the char-array wire form (non-empty bytes were produced).
    SHOULD(ShouldlyIntegral(r.blob.empty() ? 0 : 1).ShouldBe(1));
}

// 2. AT-REST VALUE + DUAL-PATH PARITY -- same value through the same numeric id.
TEST_CASE("11dh: the compiled tree reads the authored value; both paths agree")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_11dh_plan(kSampleS11dh);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.textValue)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.dualPathAgree)).ShouldBe(1));
}

// 3. SAME-NAME / DIFFERENT-OWNER through the char-array blob: distinct ids, own values.
TEST_CASE("11dh: Slider.Delay vs RepeatButton.Delay are DISTINCT ids with their OWN values")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_11dh_plan(kSampleS11dh);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.pairDistinctIds)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.pairOwnValues)).ShouldBe(1));
}

// 4. RENDER-PLAN -- the S212 encoder renders the compiled char-array tree.
TEST_CASE("11dh: the render-plan emits NON-DEGENERATE items for the compiled tree")
{
    vaml::register_builtin_elements();
    auto r = run_viewer_growth_11dh_plan(kSampleS11dh);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    std::vector<vaml::vulkan::ui::DrawItem> items;
    const std::size_t n = viewer_growth_11dh_render_plan(r.compiledRoot.get(), items, 640.0f, 420.0f);
    SHOULD(ShouldlyIntegral(n > 0u ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(count_kind(items, DrawItemKind::TextGlyph) == 0 ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(count_kind(items, DrawItemKind::SolidRect) >= 1 ? 1 : 0).ShouldBe(1));
}
