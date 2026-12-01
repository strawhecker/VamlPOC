// S1583 (dep:S1578_7, Sprint 11dh) — VBAML char-array-at-rest + resolve-at-load
// PINS (compiled-path / S7 half).
//
// The vbaml already stores authored NAMES (char arrays) in the schema string
// table and resolves them to numeric ids at LOAD via the S1578_7 codec. This
// step pins the guarantees the sprint cares about, plus the two strictness
// fixes the reader needed:
//
//   1. UNKNOWN PROPERTY / UNKNOWN TYPE produce the structured VBamlException at
//      load (UnknownProperty / UnknownType) — already fail-closed; pinned here.
//   2. BINDING-TARGET STRICTNESS: a {Binding} whose TARGET key is not a real DP
//      throws UnknownProperty at load (closing the non-binding-vs-binding
//      asymmetry; a property-binding to an event is a property error too).
//   3. CLASSIFIER PRECEDENCE (directive -> property -> event): a key that is a
//      real DP wins over a declared event name on the compiled path too.
//   4. CHAR-ARRAY AT REST: the persisted blob carries the authored NAMES in its
//      string table (self-describing, diffable, survives block renumbering) —
//      verified by decoding the schema and finding the element type + property
//      name strings.
//   5. UTF-8 PASSTHROUGH: a multibyte UTF-8 value round-trips byte-exact through
//      compile -> bytes -> decode -> load (ordinal/byte-exact compare, no
//      transcoding).
//   6. RE-EMIT IDENTITY: encode(decode(encode(prog))) is byte-identical, and the
//      loaded numeric identity is name-derived (the same authored names resolve
//      to the same ids on a re-load).
//
// ADR-018 zero locks. Uses the Shouldly vocabulary.

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/tools/Vamlc.h"                 // CompiledProgram / compile / compile_to_bytes
#include "vaml/tools/VBamlReader.h"           // VBamlReader / VBamlException / VBamlError
#include "vaml/tools/vbaml/VbamlSchema.h"     // Schema / SchemaBuilder
#include "vaml/tools/vbaml/VbamlSerializer.h" // encode / decode / decode_schema

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DependencyProperty.h"     // resolve target DP for the readback
#include "vaml/core/Element.h"                // register_builtin_elements
#include "vaml/core/PropertyCodec.h"          // codec::resolve_for_element
#include "vaml/core/Value.h"

#include <cstdint>
#include <string>
#include <vector>

using vaml::DependencyObject;
using vaml::tools::AttributeRecord;
using vaml::tools::CompiledProgram;
using vaml::tools::ElementRecord;
using vaml::tools::VBamlError;
using vaml::tools::VBamlException;
using vaml::tools::VBamlReader;

namespace {

// Reads a String-typed DP off a loaded element via its numeric PropertyId.
std::string read_string_dp(vaml::DependencyObject* root, const char* name,
                           const char* elementType)
{
    const vaml::DependencyProperty* dp = vaml::codec::resolve_for_element(name, elementType);
    if (dp == nullptr || root == nullptr)
    {
        return "<no-dp>";
    }
    const vaml::Value v = root->Get(dp->property_id());
    return v.get<std::string>();
}

bool schema_has_string(const vaml::tools::vbaml::Schema& s, const std::string& needle)
{
    for (const std::string& str : s.strings)
    {
        if (str == needle)
        {
            return true;
        }
    }
    return false;
}

} // namespace

// 1a. Unknown PROPERTY fails closed at load.
TEST_CASE("S1583: VBamlReader throws UnknownProperty for an unknown attribute")
{
    vaml::register_builtin_elements();
    const std::vector<std::uint8_t> bytes =
        vaml::tools::compile_to_bytes("<Button S1583NoSuchProp=\"x\"/>");
    VBamlReader reader;
    bool threw = false;
    try
    {
        (void)reader.Load(bytes);
    }
    catch (const VBamlException& e)
    {
        threw = true;
        SHOULD(ShouldlyIntegral(static_cast<int>(e.kind()))
                   .ShouldBe(static_cast<int>(VBamlError::UnknownProperty)));
    }
    SHOULD(ShouldlyIntegral(threw).ShouldBe(1));
}

// 1b. Unknown ELEMENT TYPE fails closed at load (built from a hand-authored blob
// so the compiler's own ResolveFailed does not pre-empt the reader pin).
TEST_CASE("S1583: VBamlReader throws UnknownType for an unknown element type")
{
    vaml::register_builtin_elements();
    vaml::tools::vbaml::SchemaBuilder builder;
    (void)builder.type_token("S1583NoSuchElement");
    const vaml::tools::vbaml::Schema schema = builder.flush();

    CompiledProgram prog;
    ElementRecord e;
    e.id = 0;
    e.typeToken = "S1583NoSuchElement";
    prog.elements.push_back(e);

    const std::vector<std::uint8_t> bytes = vaml::tools::vbaml::encode(prog, schema);
    VBamlReader reader;
    bool threw = false;
    try
    {
        (void)reader.Load(bytes);
    }
    catch (const VBamlException& ex)
    {
        threw = true;
        SHOULD(ShouldlyIntegral(static_cast<int>(ex.kind()))
                   .ShouldBe(static_cast<int>(VBamlError::UnknownType)));
    }
    SHOULD(ShouldlyIntegral(threw).ShouldBe(1));
}

// 2. Binding-target strictness: a {Binding} on an unknown target DP fails loud
// at LOAD. Hand-built blob (the compiler's own static validator would reject a
// typo'd binding earlier for authored text, so we exercise the READER's load-time
// guard directly — the release reader consumes arbitrary bytes).
TEST_CASE("S1583: a {Binding} on an unknown target DP throws UnknownProperty at load")
{
    vaml::register_builtin_elements();
    vaml::tools::vbaml::SchemaBuilder builder;
    (void)builder.type_token("Button");
    (void)builder.prop_token("S1583NoSuchBoundProp");
    (void)builder.intern("{Binding X}");
    (void)builder.intern("X"); // bindingPath
    const vaml::tools::vbaml::Schema schema = builder.flush();

    CompiledProgram prog;
    ElementRecord e;
    e.id = 0;
    e.typeToken = "Button";
    AttributeRecord a;
    a.key = "S1583NoSuchBoundProp";
    a.value = "{Binding X}";
    a.isExtension = true;
    a.isBinding = true;
    a.bindingPath = "X";
    e.attributes.push_back(a);
    prog.elements.push_back(e);

    const std::vector<std::uint8_t> bytes = vaml::tools::vbaml::encode(prog, schema);
    VBamlReader reader;
    bool threw = false;
    try
    {
        (void)reader.Load(bytes);
    }
    catch (const VBamlException& ex)
    {
        threw = true;
        SHOULD(ShouldlyIntegral(static_cast<int>(ex.kind()))
                   .ShouldBe(static_cast<int>(VBamlError::UnknownProperty)));
    }
    SHOULD(ShouldlyIntegral(threw).ShouldBe(1));
}

// 3. Classifier precedence (property-first) on the compiled path: a DP key that
// is ALSO a declared event name is a PROPERTY, not an event record.
TEST_CASE("S1583: compiled-path property-first precedence — a DP key is not an event")
{
    vaml::register_builtin_elements();
    const std::vector<std::uint8_t> bytes =
        vaml::tools::compile_to_bytes("<TextBlock Text=\"hi\"/>");
    VBamlReader reader;
    reader.register_event("Text"); // declare the DP name as an "event" — property must win
    std::unique_ptr<DependencyObject> root = reader.Load(bytes);
    SHOULD(ShouldlyIntegral(root != nullptr).ShouldBe(1));
    SHOULD(ShouldlyIntegral(reader.deferred_event_handlers().size()).ShouldBe(0u));
    SHOULD(ShouldlyString(read_string_dp(root.get(), "Text", "TextBlock")).ShouldBe(std::string("hi")));
}

// 4. CHAR-ARRAY AT REST: the blob's string table carries the authored NAMES.
TEST_CASE("S1583: the persisted blob stores char-array names (self-describing)")
{
    vaml::register_builtin_elements();
    const std::vector<std::uint8_t> bytes =
        vaml::tools::compile_to_bytes("<TextBlock Text=\"Hello\"/>");
    const vaml::tools::vbaml::Schema schema = vaml::tools::vbaml::decode_schema(bytes);
    // The element type name + the property name are stored as strings (char
    // arrays), not opaque numeric ids — so the format is self-describing and a
    // block renumber cannot silently mis-map it.
    SHOULD(ShouldlyIntegral(schema_has_string(schema, "TextBlock")).ShouldBe(1));
    SHOULD(ShouldlyIntegral(schema_has_string(schema, "Text")).ShouldBe(1));
}

// 5. UTF-8 byte-exact passthrough (no transcoding): "h<é>llo<☃>".
TEST_CASE("S1583: a multibyte UTF-8 value round-trips byte-exact through the blob")
{
    vaml::register_builtin_elements();
    const std::string utf8 = "h\xC3\xA9llo\xE2\x98\x83"; // héllo + U+2603 snowman
    const std::vector<std::uint8_t> bytes =
        vaml::tools::compile_to_bytes("<TextBlock Text=\"" + utf8 + "\"/>");
    VBamlReader reader;
    std::unique_ptr<DependencyObject> root = reader.Load(bytes);
    SHOULD(ShouldlyIntegral(root != nullptr).ShouldBe(1));
    SHOULD(ShouldlyString(read_string_dp(root.get(), "Text", "TextBlock")).ShouldBe(utf8));
}

// 6. Re-emit identity: encode(decode(bytes)) == bytes, and a re-load reproduces
// the same name-derived numeric identity.
TEST_CASE("S1583: encode(decode(bytes)) reproduces the bytes; re-load identity stable")
{
    vaml::register_builtin_elements();
    const std::vector<std::uint8_t> bytes =
        vaml::tools::compile_to_bytes("<TextBlock Text=\"again\"/>");

    const vaml::tools::vbaml::Schema schema = vaml::tools::vbaml::decode_schema(bytes);
    const CompiledProgram decoded = vaml::tools::vbaml::decode(bytes, schema);
    const std::vector<std::uint8_t> reencoded = vaml::tools::vbaml::encode(decoded, schema);
    SHOULD(ShouldlyIntegral(reencoded == bytes).ShouldBe(1));

    // Two independent loads of the same blob set the SAME numeric DP value.
    VBamlReader r1;
    VBamlReader r2;
    std::unique_ptr<DependencyObject> root1 = r1.Load(bytes);
    std::unique_ptr<DependencyObject> root2 = r2.Load(bytes);
    SHOULD(ShouldlyString(read_string_dp(root1.get(), "Text", "TextBlock"))
               .ShouldBe(read_string_dp(root2.get(), "Text", "TextBlock")));
}
