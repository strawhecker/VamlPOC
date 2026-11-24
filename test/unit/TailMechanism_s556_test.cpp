// S556 (Sprint 11m) — SERVICE / MECHANISM + U+ support types (the DAG
// `PLANNED` data-mechanism rows). CONSUMED BY the DONE surfaces (the S242/S501
// converter seam + binding glue); ZERO new MINIMAL REAL. Each type is REAL +
// tested for resolution + data semantics. Rendered through the DONE controls
// (no standalone behavior token).

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "doctest/doctest.h"

#include <vaml/core/Element.h>          // Value
#include <vaml/core/TailMechanism.h>    // S556 — the mechanism + converter types
#include <vaml/core/Value.h>

#include <memory>
#include <string>
#include <vector>

using namespace vaml;

TEST_CASE("S556: the framework converters implement the S501 IValueConverter seam")
{
    AlternationConverter alt;
    alt.add_value(Value::String("A"));
    alt.add_value(Value::String("B"));
    BindingConversion r0 = alt.Convert(Value::Int32(0));
    BindingConversion r1 = alt.Convert(Value::Int32(1));
    SHOULD(ShouldlyIntegral(r0.ok).ShouldBe(true));
    SHOULD(ShouldlyString(r0.value.get<std::string>()).ShouldBe("A"));
    SHOULD(ShouldlyString(r1.value.get<std::string>()).ShouldBe("B"));

    BooleanToSelectiveScrollingOrientationConverter sel;
    BindingConversion s1 = sel.Convert(Value::Bool(true));
    SHOULD(ShouldlyIntegral(s1.ok).ShouldBe(true));
    SHOULD(ShouldlyIntegral(s1.value.get<int>() == 1).ShouldBe(true));

    MenuScrollingVisibilityConverter menu;
    BindingConversion mv = menu.Convert(Value::Bool(true));
    SHOULD(ShouldlyIntegral(mv.ok).ShouldBe(true));
    SHOULD(ShouldlyIntegral(mv.value.get<int>() == 0).ShouldBe(true));

    DataGridHeadersVisibilityToVisibilityConverter hdr;
    BindingConversion hv = hdr.Convert(Value::Int32(2));
    SHOULD(ShouldlyIntegral(hv.ok).ShouldBe(true));
    SHOULD(ShouldlyIntegral(hv.value.get<int>() == 0).ShouldBe(true));

    BorderGapMaskConverter gap;
    BindingConversion gv = gap.Convert(Value::Int32(3));
    SHOULD(ShouldlyIntegral(gv.ok).ShouldBe(true));
}

TEST_CASE("S556: the validation family is real + fail-loud on data errors")
{
    ExceptionValidationRule exceptionRule;
    ValidationResult ex = exceptionRule.Validate(Value::Int32(5));
    SHOULD(ShouldlyIntegral(ex.is_valid()).ShouldBe(true));

    DataErrorValidationRule dataRule;
    ValidationResult bad = dataRule.Validate(Value::Null());
    SHOULD(ShouldlyIntegral(bad.is_valid()).ShouldBe(false));
    ValidationResult good = dataRule.Validate(Value::Int32(5));
    SHOULD(ShouldlyIntegral(good.is_valid()).ShouldBe(true));

    NotifyDataErrorValidationRule notifyRule;
    ValidationResult nbad = notifyRule.Validate(Value::Null());
    SHOULD(ShouldlyIntegral(nbad.is_valid()).ShouldBe(false));

    Validation::set_has_error(true);
    Validation::add_error(ValidationError("bad input"));
    SHOULD(ShouldlyIntegral(Validation::has_error()).ShouldBe(true));
    SHOULD(ShouldlyIntegral(Validation::errors().size()).ShouldBe(1u));
    SHOULD(ShouldlyString(Validation::errors()[0].message()).ShouldBe("bad input"));
}

TEST_CASE("S556: the item-container + collection mechanism surfaces are real")
{
    // S1501-A: ItemContainerGenerator now implements the REAL 10-member
    // IItemContainerGenerator + IRecyclingItemContainerGenerator contract. The
    // previous one-method `generator_for_index` shape was a DIVERGED row (WPF's
    // interface has 10 members, Primitives\IItemContainerGenerator.cs).
    ItemContainerGenerator gen;
    gen.add(std::make_shared<Canvas>());
    gen.add(std::make_shared<Canvas>());
    SHOULD(ShouldlyIntegral(gen.count()).ShouldBe(2u));

    // GeneratorPositionFromIndex: a realized index maps to (index, 0); an index
    // past the realized range is a FICTITIOUS element, (-1, itemIndex + 1).
    SHOULD(ShouldlyIntegral(gen.generator_position_from_index(1).index()).ShouldBe(1));
    SHOULD(ShouldlyIntegral(gen.generator_position_from_index(1).offset()).ShouldBe(0));
    SHOULD(ShouldlyIntegral(gen.generator_position_from_index(5).index()).ShouldBe(-1));
    SHOULD(ShouldlyIntegral(gen.generator_position_from_index(5).offset()).ShouldBe(6));

    // IndexFromGeneratorPosition: (-1, n) denotes the fictitious element before
    // item n-1, so its index is n - 1.
    SHOULD(ShouldlyIntegral(gen.index_from_generator_position(GeneratorPosition(-1, 6))).ShouldBe(5));

    // StartAt + GenerateNext walk the generator's OWNED containers.
    bool isNew = false;
    gen.start_at(GeneratorPosition(-1, 0), GeneratorDirection::Forward);
    UIElement* first = gen.generate_next(isNew);
    SHOULD(ShouldlyIntegral(first != nullptr).ShouldBe(true));
    SHOULD(ShouldlyIntegral(isNew).ShouldBe(false));
    SHOULD(ShouldlyIntegral(gen.status() == GeneratorStatus::ContainersGenerated).ShouldBe(true));

    // PrepareItemContainer records the (container, item) association the host
    // later binds — a real state change, not a no-op.
    gen.prepare_item_container(*first, Value::Int32(7));
    const Value* prepared = gen.prepared_item(*first);
    SHOULD(ShouldlyIntegral(prepared != nullptr).ShouldBe(true));
    SHOULD(ShouldlyIntegral(prepared->get<std::int32_t>()).ShouldBe(7));

    // Recycle is POSITIONAL (symmetric with Remove), not pointer based.
    gen.recycle(GeneratorPosition(0, 0), 1);
    SHOULD(ShouldlyIntegral(gen.recycled_count()).ShouldBe(1u));
    SHOULD(ShouldlyIntegral(gen.count()).ShouldBe(1u));

    // Remove(position, count) drops a positional range.
    gen.remove(GeneratorPosition(0, 0), 1);
    SHOULD(ShouldlyIntegral(gen.count()).ShouldBe(0u));

    IItemContainerGenerator& iface = gen;
    SHOULD(ShouldlyIntegral(&iface == static_cast<IItemContainerGenerator*>(&gen)).ShouldBe(true));

    ItemCollection items;
    items.add(Value::Int32(1));
    items.add(Value::Int32(2));
    SHOULD(ShouldlyIntegral(items.count()).ShouldBe(2u));

    SelectedItemCollection sel;
    sel.add(Value::String("a"));
    SHOULD(ShouldlyIntegral(sel.count()).ShouldBe(1u));

    SelectedCellsCollection cells;
    cells.add(0, 0);
    cells.add(1, 2);
    SHOULD(ShouldlyIntegral(cells.count()).ShouldBe(2u));

    UIElementCollection uec;
    auto el = std::make_shared<int>(7);
    uec.add(el);
    SHOULD(ShouldlyIntegral(uec.contains(el)).ShouldBe(true));
    SHOULD(ShouldlyIntegral(uec.count()).ShouldBe(1u));

    ScrollInfo scroll;
    scroll.set_offset(5.0, 10.0);
    IScrollInfo& si = scroll;
    SHOULD(ShouldlyIntegral(si.offset_x() == 5.0).ShouldBe(true));
    SHOULD(ShouldlyIntegral(si.offset_y() == 10.0).ShouldBe(true));
}

TEST_CASE("S556: the service facades carry their real data")
{
    TextSearch search;
    search.set_text("query");
    SHOULD(ShouldlyString(search.text()).ShouldBe("query"));

    SpellCheck spell;
    spell.set_enabled(true);
    SHOULD(ShouldlyIntegral(spell.enabled()).ShouldBe(true));

    ToolTipService tips;
    tips.set_tool_tip("A tip");
    SHOULD(ShouldlyString(tips.tool_tip()).ShouldBe("A tip"));

    ContextMenuService ctx;
    ctx.set_menu("menu");
    SHOULD(ShouldlyString(ctx.menu()).ShouldBe("menu"));

    PopupControlService popup;
    popup.set_popup("pop");
    SHOULD(ShouldlyString(popup.popup()).ShouldBe("pop"));
}
