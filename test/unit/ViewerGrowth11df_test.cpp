// S1576 (dep:S1575) - D4 VIEWER-GROWTH(11df): THE NUMERIC-PropertyId NON-FRAGMENTATION PROOF.
//
// The 11s composite (name, ownerType) identity now lives as ONE 32-bit numeric id (the
// uint32_t (owner16 << 16) | slot16 S1574 assigned). This TU proves the numeric encoding
// did NOT fragment that identity:
//
//   1. LOAD - the three-Width sample loads + finalizes; three DISTINCT numeric ids resolve;
//      each element reads its OWN owner's authored value (no collision); the OTHER owners'
//      Width on each element is a DISTINCT slot (no cross-resolve); one object's store holds
//      two distinct owner-ids (the base FrameworkElement.Width + own Icon.Width) independently.
//   2. RENDER - the S212 encode_visual_slice emits NON-DEGENERATE items (no black screen).
//   3. S222_1 RELOAD - an edited Width re-resolves through the SAME numeric store (the whole
//      S5 path re-runs, not stale).
//   4. S293 --compiled PARITY on the SAME doc via the S288 DualPathParity - both readers agree
//      AND each of the three ids resolves identically on the S2 text + S7 compiled trees.
//
// Under test (vaml-presentation-tests - links vaml-presentation for encode_visual_slice AND
// vaml-tools for the compiled path: compile_to_bytes + VBamlReader + compare_dual_path).
//
// NO-GAP (recorded, not silent): the LIVE WINDOW display of the sample (the [both-apps] proof)
// stays the on-machine local gate; this headless seam is the exact code path's CI-checkable half.
// ADR-018 zero locks. NO MINIMAL REAL.

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/Element.h"        // Rectangle / Icon / StickyNote + register_builtin_elements
#include "vaml/core/PropertyId.h"
#include "vaml/core/generated/PropertyConstants.h" // the canonical ::vaml::ids:: anchors
#include "vaml/core/Value.h"
#include "vaml/core/ValueConverter.h" // register_builtin_converters (the S7 path)
#include "vaml/core/VamlReader.h"     // S2 text path
#include "vaml/tools/VBamlReader.h"   // S7 compiled path
#include "vaml/tools/Vamlc.h"         // compile_to_bytes
#include "vaml/tools/parity/DualPathParity.h"
#include <vaml/vulkan/ui/UiScene.h>   // DrawItem / DrawItemKind
#include "viewer_growth_11df.h"       // the 11df ADR-021 consumer seam

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using vaml::Icon;
using vaml::PropertyId;
using vaml::Rectangle;
using vaml::StickyNote;
using vaml::DependencyObject;
using vaml::vulkan::ui::DrawItemKind;
using vaml::viewer::run_viewer_growth_11df_plan;
using vaml::viewer::viewer_growth_11df_render_plan;
using vaml::viewer::kFeWidth;
using vaml::viewer::kIconWidth;
using vaml::viewer::kNoteWidth;

// The authored sample under test - mirrors vaml_viewer/sample.s11df.vaml (the [both-apps]
// live-display proof). Kept as a verbatim inline copy so the headless test exercises EXACTLY
// the bytes the LIVE viewer loads (no drift).
const std::string kSampleS11df =
    "<StackPanel xmlns:x=\"http://schemas.microsoft.com/winfx/2006/xaml\" "
    "x:Name=\"Root\" Width=\"480\" Height=\"360\" Background=\"#F0F0F0\">"
    "<TextBlock Text=\"11df - the numeric PropertyId does not fragment the (name, owner) identity\" "
    "FontSize=\"16\" Margin=\"4\"/>"
    "<StackPanel Orientation=\"0\" Margin=\"4\">"
    "<Rectangle x:Name=\"feWidth\" FrameworkElement.Width=\"120\" Height=\"40\" "
    "Fill=\"#FF3366\" Margin=\"2\"/>"
    "<Icon x:Name=\"iconWidth\" Icon.Width=\"50\" Icon.Height=\"30\" Margin=\"2\"/>"
    "<StickyNote x:Name=\"noteWidth\" StickyNote.Width=\"90\" StickyNote.Height=\"60\" Margin=\"2\"/>"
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
// 1. LOAD - three distinct numeric ids, each reads its OWN owner's authored value.
// ---------------------------------------------------------------------------

TEST_CASE("11df: three same-name/different-owner Widths resolve to DISTINCT numeric ids")
{
    vaml::register_builtin_elements();
    vaml::register_builtin_converters();
    auto r = run_viewer_growth_11df_plan(kSampleS11df);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    // The three numeric ids are pairwise distinct (the S1574 assignment, asserted live).
    SHOULD(ShouldlyIntegral(static_cast<int>(r.idsDistinct)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(kFeWidth.raw() != kIconWidth.raw() ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(kFeWidth.raw() != kNoteWidth.raw() ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(kIconWidth.raw() != kNoteWidth.raw() ? 1 : 0).ShouldBe(1));

    // Each element reads its OWN owner's authored value through its OWN numeric id.
    SHOULD(ShouldlyIntegral(static_cast<int>(r.feOwn)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.iconOwn)).ShouldBe(1));
    SHOULD(ShouldlyIntegral(static_cast<int>(r.noteOwn)).ShouldBe(1));

    // No cross-resolve: the OTHER owners' Width on each element is a DISTINCT slot.
    SHOULD(ShouldlyIntegral(static_cast<int>(r.noCrossResolve)).ShouldBe(1));
}

TEST_CASE("11df: ONE object's numeric store holds TWO distinct owner-ids independently")
{
    vaml::register_builtin_elements();
    vaml::register_builtin_converters();
    auto r = run_viewer_growth_11df_plan(kSampleS11df);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    auto* icon = dynamic_cast<Icon*>(r.reader->named("iconWidth"));
    SHOULD(ShouldlyIntegral(icon != nullptr ? 1 : 0).ShouldBe(1));

    // The Icon already carries its OWN Icon.Width (50). Set its BASE FrameworkElement.Width too
    // (a different owner-id) on the SAME object - the single u32 SIMD store must hold BOTH slots
    // distinctly: reading each id returns its own value, with no collision.
    const auto set_result = icon->Set(kFeWidth, vaml::Value::Double(111.0));
    (void)set_result;
    SHOULD(ShouldlyString(icon->Get(kFeWidth).get<double>()).ShouldBe(111.0));   // base owner slot
    SHOULD(ShouldlyString(icon->Get(kIconWidth).get<double>()).ShouldBe(50.0));  // own owner slot
    // The two ids are distinct keys, so they never alias each other.
    SHOULD(ShouldlyIntegral(kFeWidth.raw() != kIconWidth.raw() ? 1 : 0).ShouldBe(1));
}

// ---------------------------------------------------------------------------
// 2. RENDER-PLAN - the S212 encode_visual_slice renders the numeric-id tree.
// ---------------------------------------------------------------------------

TEST_CASE("11df: the render-plan emits NON-DEGENERATE items for the numeric-id tree")
{
    vaml::register_builtin_elements();
    vaml::register_builtin_converters();
    auto r = run_viewer_growth_11df_plan(kSampleS11df);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));

    std::vector<vaml::vulkan::ui::DrawItem> items;
    const std::size_t n = viewer_growth_11df_render_plan(r.root.get(), items, 480.0f, 360.0f);
    SHOULD(ShouldlyIntegral(n > 0u ? 1 : 0).ShouldBe(1));
    // The caption TextBlock renders a glyph and the Rectangle renders a solid fill - no black screen.
    SHOULD(ShouldlyIntegral(count_kind(items, DrawItemKind::TextGlyph) >= 1 ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(count_kind(items, DrawItemKind::SolidRect) >= 1 ? 1 : 0).ShouldBe(1));
}

// ---------------------------------------------------------------------------
// 3. S222_1 RELOAD - an edited Width re-resolves through the SAME numeric store.
// ---------------------------------------------------------------------------

TEST_CASE("11df: S222_1 RELOAD - an edited Width re-resolves through the numeric store")
{
    vaml::register_builtin_elements();
    vaml::register_builtin_converters();

    // Edit the FrameworkElement.Width on the Rectangle from 120 to 150 - the whole S5 path re-runs.
    std::string edited = kSampleS11df;
    const std::string from = "FrameworkElement.Width=\"120\"";
    const std::string to   = "FrameworkElement.Width=\"150\"";
    const std::size_t pos = edited.find(from);
    SHOULD(ShouldlyIntegral(pos != std::string::npos ? 1 : 0).ShouldBe(1));
    edited.replace(pos, from.size(), to);

    auto r = run_viewer_growth_11df_plan(edited);
    SHOULD(ShouldlyIntegral(static_cast<int>(r.ok)).ShouldBe(1));
    // The SAME numeric id now reads the NEW authored value (not stale 120).
    SHOULD(ShouldlyString(r.feWidth).ShouldBe(150.0));
    // The other two owners are unchanged - the reload did not disturb their distinct slots.
    SHOULD(ShouldlyString(r.iconWidth).ShouldBe(50.0));
    SHOULD(ShouldlyString(r.noteWidth).ShouldBe(90.0));
}

// ---------------------------------------------------------------------------
// 4. S293 --compiled PARITY on the SAME doc via the S288 DualPathParity.
// ---------------------------------------------------------------------------

TEST_CASE("11df: S293 --compiled parity on the SAME doc - both readers agree, ids identical")
{
    vaml::register_builtin_elements();
    vaml::register_builtin_converters();

    // STRUCTURAL PARITY - the S288 comparator reports ALL axes green on this exact doc.
    const vaml::tools::ParityReport report = vaml::tools::compare_dual_path(kSampleS11df, {});
    SHOULD(ShouldlyIntegral(static_cast<int>(report.all_ok()))
               .ShouldBe(1, report.summary().c_str()));

    // --- S2 text path. --------------------------------------------------
    vaml::VamlReader s2;
    std::unique_ptr<DependencyObject> s2root = s2.Load(kSampleS11df);

    // --- S7 compiled path (vamlcc -> .vbaml bytes -> VBamlReader). -------
    const std::vector<std::uint8_t> bytes = vaml::tools::compile_to_bytes(kSampleS11df);
    vaml::tools::VBamlReader s7;
    std::unique_ptr<DependencyObject> s7root = s7.Load(bytes);

    SHOULD(ShouldlyIntegral(s2root != nullptr ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(s7root != nullptr ? 1 : 0).ShouldBe(1));

    DependencyObject* s2Fe = s2.named("feWidth");
    DependencyObject* s2Ic = s2.named("iconWidth");
    DependencyObject* s2Sn = s2.named("noteWidth");
    DependencyObject* s7Fe = s7.named("feWidth");
    DependencyObject* s7Ic = s7.named("iconWidth");
    DependencyObject* s7Sn = s7.named("noteWidth");

    SHOULD(ShouldlyIntegral(s2Fe != nullptr && s2Ic != nullptr && s2Sn != nullptr ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(s7Fe != nullptr && s7Ic != nullptr && s7Sn != nullptr ? 1 : 0).ShouldBe(1));

    // Each element carries its OWN owner's Width = the authored value, on BOTH readers
    // (the numeric composite identity survives both paths identically).
    SHOULD(ShouldlyString(s2Fe->Get(kFeWidth).get<double>()).ShouldBe(120.0));
    SHOULD(ShouldlyString(s2Ic->Get(kIconWidth).get<double>()).ShouldBe(50.0));
    SHOULD(ShouldlyString(s2Sn->Get(kNoteWidth).get<double>()).ShouldBe(90.0));

    SHOULD(ShouldlyString(s7Fe->Get(kFeWidth).get<double>()).ShouldBe(120.0));
    SHOULD(ShouldlyString(s7Ic->Get(kIconWidth).get<double>()).ShouldBe(50.0));
    SHOULD(ShouldlyString(s7Sn->Get(kNoteWidth).get<double>()).ShouldBe(90.0));

    // No cross-resolve on either tree: the OTHER owners' Width is NOT the authored value.
    SHOULD(ShouldlyString(s2Fe->Get(kIconWidth).get<double>()).ShouldNotBe(120.0));
    SHOULD(ShouldlyString(s2Ic->Get(kFeWidth).get<double>()).ShouldNotBe(50.0));
    SHOULD(ShouldlyString(s7Fe->Get(kIconWidth).get<double>()).ShouldNotBe(120.0));
    SHOULD(ShouldlyString(s7Ic->Get(kFeWidth).get<double>()).ShouldNotBe(50.0));
}
