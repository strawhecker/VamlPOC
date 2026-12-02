#pragma once
// VAML typeless Value — tag + tagged union storage + type-safe get().
// S030 (Sprint 1, first property-system feature). Foundation for the DP
// property system (S032+) and the value-converter registry (S089).
//
// Storage is a hand-rolled tagged union (NOT std::variant):
//   - the ValueType tag maps 1:1 to the roadmap discriminator list,
//   - the payload layout is stable and explicit (a value a real property
//     system must hold), and
//   - std::string lifetime is managed explicitly (copy/move/destroy).
//
// get<T>() is type-safe: it returns the payload as T and throws
// vaml::ValueTypeMismatch when T is not a valid payload type for the stored
// tag. Hot-path tag check is inline; the throw path is out-of-line in Value.cpp.

#include "vaml/core/Color.h"
#include "vaml/core/Geometry.h"   // S823 Point (RenderTransformOrigin payload)
#include "vaml/core/GridLength.h"
#include "vaml/core/Thickness.h"
#include "vaml/core/Transform.h"
#include "vaml/core/detail/Utf8Convert.h"
#include "vaml/core/export.h"
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vaml {

class Geometry; // forward - Value::Geometry holds shared_ptr<Geometry> (WPF typeof(Geometry) DP payload: UIElement.Clip, Path.Data, ...)
class Brush; // forward — Value::Brush holds a shared_ptr<Brush> (D1 object payload)
class ItemCollection; // forward — Value::ItemCollection holds a shared_ptr<ItemCollection> (S1503)
class FlowDocument;   // forward — Value::FlowDocument holds a shared_ptr<FlowDocument> (S1505): the
                      // WPF-faithful Document value type of FlowDocumentScrollViewer/FlowDocumentReader
                      // (FlowDocumentScrollViewer.cs:349, FlowDocumentReader.cs:532). APPENDED additive.

// Discriminator tags — values follow the roadmap order exactly.
// Underlying type is uint8_t (12 tags, room to grow). Matrix2D is APPENDED
// (S208 additive — enum-stable: existing tags keep their ordinal, so S030's
// stored/round-tripped values and the S034 value-path DPs are unaffected).
enum class ValueType : std::uint8_t
{
    Null = 0,
    Bool,
    Int32,
    Int64,
    Float,
    Double,
    String,
    Color,
    Thickness,
    BrushId,
    UntypedPtr,
    Matrix2D,   // S208: the REAL per-element affine transform (RenderTransform)
    GridLength, // 11k-3: the REAL GridLength value (WPF GridLengthConverter-faithful)
    Brush,      // S643b-1 (closes D1): a REAL Brush OBJECT payload (shared_ptr<Brush>) — the
                // WPF-faithful "the paint DP holds the brush object" read, replacing the
                // scalar BrushId collapse at the public paint surface. APPENDED additive
                // (enum-stable: existing ordinals unchanged).
    Transform,  // S823 (dep:S822): a REAL Transform OBJECT payload
                // (shared_ptr<vaml::Transform>) — the WPF-faithful "the RenderTransform
                // DP holds the Transform object" read (UIElement.cs:1335-1340, typeof
                // (Transform), default Transform.Identity). APPENDED additive.
    Point,      // S823: RenderTransformOrigin (Point, default (0,0), NOT inherited).
    Object,     // S1503: the WPF `object` payload (Selector.SelectedItem / SelectedValue,
                // typeof(object)). Stored in the UTF-16 string storage (asString_) under the
                // Object tag (the selected item as its string literal; get<std::string>() /
                // get<std::u16string>() accept either tag). APPENDED additive.
    ItemCollection, // S1503: ItemsControl.Items / ItemsSource (WPF ItemCollection /
                // IEnumerable). Holds an owned shared_ptr<vaml::ItemCollection>.
                // APPENDED additive.
    FlowDocument, // S1505: FlowDocumentScrollViewer.Document / FlowDocumentReader.Document
                // (WPF typeof(FlowDocument)). Holds an owned shared_ptr<vaml::FlowDocument>.
                // APPENDED additive (enum-stable: existing ordinals unchanged).
    Geometry,   // S1505: real WPF typeof(Geometry) DP payload (UIElement.Clip, Path.Data,
                // GeometryDrawing.Geometry, DrawingGroup.ClipGeometry, CombinedGeometry.Geometry1/2,
                // TextEffect.Clip). Holds an owned shared_ptr<vaml::Geometry>. APPENDED additive.
};

// Thrown by Value::get<T>() when T is not a valid payload type for the tag.
class ValueTypeMismatch : public std::logic_error
{
public:
    explicit ValueTypeMismatch(const char* what) : std::logic_error(what) {}
};

// Maps a C++ payload type to the set of ValueType tags it may be read from.
// Most payloads map to exactly one tag. Two are intentionally shared by two
// tags because the underlying storage is identical:
//   - std::int32_t is the payload of BOTH Int32 and BrushId (BrushId is a
//     tagged scalar id with no dedicated C++ type in S030 — thin by design,
//     no registry contract). get<int32_t> accepts either tag.
//   - void* is the payload of UntypedPtr only.
template <typename T>
struct ValueTypeOf;

template <typename T>
struct ValueTypeOf
{
    // A given type may be readable from one or more tags.
    static constexpr bool accepts(ValueType) noexcept { return false; }
};

template <> struct ValueTypeOf<bool>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Bool; } };
template <> struct ValueTypeOf<std::int32_t>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Int32 || t == ValueType::BrushId; } };
template <> struct ValueTypeOf<std::int64_t>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Int64; } };
template <> struct ValueTypeOf<float>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Float; } };
template <> struct ValueTypeOf<double>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Double; } };
template <> struct ValueTypeOf<std::string>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::String || t == ValueType::Object; } };
// Canonical UTF-16 string view of a String/Object payload (WPF System.String is
// UTF-16 — Length/indices are UTF-16 code units). std::string view above
// converts at the edge; this is the zero-conversion engine-facing accessor.
template <> struct ValueTypeOf<std::u16string>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::String || t == ValueType::Object; } };
template <> struct ValueTypeOf<vaml::Color>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Color; } };
template <> struct ValueTypeOf<vaml::Thickness>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Thickness; } };
template <> struct ValueTypeOf<vaml::GridLength>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::GridLength; } };
template <> struct ValueTypeOf<vaml::Matrix2D>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Matrix2D; } };
template <> struct ValueTypeOf<std::shared_ptr<vaml::Brush>>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Brush; } };
template <> struct ValueTypeOf<std::shared_ptr<vaml::Transform>>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Transform; } };
template <> struct ValueTypeOf<vaml::Point>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Point; } };
template <> struct ValueTypeOf<std::shared_ptr<vaml::ItemCollection>>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::ItemCollection; } };
template <> struct ValueTypeOf<std::shared_ptr<vaml::FlowDocument>>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::FlowDocument; } };
template <> struct ValueTypeOf<std::shared_ptr<vaml::Geometry>>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::Geometry; } };
template <> struct ValueTypeOf<void*>
{ static constexpr bool accepts(ValueType t) noexcept { return t == ValueType::UntypedPtr; } };

class VAML_CORE_EXPORT Value
{
public:
    // --- Factories -----------------------------------------------------
    [[nodiscard]] static Value Null() noexcept { return Value(); }
    [[nodiscard]] static Value Bool(bool v) noexcept { return Value(ValueType::Bool, v); }
    [[nodiscard]] static Value Int32(std::int32_t v) noexcept { return Value(ValueType::Int32, v); }
    [[nodiscard]] static Value Int64(std::int64_t v) noexcept { return Value(ValueType::Int64, v); }
    [[nodiscard]] static Value Float(float v) noexcept { return Value(ValueType::Float, v); }
    [[nodiscard]] static Value Double(double v) noexcept { return Value(ValueType::Double, v); }
    // Canonical storage is UTF-16 (WPF System.String — Length/indices are UTF-16
    // code units; matches the char16_t text engine). The std::string overload is
    // the UTF-8 edge: it converts once to UTF-16 and never stores UTF-8.
    [[nodiscard]] static Value String(std::u16string v) { return Value(ValueType::String, std::move(v)); }
    [[nodiscard]] static Value String(std::string v) { return Value::String(detail::Utf8ToUtf16(v)); }
    [[nodiscard]] static Value Color(vaml::Color v) noexcept { return Value(ValueType::Color, v); }
    [[nodiscard]] static Value Thickness(vaml::Thickness v) noexcept { return Value(ValueType::Thickness, v); }
    [[nodiscard]] static Value GridLength(vaml::GridLength v) noexcept { return Value(ValueType::GridLength, v); }
    [[nodiscard]] static Value Matrix2D(vaml::Matrix2D v) noexcept { return Value(ValueType::Matrix2D, v); }
    // BrushId stores a scalar id (int32 payload) under a dedicated tag. No
    // named registry exists yet (S9 resources / S200+ renderer give ids
    // meaning); S030 stores the id and lets callers retrieve it via
    // get<std::int32_t> — which accepts the BrushId tag.
    [[nodiscard]] static Value BrushId(std::int32_t v) noexcept { return Value(ValueType::BrushId, v); }
    [[nodiscard]] static Value UntypedPtr(void* v) noexcept { return Value(ValueType::UntypedPtr, v); }
    // S643b-1 (closes D1): the REAL Brush OBJECT payload. Holds an owned
    // shared_ptr<Brush> — the WPF-faithful "the paint DP holds the brush object"
    // read (Control.cs:108-124 `(Brush) GetValue(BackgroundProperty)`). WPF's
    // DP layer is generic over object; this is VAML's generic-object payload for
    // the paint DPs. (NOT noexcept: shared_ptr construction can allocate.)
    [[nodiscard]] static Value Brush(std::shared_ptr<::vaml::Brush> v) { return Value(ValueType::Brush, std::move(v)); }
    // S823 — the REAL Transform OBJECT payload. Holds an owned shared_ptr<Transform> —
    // the WPF-faithful "the RenderTransform DP holds the Transform object" read
    // (UIElement.cs:1335-1340). (NOT noexcept: shared_ptr construction can allocate.)
    [[nodiscard]] static Value Transform(std::shared_ptr<::vaml::Transform> v) { return Value(ValueType::Transform, std::move(v)); }
    // S823 — RenderTransformOrigin: a Point (default (0,0), NOT inherited).
    [[nodiscard]] static Value Point(vaml::Point v) noexcept { return Value(ValueType::Point, v); }
    // S1503 — the WPF `object` payload (Selector.SelectedItem / SelectedValue).
    // The boxed runtime value is a string (the selected item literal — WPF's
    // object for a string-backed item); stored in the UTF-16 string union storage
    // under the Object tag (get<std::string>() / get<std::u16string>() accept either tag).
    [[nodiscard]] static Value Object(std::u16string v) { return Value(ValueType::Object, std::move(v)); }
    [[nodiscard]] static Value Object(std::string v) { return Value::Object(detail::Utf8ToUtf16(v)); }
    // S1503 — ItemsControl.Items / ItemsSource (WPF ItemCollection).
    [[nodiscard]] static Value ItemCollection(std::shared_ptr<::vaml::ItemCollection> v) { return Value(ValueType::ItemCollection, std::move(v)); }
    // S1505 — FlowDocument viewer content (WPF typeof(FlowDocument)). Owned shared_ptr<FlowDocument>.
    [[nodiscard]] static Value FlowDocument(std::shared_ptr<::vaml::FlowDocument> v) { return Value(ValueType::FlowDocument, std::move(v)); }
    // S1505 - real WPF typeof(Geometry) DP payload (UIElement.Clip, Path.Data, ...). Owned shared_ptr<Geometry>.
    [[nodiscard]] static Value Geometry(std::shared_ptr<::vaml::Geometry> v) { return Value(ValueType::Geometry, std::move(v)); }

    // --- Introspection -------------------------------------------------
    [[nodiscard]] ValueType type() const noexcept { return type_; }
    [[nodiscard]] bool isNull() const noexcept { return type_ == ValueType::Null; }

    // --- Type-safe accessor --------------------------------------------
    // Returns a copy of the stored payload (std::string by copy). Throws
    // ValueTypeMismatch when T is not a valid payload type for the stored
    // tag. The tag check is inline (hot path); the throw path is out-of-line.
    template <typename T>
    [[nodiscard]] T get() const
    {
        if (ValueTypeOf<T>::accepts(type_))
        {
            return read<T>();
        }
        throw_mismatch(type_);
    }

    // --- Equality -------------------------------------------------------
    // Same tag + equal payload (string/color/thickness compared by value).
    [[nodiscard]] bool operator==(const Value& other) const noexcept;

    // --- Lifetime management (non-trivial union members) ----------------
    ~Value();
    Value(const Value&);
    Value& operator=(const Value&);
    Value(Value&& other) noexcept;
    Value& operator=(Value&& other) noexcept;

private:
    // Data members first so the nested Storage type is visible to the
    // member-function declarations below (member declarations look up names
    // only among members declared before them).

    ValueType type_ = ValueType::Null;

    // S1505: single raw tagged union — S145-minimal (all payloads overlap; reads are
    // direct, branchless union loads). Lifetime is managed out-of-line in Value.cpp
    // (dtor / copy / move / copy_union), with D1 (Object/Geometry move) and
    // D2 (Brush/Transform placement-new) fixed.
    union Storage
    {
        Storage() noexcept {}
        ~Storage() noexcept {}

        bool            asBool;
        std::int32_t    asInt32;
        std::int64_t    asInt64;
        float           asFloat;
        double          asDouble;
        std::u16string  asString;   // canonical UTF-16 (WPF System.String); UTF-8 only at the edge
        vaml::Color     asColor;
        vaml::Thickness asThickness;
        vaml::GridLength asGridLength;
        vaml::Matrix2D  asMatrix2D;
        void*           asPtr; // UntypedPtr
        std::shared_ptr<::vaml::Brush> asBrush;
        std::shared_ptr<::vaml::Transform> asTransform;
        std::shared_ptr<::vaml::Geometry> asGeometry; // S1505 typeof(Geometry) DP payload
        vaml::Point     asPoint;
        std::shared_ptr<::vaml::ItemCollection> asItemCollection;
        std::shared_ptr<::vaml::FlowDocument> asFlowDocument;
    } storage_;

    // Reconstructs src's active union member into dst (freshly constructed).
    static void copy_union(Storage& dst, const Storage& src, ValueType t);

    // Out-of-line throw (defined in Value.cpp).
    [[noreturn]] void throw_mismatch(ValueType actual) const;

    // Member read-by-type (inline). Precondition: ValueTypeOf<T>::accepts(type_).
    // NOT noexcept: read<std::string> returns by copy and may allocate/throw.
    // (Scalar specializations below re-add noexcept individually.)
    template <typename T>
    [[nodiscard]] T read() const;

    Value() noexcept = default;

    // Placement-new into the union; String forwards/moves its std::string.
    // NOT noexcept: construction of a std::string payload may allocate and
    // throw. (Scalar factories stay noexcept — their payloads are trivially
    // constructible, so no throw can actually escape; the noexcept there is
    // accurate.)
    template <typename T>
    Value(ValueType t, T&& payload) : type_(t)
    {
        new (&storage_) std::decay_t<T>(std::forward<T>(payload));
    }
};

// --- read<T>() definitions (inline, after the members are visible) ------
// Exception spec deliberately omits noexcept on every specialization so it
// matches the primary template declaration (which must permit throw for
// read<std::string>); Clang rejects a mismatched exception spec between a
// template and its explicit specialization.

template <>
[[nodiscard]] inline bool Value::read<bool>() const { return storage_.asBool; }

template <>
[[nodiscard]] inline std::int32_t Value::read<std::int32_t>() const { return storage_.asInt32; }

template <>
[[nodiscard]] inline std::int64_t Value::read<std::int64_t>() const { return storage_.asInt64; }

template <>
[[nodiscard]] inline float Value::read<float>() const { return storage_.asFloat; }

template <>
[[nodiscard]] inline double Value::read<double>() const { return storage_.asDouble; }

template <>
[[nodiscard]] inline std::u16string Value::read<std::u16string>() const { return storage_.asString; }

template <>
[[nodiscard]] inline std::string Value::read<std::string>() const { return detail::Utf16ToUtf8(storage_.asString); }

template <>
[[nodiscard]] inline vaml::Color Value::read<vaml::Color>() const { return storage_.asColor; }

template <>
[[nodiscard]] inline vaml::Thickness Value::read<vaml::Thickness>() const { return storage_.asThickness; }

template <>
[[nodiscard]] inline vaml::GridLength Value::read<vaml::GridLength>() const { return storage_.asGridLength; }

template <>
[[nodiscard]] inline vaml::Matrix2D Value::read<vaml::Matrix2D>() const { return storage_.asMatrix2D; }

template <>
[[nodiscard]] inline void* Value::read<void*>() const { return storage_.asPtr; }

template <>
[[nodiscard]] inline std::shared_ptr<::vaml::Brush> Value::read<std::shared_ptr<::vaml::Brush>>() const
{
    return storage_.asBrush;
}

template <>
[[nodiscard]] inline std::shared_ptr<::vaml::Transform> Value::read<std::shared_ptr<::vaml::Transform>>() const
{
    return storage_.asTransform;
}

template <>
[[nodiscard]] inline std::shared_ptr<::vaml::Geometry> Value::read<std::shared_ptr<::vaml::Geometry>>() const
{
    return storage_.asGeometry;
}

template <>
[[nodiscard]] inline vaml::Point Value::read<vaml::Point>() const
{
    return storage_.asPoint;
}

template <>
[[nodiscard]] inline std::shared_ptr<::vaml::ItemCollection> Value::read<std::shared_ptr<::vaml::ItemCollection>>() const
{
    return storage_.asItemCollection;
}

template <>
[[nodiscard]] inline std::shared_ptr<::vaml::FlowDocument> Value::read<std::shared_ptr<::vaml::FlowDocument>>() const
{
    return storage_.asFlowDocument;
}

} // namespace vaml
