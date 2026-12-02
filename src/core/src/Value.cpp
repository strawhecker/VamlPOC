// S030 - Value out-of-line definitions: lifetime (dtor/copy/move), the union copy
// helper, equality, and the type-mismatch throw path.
//
// S1505: single raw tagged union (S145-minimal). Lifetime is managed here by hand.
// D1 FIXED: the move ctor/assign MOVE every owning tag (String, Object, Brush,
//           Transform, Geometry, ItemCollection, FlowDocument) — no Object/Geometry
//           leak via copy_union()+Null.
// D2 FIXED: move-assign PLACEMENT-NEWs Brush/Transform/Geometry/ItemCollection/
//           FlowDocument (never assign-to-destroyed-slot UB).

#include "vaml/core/Value.h"

#include "vaml/core/Brush.h"          // shared_ptr<Brush> payload
#include "vaml/core/ItemCollection.h" // shared_ptr<ItemCollection> payload (deep compare)

#include <cstdio>
#include <utility>

namespace vaml {

namespace {

const char* type_name(ValueType t) noexcept
{
    switch (t)
    {
        case ValueType::Null:       return "Null";
        case ValueType::Bool:       return "Bool";
        case ValueType::Int32:      return "Int32";
        case ValueType::Int64:      return "Int64";
        case ValueType::Float:      return "Float";
        case ValueType::Double:     return "Double";
        case ValueType::String:     return "String";
        case ValueType::Color:      return "Color";
        case ValueType::Thickness:  return "Thickness";
        case ValueType::BrushId:    return "BrushId";
        case ValueType::UntypedPtr: return "UntypedPtr";
        case ValueType::Matrix2D:   return "Matrix2D";
        case ValueType::GridLength: return "GridLength";
        case ValueType::Brush:      return "Brush";
        case ValueType::Transform:  return "Transform";
        case ValueType::Geometry:   return "Geometry";
        case ValueType::Point:      return "Point";
        case ValueType::Object:     return "Object";
        case ValueType::ItemCollection: return "ItemCollection";
        case ValueType::FlowDocument:   return "FlowDocument";
    }
    return "<invalid>";
}

} // namespace

// Reconstructs a copy of src's active union member into dst (freshly constructed).
VAML_CORE_EXPORT
void Value::copy_union(Value::Storage& dst, const Value::Storage& src, ValueType t)
{
    switch (t)
    {
        case ValueType::Bool:       new (&dst) bool(src.asBool); break;
        case ValueType::Int32:      new (&dst) std::int32_t(src.asInt32); break;
        case ValueType::Int64:      new (&dst) std::int64_t(src.asInt64); break;
        case ValueType::Float:      new (&dst) float(src.asFloat); break;
        case ValueType::Double:     new (&dst) double(src.asDouble); break;
        case ValueType::String:     new (&dst) std::u16string(src.asString); break;
        case ValueType::Color:      new (&dst) vaml::Color(src.asColor); break;
        case ValueType::Thickness:  new (&dst) vaml::Thickness(src.asThickness); break;
        case ValueType::GridLength: new (&dst) vaml::GridLength(src.asGridLength); break;
        case ValueType::Matrix2D:   new (&dst) vaml::Matrix2D(src.asMatrix2D); break;
        case ValueType::BrushId:    new (&dst) std::int32_t(src.asInt32); break;
        case ValueType::UntypedPtr: new (&dst) void*(src.asPtr); break;
        case ValueType::Brush:      new (&dst) std::shared_ptr<::vaml::Brush>(src.asBrush); break;
        case ValueType::Transform:  new (&dst) std::shared_ptr<::vaml::Transform>(src.asTransform); break;
        case ValueType::Geometry:   new (&dst) std::shared_ptr<::vaml::Geometry>(src.asGeometry); break;
        case ValueType::Point:      new (&dst) vaml::Point(src.asPoint); break;
        case ValueType::Object:     new (&dst) std::u16string(src.asString); break;
        case ValueType::ItemCollection: new (&dst) std::shared_ptr<::vaml::ItemCollection>(src.asItemCollection); break;
        case ValueType::FlowDocument:   new (&dst) std::shared_ptr<::vaml::FlowDocument>(src.asFlowDocument); break;
        case ValueType::Null:       break; // no union member
    }
}

VAML_CORE_EXPORT
Value::~Value()
{
    switch (type_)
    {
        case ValueType::String:
        case ValueType::Object:     storage_.asString.~basic_string(); break;
        case ValueType::Brush:      storage_.asBrush.~shared_ptr(); break;
        case ValueType::Transform:  storage_.asTransform.~shared_ptr(); break;
        case ValueType::Geometry:   storage_.asGeometry.~shared_ptr(); break;
        case ValueType::ItemCollection: storage_.asItemCollection.~shared_ptr(); break;
        case ValueType::FlowDocument:   storage_.asFlowDocument.~shared_ptr(); break;
        default: break; // trivial payload (or Null): nothing to destroy
    }
}

VAML_CORE_EXPORT
Value::Value(const Value& other)
    : type_(other.type_)
{
    copy_union(storage_, other.storage_, type_);
}

VAML_CORE_EXPORT
Value& Value::operator=(const Value& other)
{
    if (this == &other)
    {
        return *this;
    }
    // Destroy current owning payload, then rebuild from other.
    if (type_ == ValueType::String || type_ == ValueType::Object)
    {
        storage_.asString.~basic_string();
    }
    else if (type_ == ValueType::Brush)
    {
        storage_.asBrush.~shared_ptr();
    }
    else if (type_ == ValueType::Transform)
    {
        storage_.asTransform.~shared_ptr();
    }
    else if (type_ == ValueType::Geometry)
    {
        storage_.asGeometry.~shared_ptr();
    }
    else if (type_ == ValueType::ItemCollection)
    {
        storage_.asItemCollection.~shared_ptr();
    }
    else if (type_ == ValueType::FlowDocument)
    {
        storage_.asFlowDocument.~shared_ptr();
    }
    type_ = other.type_;
    copy_union(storage_, other.storage_, type_);
    return *this;
}

VAML_CORE_EXPORT
Value::Value(Value&& other) noexcept
    : type_(other.type_)
{
    // D1: MOVE every owning tag (never copy_union + Null => leak).
    switch (type_)
    {
        case ValueType::String:
        case ValueType::Object:
            new (&storage_) std::u16string(std::move(other.storage_.asString)); break;
        case ValueType::Brush:
            new (&storage_) std::shared_ptr<::vaml::Brush>(std::move(other.storage_.asBrush)); break;
        case ValueType::Transform:
            new (&storage_) std::shared_ptr<::vaml::Transform>(std::move(other.storage_.asTransform)); break;
        case ValueType::Geometry:
            new (&storage_) std::shared_ptr<::vaml::Geometry>(std::move(other.storage_.asGeometry)); break;
        case ValueType::ItemCollection:
            new (&storage_) std::shared_ptr<::vaml::ItemCollection>(std::move(other.storage_.asItemCollection)); break;
        case ValueType::FlowDocument:
            new (&storage_) std::shared_ptr<::vaml::FlowDocument>(std::move(other.storage_.asFlowDocument)); break;
        default:
            copy_union(storage_, other.storage_, type_); break;
    }
    other.type_ = ValueType::Null;
}

VAML_CORE_EXPORT
Value& Value::operator=(Value&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    // Destroy current owning payload.
    if (type_ == ValueType::String || type_ == ValueType::Object)
    {
        storage_.asString.~basic_string();
    }
    else if (type_ == ValueType::Brush)
    {
        storage_.asBrush.~shared_ptr();
    }
    else if (type_ == ValueType::Transform)
    {
        storage_.asTransform.~shared_ptr();
    }
    else if (type_ == ValueType::Geometry)
    {
        storage_.asGeometry.~shared_ptr();
    }
    else if (type_ == ValueType::ItemCollection)
    {
        storage_.asItemCollection.~shared_ptr();
    }
    else if (type_ == ValueType::FlowDocument)
    {
        storage_.asFlowDocument.~shared_ptr();
    }

    type_ = other.type_;
    // D2: PLACEMENT-NEW every owning tag (never assign-to-destroyed-slot UB).
    switch (type_)
    {
        case ValueType::String:
        case ValueType::Object:
            new (&storage_) std::u16string(std::move(other.storage_.asString)); break;
        case ValueType::Brush:
            new (&storage_) std::shared_ptr<::vaml::Brush>(std::move(other.storage_.asBrush)); break;
        case ValueType::Transform:
            new (&storage_) std::shared_ptr<::vaml::Transform>(std::move(other.storage_.asTransform)); break;
        case ValueType::Geometry:
            new (&storage_) std::shared_ptr<::vaml::Geometry>(std::move(other.storage_.asGeometry)); break;
        case ValueType::ItemCollection:
            new (&storage_) std::shared_ptr<::vaml::ItemCollection>(std::move(other.storage_.asItemCollection)); break;
        case ValueType::FlowDocument:
            new (&storage_) std::shared_ptr<::vaml::FlowDocument>(std::move(other.storage_.asFlowDocument)); break;
        default:
            copy_union(storage_, other.storage_, type_); break;
    }
    other.type_ = ValueType::Null;
    return *this;
}

VAML_CORE_EXPORT
bool Value::operator==(const Value& other) const noexcept
{
    if (type_ != other.type_)
    {
        return false;
    }

    switch (type_)
    {
        case ValueType::Null:       return true;
        case ValueType::Bool:       return storage_.asBool == other.storage_.asBool;
        case ValueType::Int32:      return storage_.asInt32 == other.storage_.asInt32;
        case ValueType::Int64:      return storage_.asInt64 == other.storage_.asInt64;
        case ValueType::Float:      return storage_.asFloat == other.storage_.asFloat;
        case ValueType::Double:     return storage_.asDouble == other.storage_.asDouble;
        case ValueType::String:     return storage_.asString == other.storage_.asString;
        case ValueType::Color:      return storage_.asColor == other.storage_.asColor;
        case ValueType::Thickness:  return storage_.asThickness == other.storage_.asThickness;
        case ValueType::GridLength: return storage_.asGridLength == other.storage_.asGridLength;
        case ValueType::Matrix2D:   return storage_.asMatrix2D == other.storage_.asMatrix2D;
        case ValueType::BrushId:    return storage_.asInt32 == other.storage_.asInt32;
        case ValueType::UntypedPtr: return storage_.asPtr == other.storage_.asPtr;
        case ValueType::Brush:      return storage_.asBrush == other.storage_.asBrush;
        case ValueType::Transform:  return storage_.asTransform == other.storage_.asTransform;
        case ValueType::Geometry:   return storage_.asGeometry == other.storage_.asGeometry;
        case ValueType::Point:      return storage_.asPoint == other.storage_.asPoint;
        case ValueType::Object:     return storage_.asString == other.storage_.asString;
        case ValueType::ItemCollection:
            if (!storage_.asItemCollection || !other.storage_.asItemCollection)
            {
                return storage_.asItemCollection == other.storage_.asItemCollection;
            }
            return *storage_.asItemCollection == *other.storage_.asItemCollection;
        case ValueType::FlowDocument:
            return storage_.asFlowDocument == other.storage_.asFlowDocument;
    }
    return false;
}

VAML_CORE_EXPORT
[[noreturn]] void Value::throw_mismatch(ValueType actual) const
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "Value type mismatch: stored tag is '%s'",
                  type_name(actual));
    throw ValueTypeMismatch(buf);
}

} // namespace vaml
