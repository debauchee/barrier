/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) Barrier contributors
 *
 * This package is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * found in the file LICENSE that should have accompanied this file.
 *
 * This package is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "base/Unicode.h"
#include "test/global/gtest.h"

#include <cstdint>
#include <string>

namespace {

std::string makeUtf16Bytes(const std::initializer_list<std::uint16_t>& units, bool bigEndian = false)
{
    std::string out;
    out.reserve(units.size() * 2);
    for (std::uint16_t u : units) {
        if (bigEndian) {
            out.push_back(static_cast<char>((u >> 8) & 0xff));
            out.push_back(static_cast<char>(u & 0xff));
        }
        else {
            out.push_back(static_cast<char>(u & 0xff));
            out.push_back(static_cast<char>((u >> 8) & 0xff));
        }
    }
    return out;
}

} // namespace

TEST(UnicodeTests, UTF16RoundTripEmojiAndMixedText)
{
    // ASCII + CJK + multiple 4-byte UTF-8 Emoji (UTF-16 surrogate pairs)
    // "Hi 你好 😀🚀🔥!"
    const std::string original =
        "Hi \xE4\xBD\xA0\xE5\xA5\xBD \xF0\x9F\x98\x80\xF0\x9F\x9A\x80\xF0\x9F\x94\xA5!";

    bool encodeErr = true;
    std::string utf16 = Unicode::UTF8ToUTF16(original, &encodeErr);
    ASSERT_FALSE(encodeErr);

    bool decodeErr = true;
    std::string decoded = Unicode::UTF16ToUTF8(utf16, &decodeErr);
    ASSERT_FALSE(decodeErr);
    EXPECT_EQ(decoded, original);
}

TEST(UnicodeTests, UTF16ToUTF8HandlesBigEndianBOMWithSurrogatePair)
{
    // BOM (0xFEFF) + U+1F600 (0xD83D 0xDE00) + 'A' (0x0041) in UTF-16BE
    std::string utf16be = makeUtf16Bytes({0xFEFF, 0xD83D, 0xDE00, 0x0041}, true);

    bool decodeErr = true;
    std::string decoded = Unicode::UTF16ToUTF8(utf16be, &decodeErr);
    ASSERT_FALSE(decodeErr);
    EXPECT_EQ(decoded, "\xF0\x9F\x98\x80" "A");
}

TEST(UnicodeTests, UTF16ToUTF8LoneHighSurrogateDoesNotSwallowNextChar)
{
    // Lone high surrogate 0xD83D followed by 'A' (0x0041)
    std::string malformed = makeUtf16Bytes({0xD83D, 0x0041}, false);

    bool decodeErr = false;
    std::string decoded = Unicode::UTF16ToUTF8(malformed, &decodeErr);
    EXPECT_TRUE(decodeErr);
    // Replacement char U+FFFD (\xEF\xBF\xBD) followed by intact 'A'
    EXPECT_EQ(decoded, "\xEF\xBF\xBD" "A");
}

TEST(UnicodeTests, UTF16ToUTF8TrailingHighSurrogateAndLoneLowSurrogate)
{
    // Lone low surrogate 0xDC00 then trailing high surrogate 0xD83D
    std::string malformed = makeUtf16Bytes({0xDC00, 0xD83D}, false);

    bool decodeErr = false;
    std::string decoded = Unicode::UTF16ToUTF8(malformed, &decodeErr);
    EXPECT_TRUE(decodeErr);
    EXPECT_EQ(decoded, "\xEF\xBF\xBD\xEF\xBF\xBD");
}
