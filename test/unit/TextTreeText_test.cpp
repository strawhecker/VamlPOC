// S1505 - behavioral test for the text-block store: TextTreeRootTextBlock +
// TextTreeText (block-array manager) + TextTreeTextBlock (gap buffer).
// Verifies insert / read / remove / mid-insert over the real char storage.

#include "doctest/doctest.h"

#include <string>

#include "vaml/core/TextTreeRootTextBlock.h"
#include "vaml/core/TextTreeText.h"

TEST_CASE("S1505 TextTreeText: insert then read back")
{
    vaml::TextTreeRootTextBlock root;
    vaml::TextTreeText::InsertText(&root, 0, u"hello");

    char16_t buf[16] = {};
    vaml::TextTreeText::ReadText(&root, 0, 5, buf, 0);
    CHECK(std::u16string(buf, 5) == u"hello");
}

TEST_CASE("S1505 TextTreeText: append, then full read")
{
    vaml::TextTreeRootTextBlock root;
    vaml::TextTreeText::InsertText(&root, 0, u"hello");
    vaml::TextTreeText::InsertText(&root, 5, u" world");

    char16_t buf[16] = {};
    vaml::TextTreeText::ReadText(&root, 0, 11, buf, 0);
    CHECK(std::u16string(buf, 11) == u"hello world");
}

TEST_CASE("S1505 TextTreeText: remove a run")
{
    vaml::TextTreeRootTextBlock root;
    vaml::TextTreeText::InsertText(&root, 0, u"hello world");
    vaml::TextTreeText::RemoveText(&root, 5, 6); // strip " world"

    char16_t buf[16] = {};
    vaml::TextTreeText::ReadText(&root, 0, 5, buf, 0);
    CHECK(std::u16string(buf, 5) == u"hello");
}

TEST_CASE("S1505 TextTreeText: insert in the middle (gap move / split)")
{
    vaml::TextTreeRootTextBlock root;
    vaml::TextTreeText::InsertText(&root, 0, u"hello");
    vaml::TextTreeText::InsertText(&root, 2, u"XY"); // "he" + "XY" + "llo"

    char16_t buf[16] = {};
    vaml::TextTreeText::ReadText(&root, 0, 7, buf, 0);
    CHECK(std::u16string(buf, 7) == u"heXYllo");
}
