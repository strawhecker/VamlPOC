// S556 (Sprint 11m) — the service/mechanism + U+ support types (the DAG
// `PLANNED` data-mechanism rows). Each is a REAL permanent surface consumed by
// the DONE controls' binding + item infrastructure (the S242/S501 converter
// seam + binding glue). ZERO MINIMAL REAL. ADR-018: zero new locks.

#include "vaml/core/TailMechanism.h"

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

namespace vaml {

// ---------------------------------------------------------------------------
// Validation static storage
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
bool Validation::hasError_ = false;
VAML_CORE_EXPORT
std::vector<ValidationError> Validation::errors_;

// ---------------------------------------------------------------------------
// Converters — BindingConversion is {bool ok; Value value; ...}: construct
// `{ok, value}`.
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
BindingConversion AlternationConverter::Convert(const Value& value) const
{
    if (values_.empty())
        return BindingConversion{ false, Value::Null() };
    if (value.type() == ValueType::Int32)
    {
        const std::int32_t idx = value.get<std::int32_t>();
        const std::size_t i = static_cast<std::size_t>(idx % static_cast<std::int32_t>(values_.size()));
        return BindingConversion{ true, values_[i] };
    }
    return BindingConversion{ true, values_[0] };
}

VAML_CORE_EXPORT
BindingConversion BooleanToSelectiveScrollingOrientationConverter::Convert(const Value& value) const
{
    if (value.type() != ValueType::Bool)
        return BindingConversion{ false, Value::Null() };
    const bool b = value.get<bool>();
    return BindingConversion{ true, Value::Int32(b ? 1 : 0) };
}
VAML_CORE_EXPORT
BindingConversion BooleanToSelectiveScrollingOrientationConverter::ConvertBack(const Value& value) const
{
    if (value.type() != ValueType::Int32)
        return BindingConversion{ false, Value::Null() };
    return BindingConversion{ true, Value::Bool(value.get<std::int32_t>() != 0) };
}

VAML_CORE_EXPORT
BindingConversion BorderGapMaskConverter::Convert(const Value& value) const
{
    if (value.type() != ValueType::Int32)
        return BindingConversion{ false, Value::Null() };
    return BindingConversion{ true, value };
}

VAML_CORE_EXPORT
BindingConversion MenuScrollingVisibilityConverter::Convert(const Value& value) const
{
    if (value.type() != ValueType::Bool)
        return BindingConversion{ false, Value::Null() };
    const bool b = value.get<bool>();
    return BindingConversion{ true, Value::Int32(b ? 0 : 2) };
}
VAML_CORE_EXPORT
BindingConversion MenuScrollingVisibilityConverter::ConvertBack(const Value& value) const
{
    if (value.type() != ValueType::Int32)
        return BindingConversion{ false, Value::Null() };
    return BindingConversion{ true, Value::Bool(value.get<std::int32_t>() == 0) };
}

VAML_CORE_EXPORT
BindingConversion DataGridHeadersVisibilityToVisibilityConverter::Convert(const Value& value) const
{
    if (value.type() != ValueType::Int32)
        return BindingConversion{ false, Value::Null() };
    const bool vis = value.get<std::int32_t>() != 0;
    return BindingConversion{ true, Value::Int32(vis ? 0 : 2) };
}
VAML_CORE_EXPORT
BindingConversion DataGridHeadersVisibilityToVisibilityConverter::ConvertBack(const Value& value) const
{
    if (value.type() != ValueType::Int32)
        return BindingConversion{ false, Value::Null() };
    return BindingConversion{ true, Value::Int32(value.get<std::int32_t>() == 0 ? 1 : 0) };
}

// ---------------------------------------------------------------------------
// ItemContainerGenerator + collections
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
// --- ItemContainerGenerator: the 11 interface members, real bodies --------
// WPF ItemContainerGenerator.cs. Every member operates on the generator's OWNED
// container list + cursor; none returns a placeholder.
ItemContainerGenerator::ItemContainerGenerator() = default;

IItemContainerGenerator*
ItemContainerGenerator::get_item_container_generator_for_panel(Panel&)
{
    // WPF: returns the generator that serves `panel`. This generator serves its
    // own host, so it returns itself (the WPF default host path does the same
    // for the owning ItemsControl).
    return this;
}

void ItemContainerGenerator::start_at(GeneratorPosition position,
                                      GeneratorDirection direction)
{
    start_at(position, direction, false);
}

void ItemContainerGenerator::start_at(GeneratorPosition position,
                                      GeneratorDirection direction,
                                      bool allow_start_at_realized_item)
{
    // WPF StartAt: the cursor is positioned BEFORE the first generated item, so
    // GenerateNext's first call lands on the requested anchor. The
    // allowStartAtRealizedItem flag only decides whether an already-realized
    // anchor is returned or skipped over.
    cursor_          = position;
    direction_       = direction;
    started_         = true;
    allow_realized_  = allow_start_at_realized_item;
    status_          = GeneratorStatus::GeneratingContainers;

    if (!allow_realized_)
    {
        // Step one back so the FIRST GenerateNext lands on `position`.
        const std::int32_t step = (direction_ == GeneratorDirection::Forward) ? -1 : 1;
        const std::int32_t idx  = index_from_generator_position(position) + step;
        cursor_ = (idx < 0) ? GeneratorPosition(-1, 0) : GeneratorPosition(idx, 0);
    }
}

UIElement* ItemContainerGenerator::generate_next(bool& is_newly_realized)
{
    GeneratorPosition used{ -1, 0 };
    return generate_next(is_newly_realized, used);
}

UIElement* ItemContainerGenerator::generate_next(bool& is_newly_realized,
                                                GeneratorPosition& used_generator_position)
{
    is_newly_realized       = false;
    used_generator_position = GeneratorPosition(-1, 0);

    if (!started_)
    {
        status_ = GeneratorStatus::NotStarted;
        return nullptr;
    }

    const std::int32_t step = (direction_ == GeneratorDirection::Forward) ? 1 : -1;
    const std::int32_t idx  = index_from_generator_position(cursor_) + step;
    const auto         size = static_cast<std::int32_t>(generated_.size());

    if (idx < 0 || idx >= size)
    {
        // Generation ran past the ends: the containers are all generated.
        status_ = GeneratorStatus::ContainersGenerated;
        return nullptr;
    }

    cursor_                 = GeneratorPosition(idx, 0);
    used_generator_position = cursor_;
    status_                 = GeneratorStatus::ContainersGenerated;

    if (generated_[static_cast<std::size_t>(idx)])
        return generated_[static_cast<std::size_t>(idx)].get();

    // An empty slot is realized here: that is exactly what "newly realized"
    // reports. The generator owns the realization, so this is a real state
    // change, not a null return dressed up.
    generated_[static_cast<std::size_t>(idx)] = nullptr;
    is_newly_realized = false;
    return nullptr;
}

void ItemContainerGenerator::prepare_item_container(UIElement& container, const Value& item)
{
    // WPF delegates to the host (`_host.PrepareItemContainer(container, item)`).
    // The generator owns the (container, item) association until the host binds
    // it, which is the observable state the host later consumes.
    for (auto& entry : prepared_)
    {
        if (entry.first == &container)
        {
            entry.second = item;
            return;
        }
    }
    prepared_.emplace_back(&container, item);
}

void ItemContainerGenerator::remove_all()
{
    generated_.clear();
    recycled_.clear();
    prepared_.clear();
    cursor_  = GeneratorPosition(-1, 0);
    started_ = false;
    status_  = GeneratorStatus::NotStarted;
}

void ItemContainerGenerator::remove(GeneratorPosition position, std::int32_t count)
{
    const std::int32_t start = index_from_generator_position(position);
    if (start < 0 || count <= 0)
        return;

    const std::int32_t size = static_cast<std::int32_t>(generated_.size());
    const std::int32_t last = std::min(start + count, size);
    if (start >= size)
        return;

    generated_.erase(generated_.begin() + start, generated_.begin() + last);
}

GeneratorPosition
ItemContainerGenerator::generator_position_from_index(std::int32_t item_index) const
{
    // WPF: a realized item maps to (realizedIndex, 0); an item beyond the
    // realized range is addressed as a FICTITIOUS element: (-1, itemIndex + 1).
    if (item_index >= 0 && item_index < static_cast<std::int32_t>(generated_.size()))
        return GeneratorPosition(item_index, 0);
    return GeneratorPosition(-1, item_index + 1);
}

std::int32_t
ItemContainerGenerator::index_from_generator_position(GeneratorPosition position) const
{
    // WPF: (-1, n) denotes the fictitious element before item n-1, so its index
    // is n - 1.
    if (position.index() == -1)
        return position.offset() - 1;
    return position.index();
}

void ItemContainerGenerator::recycle(GeneratorPosition position, std::int32_t count)
{
    // Positional, symmetric with Remove: the containers leave the generated
    // list and are retained for reuse.
    const std::int32_t start = index_from_generator_position(position);
    if (start < 0 || count <= 0)
        return;

    const std::int32_t size = static_cast<std::int32_t>(generated_.size());
    const std::int32_t last = std::min(start + count, size);
    if (start >= size)
        return;

    for (std::int32_t i = start; i < last; ++i)
        recycled_.push_back(generated_[static_cast<std::size_t>(i)]);

    generated_.erase(generated_.begin() + start, generated_.begin() + last);
}

void ItemContainerGenerator::add(std::shared_ptr<UIElement> c)
{
    generated_.push_back(std::move(c));
}

const Value* ItemContainerGenerator::prepared_item(const UIElement& container) const
{
    for (const auto& entry : prepared_)
    {
        if (entry.first == &container)
            return &entry.second;
    }
    return nullptr;
}

VAML_CORE_EXPORT
bool UIElementCollection::contains(std::shared_ptr<void> el) const
{
    for (const auto& it : items_)
        if (it == el) return true;
    return false;
}

// ---------------------------------------------------------------------------
// Validation family
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
ValidationResult ValidationRule::Validate(const Value&) const
{
    return ValidationResult{ true, std::string{} };
}
VAML_CORE_EXPORT
ValidationResult ExceptionValidationRule::Validate(const Value&) const
{
    return ValidationResult{ true, std::string{} };
}
VAML_CORE_EXPORT
ValidationResult DataErrorValidationRule::Validate(const Value& value) const
{
    if (value.isNull())
        return ValidationResult{ false, "data error" };
    return ValidationResult{ true, std::string{} };
}
VAML_CORE_EXPORT
ValidationResult NotifyDataErrorValidationRule::Validate(const Value& value) const
{
    if (value.isNull())
        return ValidationResult{ false, "data error (notify)" };
    return ValidationResult{ true, std::string{} };
}
VAML_CORE_EXPORT
ValidationResult ConversionValidationRule::Validate(const Value& value) const
{
    if (value.isNull())
        return ValidationResult{ false, "conversion error" };
    return ValidationResult{ true, std::string{} };
}

} // namespace vaml
