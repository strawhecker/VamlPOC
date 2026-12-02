// S1505 - TextTreeTextBlock gap-buffer unit tests (WPF TextTreeTextBlock.cs).
// Exercises the buffer-gap algorithm (insert / read / remove / grow) standalone,
// over the SplayTreeNode base with no TextContainer/TextPointer dependency.

#include "doctest/doctest.h"

#include "vaml/core/TextTreeTextBlock.h"

#include <string>

using vaml::TextTreeTextBlock;

namespace
{
std::u16string ReadAll(TextTreeTextBlock& block)
{
    const int count = block.Count();
    std::string buf(static_cast<std::size_t>(count) * sizeof(char16_t), '\0');
    const int copied = block.ReadText(0, count, reinterpret_cast<char16_t*>(buf.data()), 0);
    REQUIRE(copied == count);
    std::u16string out(static_cast<std::size_t>(count), u'\0');
    for (int i = 0; i < count; ++i)
    {
        out[static_cast<std::size_t>(i)] = reinterpret_cast<char16_t*>(buf.data())[i];
    }
    return out;
}
} // namespace

TEST_CASE("S1505 TextTreeTextBlock: insert + read (SSO-sized block)")
{
    TextTreeTextBlock block(16);
    CHECK(block.Count() == 0);
    CHECK(block.FreeCapacity() == 16);

    const std::u16string hello = u"hello";
    const int inserted = block.InsertText(0, hello, 0, 5);
    CHECK(inserted == 5);
    CHECK(block.Count() == 5);
    CHECK(ReadAll(block) == u"hello");
}

TEST_CASE("S1505 TextTreeTextBlock: insert in the middle moves the gap")
{
    TextTreeTextBlock block(16);
    const std::u16string abc = u"abc";
    const std::u16string x = u"X";
    CHECK(block.InsertText(0, abc, 0, 3) == 3);
    CHECK(block.InsertText(1, x, 0, 1) == 1);
    CHECK(block.Count() == 4);
    CHECK(ReadAll(block) == u"aXbc");
}

TEST_CASE("S1505 TextTreeTextBlock: remove text (before/after the gap)")
{
    TextTreeTextBlock block(16);
    const std::u16string abc = u"abc";
    const std::u16string x = u"X";
    CHECK(block.InsertText(0, abc, 0, 3) == 3);
    CHECK(block.InsertText(1, x, 0, 1) == 1); // aXbc
    block.RemoveText(1, 2);                    // remove "Xb"
    CHECK(block.Count() == 2);
    CHECK(ReadAll(block) == u"ac");
}

TEST_CASE("S1505 TextTreeTextBlock: grow when insertion exceeds gap")
{
    TextTreeTextBlock block(4);
    const std::u16string abcd = u"abcd";
    const std::u16string efgh = u"efgh";
    CHECK(block.InsertText(0, abcd, 0, 4) == 4); // fills the 4-char gap
    CHECK(block.FreeCapacity() == 0);
    CHECK(block.InsertText(4, efgh, 0, 4) == 4); // must grow the block
    CHECK(block.Count() == 8);
    CHECK(ReadAll(block) == u"abcdefgh");
}
