// vaml_viewer - Sprint 11df VIEWER-GROWTH seam (D4, dep:S1575): THE NUMERIC-PropertyId
// NON-FRAGMENTATION PROOF.
//
// THE SPIRIT: the 11s composite (name, ownerType) identity now lives as ONE 32-bit
// numeric id - the uint32_t (owner16 << 16) | slot16 that S1574 assigned at build time.
// This seam proves the numeric encoding did NOT fragment that composite identity: three
// same-name / different-owner Width properties resolve to three DISTINCT numeric ids
// through the single u32 SIMD store, each reading its OWN owner's authored value.
//
// Under pin (the S1574-assigned anchors, in vaml/core/generated/PropertyConstants.h):
//   FrameworkElement::Width  -> (owner 23, slot 31)   (a Rectangle's base layout width)
//   Icon::Width              -> (owner 32, slot 6)    (the Icon's own glyph width)
//   StickyNote::Width        -> (owner 65, slot 5)    (the note's own width)
// The three raws are pairwise distinct (constexpr-proven + asserted live here).
//
// This is the numeric-id analogue of viewer_growth_s11s.h (the 11s coexistence proof):
// the S222_1 RELOAD re-demonstrated on the numeric store, plus the S293 --compiled parity
// re-verified on the SAME doc via the S288 DualPathParity (the test drives both readers).
//
// ADR-021 consumer path (the S503/S512/S11s precedent). NO MINIMAL REAL. ADR-018: ZERO new
// locks (single-threaded on the viewer's UI thread; the numeric store needs no string, no lock).

#pragma once

#include "vaml/core/generated/PropertyConstants.h" // the canonical ::vaml::ids:: anchors (explicit, not transitive)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/Element.h"       // Rectangle / Icon / StickyNote + register_builtin_elements
#include "vaml/core/UIElement.h"
#include "vaml/core/Value.h"
#include "vaml/core/VamlReader.h"
#include <vaml/presentation/VamlRenderer.h> // encode_visual_slice + default_visual_of
#include <vaml/vulkan/ui/UiScene.h>        // DrawItem + ui_item_degenerate

#include <memory>
#include <string>
#include <vector>

namespace vaml::viewer {

// The three same-name / different-owner numeric ids under pin (assigned by S1574).
inline constexpr PropertyId kFeWidth   = ::vaml::ids::FrameworkElement::Width; // owner 23, slot 31
inline constexpr PropertyId kIconWidth = ::vaml::ids::Icon::Width;             // owner 32, slot 6
inline constexpr PropertyId kNoteWidth = ::vaml::ids::StickyNote::Width;       // owner 65, slot 5

// The outcome of the 11df viewer growth (numeric-id non-fragmentation) plan run.
struct ViewerGrowth11dfPlanResult
{
    bool ok = false;                              // loaded + finalized cleanly
    std::unique_ptr<vaml::DependencyObject> root; // the loaded live tree
    std::unique_ptr<vaml::VamlReader> reader;     // RETAINED - keeps named() armed
    std::string detail;                           // the structured failure reason (never silent)

    // The per-owner resolution proofs - each element reads its OWN owner's authored value
    // through the generic `DependencyObject::Get(PropertyId)` path (which on the numeric
    // store is a single u32 SIMD slot compare, no string).
    double feWidth   = 0.0; // Rectangle's FrameworkElement.Width == 120 (own owner)
    double iconWidth = 0.0; // Icon's own Icon.Width == 50 (own owner)
    double noteWidth = 0.0; // StickyNote's own StickyNote.Width == 90 (own owner)

    bool idsDistinct = false;   // the three numeric ids are pairwise distinct
    bool noCrossResolve = false;// the OTHER owners' Width on each element is NOT the authored value

    bool feOwn = false;   // feWidth   == 120
    bool iconOwn = false; // iconWidth == 50
    bool noteOwn = false; // noteWidth == 90
};

// Reads an authored DP under an EXPLICIT numeric id (the same generic Get path a typed
// accessor uses). Returns the double payload (Width is a Double DP on every owner here).
[[nodiscard]] inline double read_double(vaml::DependencyObject* o, PropertyId id)
{
    const vaml::Value v = o->Get(id);
    return v.get<double>();
}

// THE REAL PLAN RUNNER (headless - the exact code the live viewer runs on the sample):
// Load `text` through a RETAINED VamlReader, finalize_visual_tree (the S120/S121 hand-off),
// then resolve each element through the reader's named() registry and assert each reads its
// OWN owner's Width via the distinct numeric id. Returns { ok, root, reader, values, proofs, detail }.
[[nodiscard]] inline ViewerGrowth11dfPlanResult
run_viewer_growth_11df_plan(const std::string& text)
{
    ViewerGrowth11dfPlanResult r;
    try
    {
        r.reader = std::make_unique<vaml::VamlReader>();
        r.root = r.reader->Load(text);
        if (r.root == nullptr)
            throw std::runtime_error("sample.s11df.vaml did not produce a root");
        // The S120/S121 hand-off: transfer declared children into their parents' visual lists.
        (void)r.reader->finalize_visual_tree();

        auto* feRect = dynamic_cast<vaml::Rectangle*>(r.reader->named("feWidth"));
        auto* icon   = dynamic_cast<vaml::Icon*>(r.reader->named("iconWidth"));
        auto* note   = dynamic_cast<vaml::StickyNote*>(r.reader->named("noteWidth"));
        if (feRect == nullptr || icon == nullptr || note == nullptr)
            throw std::runtime_error("11df sample: Rectangle/Icon/StickyNote not reachable by x:Name");

        // The three numeric ids are pairwise distinct (the constexpr assignment, asserted live).
        r.idsDistinct = (kFeWidth.raw() != kIconWidth.raw()
                      && kFeWidth.raw() != kNoteWidth.raw()
                      && kIconWidth.raw() != kNoteWidth.raw());

        // Each element reads its OWN owner's authored value through its OWN numeric id.
        r.feWidth   = read_double(feRect, kFeWidth);   // Rectangle  FrameworkElement.Width == 120
        r.iconWidth = read_double(icon,   kIconWidth); // Icon       Icon.Width             == 50
        r.noteWidth = read_double(note,   kNoteWidth); // StickyNote StickyNote.Width       == 90

        r.feOwn   = (r.feWidth   == 120.0);
        r.iconOwn = (r.iconWidth == 50.0);
        r.noteOwn = (r.noteWidth == 90.0);

        // No cross-resolve: the OTHER owners' Width on each element is a DIFFERENT id/slot,
        // so it does NOT hold the authored value - proof the three ids are independent keys.
        const double feRectIcon = read_double(feRect, kIconWidth); // Icon.Width on a Rectangle (default)
        const double noteIcon   = read_double(note,   kIconWidth); // Icon.Width on a StickyNote (default)
        r.noCrossResolve = (feRectIcon != r.feWidth) && (noteIcon != r.noteWidth);

        r.ok = true;
    }
    catch (const std::exception& e)
    {
        r.ok = false;
        r.detail = e.what(); // never silent
    }
    return r;
}

// The RENDER-PLAN seam: wraps the S212 `encode_visual_slice` over the default classifier.
// Arranges the root then encodes into `out`. Returns the number of DrawItems emitted - the
// RENDER-SURFACE proof the numeric-id tree RENDERS (no black screen) via the generic renderer.
[[nodiscard]] inline std::size_t
viewer_growth_11df_render_plan(vaml::DependencyObject* root,
                               std::vector<vaml::vulkan::ui::DrawItem>& out,
                               float width = 480.0f, float height = 360.0f)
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
