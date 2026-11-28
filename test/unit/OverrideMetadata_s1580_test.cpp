// S1580_3 (rev 5) — OverrideMetadata / framework-flags parity proof (C6 path).
//
// WPF ground truth (read directly from source):
//   src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/Viewbox.cs:240
//     StretchProperty = FrameworkPropertyMetadata(Stretch.Uniform, AffectsMeasure)
//   src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/Viewbox.cs:501
//     StretchDirectionProperty = FrameworkPropertyMetadata(StretchDirection.Both, AffectsMeasure)
//
// This pins BOTH the default value AND the framework flag on the real Viewbox DPs so
// the OverrideMetadata axis (default + PropertyFlags) cannot silently drift.

#include "doctest/doctest.h"

#include <vaml/core/DependencyProperty.h>
#include <vaml/core/PropertyMetadata.h>
#include <vaml/core/Viewbox.h>
#include <vaml/core/DefaultValueFactory.h>

using namespace vaml;

TEST_CASE("S1580_3 — Viewbox Stretch/StretchDirection: WPF defaults + AffectsMeasure")
{
    Viewbox vb; // constructing registers Viewbox's DPs
    CHECK(vb.stretch() == 2);           // Stretch.Uniform
    CHECK(vb.stretch_direction() == 2); // StretchDirection.Both

    const DependencyProperty* s = DependencyProperty::TryGet("Stretch", "Viewbox");
    REQUIRE(s != nullptr);
    CHECK((static_cast<unsigned>(s->flags()) & static_cast<unsigned>(PropertyFlags::AffectsMeasure)) != 0u);

    const DependencyProperty* sd = DependencyProperty::TryGet("StretchDirection", "Viewbox");
    REQUIRE(sd != nullptr);
    CHECK((static_cast<unsigned>(sd->flags()) & static_cast<unsigned>(PropertyFlags::AffectsMeasure)) != 0u);
}


// S1580_5 - M1b OverrideMetadata parity (reachable rows). OWNER-BLOCKED rows
// (MenuItem/ToolBar/CheckBox/RadioButton/ProgressBar/DataGridRow/RibbonGroup) are
// not counted - they gate their controls epics.
namespace {
struct M1bRow { const char* owner; const char* dp; int default_int; bool affects_measure; };
constexpr M1bRow kM1bRows[] = {
    {"Viewbox", "Stretch", 2, true},
    {"Viewbox", "StretchDirection", 2, true},
};
constexpr int M1b_row_count = static_cast<int>(sizeof(kM1bRows) / sizeof(kM1bRows[0]));
static_assert(M1b_row_count == 2, "M1b count drifted");
} // namespace

TEST_CASE("S1580_5 - M1b parity reachable rows")
{
    Viewbox vb;
    for (const M1bRow& r : kM1bRows) {
        const DependencyProperty* dp = DependencyProperty::TryGet(r.dp, r.owner);
        REQUIRE(dp != nullptr);
        CHECK(dp->metadata().defaultValue().get<int>() == r.default_int);
        const bool am = (static_cast<unsigned>(dp->flags()) & static_cast<unsigned>(PropertyFlags::AffectsMeasure)) != 0u;
        CHECK(am == r.affects_measure);
    }
}
