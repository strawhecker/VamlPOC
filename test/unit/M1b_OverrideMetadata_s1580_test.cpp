// S1580_5 — parity TU "M1b_OverrideMetadata": machine-checked proof that every
// IMPLEMENTED OverrideMetadata row resolves to its WPF-cited content (default + flags).
//
// OWNER-BLOCKED rows are enumerated but NOT counted — they gate their controls' epics
// (the control does not yet exist as a DP owner, so get_metadata(owner) cannot resolve):
//   MenuItem.Background/Foreground  (MenuItem.cs:450/521)
//   ToolBar.Orientation             (ToolBar.cs:224)
//   CheckBox / RadioButton / ProgressBar / DataGridRow / RibbonGroup rows
//
// NO-GAP: as each owning control lands, add its row to kM1bRows and bump the
// static_assert. The static_assert is the loud tripwire against silent drift.
#include <doctest/doctest.h>

#include <vaml/core/DefaultValueFactory.h> // seam
#include <vaml/core/DependencyProperty.h>
#include <vaml/core/PropertyFlags.h>
#include <vaml/core/Viewbox.h>

#include "VamlTestDp.h"
using namespace vaml;

namespace {

struct M1bRow {
    const char* owner;
    const char* dp;
    int         defaultInt;
    bool        affectsMeasure;
};

// Implemented rows (count MUST equal sizeof(kM1bRows)/sizeof(kM1bRows[0])).
constexpr M1bRow kM1bRows[] = {
    {"Viewbox", "Stretch",          2, true},  // Viewbox.cs:240  Stretch.Uniform     + AffectsMeasure
    {"Viewbox", "StretchDirection", 2, true},  // Viewbox.cs:501  StretchDirection.Both + AffectsMeasure
};

constexpr int M1b_row_count = static_cast<int>(sizeof(kM1bRows) / sizeof(kM1bRows[0]));
static_assert(M1b_row_count == 2, "S1580_5 M1b: implemented-override row count drifted");

} // namespace

TEST_CASE("S1580_5 - M1b OverrideMetadata parity: each implemented row == WPF-cited content")
{
    Viewbox vb; // force Viewbox DP registration

    for (const M1bRow& r : kM1bRows) {
        const DependencyProperty* dp = vaml_test::TryGet(r.dp, r.owner);
        REQUIRE(dp != nullptr);
        CHECK(dp->metadata().defaultValue().get<int>() == r.defaultInt);
        const bool am =
            (static_cast<unsigned>(dp->flags()) &
             static_cast<unsigned>(PropertyFlags::AffectsMeasure)) != 0u;
        CHECK(am == r.affectsMeasure);
    }
}
