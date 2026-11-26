// S1503 — item_collection_from_string / item_collection_join out-of-line
// definitions. Kept here (single strong COMDAT) rather than as inline header
// functions: identical inline bodies returning non-trivial types (std::string /
// ItemCollection) in every TU that includes ItemCollection.h trip MSVC's
// LNK1163 ("invalid selection for COMDAT section").
#include "vaml/core/ItemCollection.h"

#include <string>
#include <vector>

namespace vaml {

ItemCollection item_collection_from_string(const std::string& src)
{
    ItemCollection coll;
    std::string cur;
    for (const char c : src)
    {
        if (c == ',' || c == ' ' || c == '\t' || c == '\r' || c == '\n')
        {
            if (!cur.empty())
            {
                coll.add(Value::String(cur));
                cur.clear();
            }
        }
        else
        {
            cur.push_back(c);
        }
    }
    if (!cur.empty())
    {
        coll.add(Value::String(cur));
    }
    return coll;
}

std::string item_collection_join(const ItemCollection& coll)
{
    std::string out;
    for (std::size_t i = 0; i < coll.size(); ++i)
    {
        if (i != 0)
        {
            out += ", ";
        }
        const Value& v = coll.at(i);
        out += (v.type() == ValueType::String) ? v.get<std::string>() : std::string{};
    }
    return out;
}

} // namespace vaml
