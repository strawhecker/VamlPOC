// [S1503] vaml::ItemCollection — the C++ mirror of WPF's ItemCollection
// (System.Windows.Controls.ItemCollection : ObservableCollection<object>).
//
// WPF truth: ItemsControl.Items returns an ItemCollection whose element type is
// `object`. Here each element is a vaml::Value (the universal VAML "object"),
// so an ItemCollection is a std::vector<Value>. This is the payload carried by
// ValueType::ItemCollection (see Value.h — the DP `Items` / `ItemsSource`).
#pragma once

#include "vaml/core/Value.h"

#include <cstddef>
#include <utility>
#include <vector>

namespace vaml {

class ItemCollection {
public:
    ItemCollection() = default;

    void add(Value item) { items_.push_back(std::move(item)); }
    void push_back(Value item) { items_.push_back(std::move(item)); }
    void clear() noexcept { items_.clear(); }
    [[nodiscard]] bool empty() const noexcept { return items_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return items_.size(); }
    [[nodiscard]] std::size_t count() const noexcept { return items_.size(); } // WPF ItemCollection.Count
    [[nodiscard]] const Value& at(std::size_t i) const { return items_.at(i); }
    [[nodiscard]] Value& at(std::size_t i) { return items_.at(i); }
    [[nodiscard]] const std::vector<Value>& items() const noexcept { return items_; }
    [[nodiscard]] std::vector<Value>& items() noexcept { return items_; }

    [[nodiscard]] bool operator==(const ItemCollection& o) const { return items_ == o.items_; }
    [[nodiscard]] bool operator!=(const ItemCollection& o) const { return !(*this == o); }

private:
    std::vector<Value> items_;
};

// S1503 — build an ItemCollection from an authored literal ("a, b, c"), splitting
// on the WPF-item separators (, space tab newline), trimming empties. Each item
// is a Value::String (the authored item literal — WPF's object). Defined
// out-of-line in ItemCollection.cpp (a single strong definition — identical
// inline bodies returning non-trivial types across many TUs trip MSVC LNK1163).
[[nodiscard]] ItemCollection item_collection_from_string(const std::string& src);

// S1503 — join an ItemCollection back to the canonical "a, b, c" display string
// (item strings joined by ", "). Null/empty -> "". Defined out-of-line.
[[nodiscard]] std::string item_collection_join(const ItemCollection& coll);

} // namespace vaml
