#pragma once
// UTF-8 <-> UTF-16 conversion — the ONLY encoding boundary helpers.
//
// WPF text is System.String = UTF-16: String.Length, TextBox.SelectionStart,
// CaretIndex, TextPointer.Offset and TextRange boundaries are all UTF-16 code
// units. The VAML text engine (TextTreeText/TextContainer) is already char16_t.
// So the CANONICAL text representation (including DP string storage) is UTF-16;
// UTF-8 appears only at the edges — the public C++ convenience API, file/XAML
// parsing, and clipboard/OS marshaling. These helpers are the single conversion
// point, so no subsystem ever holds a second representation of the same text.
//
// Invalid input is replaced with U+FFFD (never throws); conversion is total.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace vaml {
namespace detail {

// UTF-8 -> UTF-16 code units (surrogate pairs for supplementary planes).
inline std::u16string Utf8ToUtf16(std::string_view in)
{
    std::u16string out;
    out.reserve(in.size());
    std::size_t i = 0;
    const std::size_t n = in.size();
    while (i < n)
    {
        const unsigned char c = static_cast<unsigned char>(in[i]);
        std::uint32_t cp = 0;
        std::size_t extra = 0;
        if (c < 0x80u)          { cp = c;          extra = 0; }
        else if ((c & 0xE0u) == 0xC0u) { cp = c & 0x1Fu; extra = 1; }
        else if ((c & 0xF0u) == 0xE0u) { cp = c & 0x0Fu; extra = 2; }
        else if ((c & 0xF8u) == 0xF0u) { cp = c & 0x07u; extra = 3; }
        else { out.push_back(u'\uFFFD'); ++i; continue; }

        if (i + extra >= n) { out.push_back(u'\uFFFD'); ++i; continue; }

        bool ok = true;
        for (std::size_t k = 1; k <= extra; ++k)
        {
            const unsigned char cc = static_cast<unsigned char>(in[i + k]);
            if ((cc & 0xC0u) != 0x80u) { ok = false; break; }
            cp = (cp << 6) | (cc & 0x3Fu);
        }
        if (!ok || (extra == 1 && cp < 0x80u) || (extra == 2 && cp < 0x800u) ||
            (extra == 3 && cp < 0x10000u) || cp > 0x10FFFFu ||
            (cp >= 0xD800u && cp <= 0xDFFFu))
        {
            out.push_back(u'\uFFFD'); ++i; continue;
        }
        i += extra + 1;
        if (cp <= 0xFFFFu)
        {
            out.push_back(static_cast<char16_t>(cp));
        }
        else
        {
            cp -= 0x10000u;
            out.push_back(static_cast<char16_t>(0xD800u + (cp >> 10)));
            out.push_back(static_cast<char16_t>(0xDC00u + (cp & 0x3FFu)));
        }
    }
    return out;
}

// UTF-16 -> UTF-8 (unpaired surrogates replaced with U+FFFD).
inline std::string Utf16ToUtf8(std::u16string_view in)
{
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i)
    {
        std::uint32_t cp = in[i];
        if (cp >= 0xD800u && cp <= 0xDBFFu && i + 1 < in.size())
        {
            const std::uint32_t lo = in[i + 1];
            if (lo >= 0xDC00u && lo <= 0xDFFFu)
            {
                cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);
                ++i;
            }
            else { cp = 0xFFFDu; }
        }
        else if (cp >= 0xD800u && cp <= 0xDFFFu) { cp = 0xFFFDu; }

        if (cp < 0x80u)
        {
            out.push_back(static_cast<char>(cp));
        }
        else if (cp < 0x800u)
        {
            out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
        else if (cp < 0x10000u)
        {
            out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
        else
        {
            out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
    }
    return out;
}

} // namespace detail
} // namespace vaml
