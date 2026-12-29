/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2026 Barrier contributors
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

#include "platform/EiClipboard.h"
#include "platform/PortalClipboard.h"
#include "barrier/Clipboard.h"

#include "test/global/gtest.h"

#include <cstdint>
#include <string>

TEST(EiClipboardTests, open_empty_add_get_roundtrip)
{
    EiClipboard cb(kClipboardClipboard);
    EXPECT_EQ(kClipboardClipboard, cb.getID());

    ASSERT_TRUE(cb.open(42));
    EXPECT_TRUE(cb.empty());
    EXPECT_EQ(42u, cb.getTime());
    EXPECT_FALSE(cb.has(IClipboard::kText));

    cb.add(IClipboard::kText, "hello wayland");
    cb.add(IClipboard::kHTML, "<b>hello</b>");
    EXPECT_TRUE(cb.has(IClipboard::kText));
    EXPECT_TRUE(cb.has(IClipboard::kHTML));
    EXPECT_FALSE(cb.has(IClipboard::kBitmap));
    EXPECT_EQ("hello wayland", cb.get(IClipboard::kText));
    EXPECT_EQ("<b>hello</b>", cb.get(IClipboard::kHTML));
    cb.close();
}

TEST(EiClipboardTests, closed_clipboard_operations_are_safe)
{
    EiClipboard cb(kClipboardClipboard);
    EXPECT_FALSE(cb.empty());
    EXPECT_FALSE(cb.has(IClipboard::kText));
    EXPECT_EQ("", cb.get(IClipboard::kText));
}

TEST(EiClipboardTests, copy_to_and_from_barrier_clipboard)
{
    Clipboard src;
    ASSERT_TRUE(src.open(100));
    ASSERT_TRUE(src.empty());
    src.add(IClipboard::kText, "copied text");
    src.close();

    EiClipboard ei(kClipboardClipboard);
    ASSERT_TRUE(IClipboard::copy(&ei, &src));

    Clipboard dst;
    ASSERT_TRUE(IClipboard::copy(&dst, &ei));
    ASSERT_TRUE(dst.open(0));
    EXPECT_TRUE(dst.has(IClipboard::kText));
    EXPECT_EQ("copied text", dst.get(IClipboard::kText));
    dst.close();
}

TEST(PortalClipboardTests, formatMimeTypes_handles_empty_and_multiple)
{
    EXPECT_EQ("(none)", PortalClipboard::formatMimeTypes(nullptr));

    const char* emptyList[] = {nullptr};
    EXPECT_EQ("(none)", PortalClipboard::formatMimeTypes(emptyList));

    const char* mimes[] = {"text/plain;charset=utf-8", "text/html", nullptr};
    EXPECT_EQ("text/plain;charset=utf-8, text/html", PortalClipboard::formatMimeTypes(mimes));
}

TEST(PortalClipboardTests, find_and_pick_supported_mime_preference_order)
{
    EXPECT_EQ(nullptr, PortalClipboard::findSupportedMime(nullptr));
    EXPECT_EQ(nullptr, PortalClipboard::findSupportedMime("application/octet-stream"));

    const auto* utf8 = PortalClipboard::findSupportedMime("text/plain;charset=utf-8");
    ASSERT_NE(nullptr, utf8);
    EXPECT_EQ(IClipboard::kText, utf8->format);

    const auto* html = PortalClipboard::findSupportedMime("text/html");
    ASSERT_NE(nullptr, html);
    EXPECT_EQ(IClipboard::kHTML, html->format);

    const char* available[] = {"text/plain", "text/html", "image/bmp", nullptr};
    const auto* picked = PortalClipboard::pickSupportedMime(available);
    ASSERT_NE(nullptr, picked);
    EXPECT_STREQ("image/bmp", picked->mime);
    EXPECT_EQ(IClipboard::kBitmap, picked->format);
}

TEST(PortalClipboardTests, dib_bmp_roundtrip_and_validation)
{
    // Construct a minimal valid 40-byte BITMAPINFOHEADER + 4 bytes of pixel data
    std::string dib(44, '\0');
    dib[0] = 40; // biSize = 40 (little-endian)
    dib[40] = 0x11;
    dib[41] = 0x22;
    dib[42] = 0x33;
    dib[43] = 0x44;

    const std::string bmp = PortalClipboard::encodeFormat(IClipboard::kBitmap, dib);
    ASSERT_EQ(14u + dib.size(), bmp.size());
    EXPECT_EQ('B', bmp[0]);
    EXPECT_EQ('M', bmp[1]);

    const std::string decoded = PortalClipboard::decodeFormat(IClipboard::kBitmap, bmp);
    EXPECT_EQ(dib, decoded);

    // Malformed DIB (header size too small / truncated) should be rejected
    EXPECT_EQ("", PortalClipboard::dibToBmp("abc"));
    std::string badDib(16, '\0');
    badDib[0] = 4; // headerSize < 12
    EXPECT_EQ("", PortalClipboard::dibToBmp(badDib));

    // Malformed BMP (wrong signature) should be rejected
    std::string badBmp(32, 'X');
    EXPECT_EQ("", PortalClipboard::bmpToDib(badBmp));
}

#if HAVE_LIBPNG
TEST(PortalClipboardTests, pick_prefers_png_over_bmp)
{
    const char* available[] = {"text/plain", "image/bmp", "image/png", nullptr};
    const auto* picked = PortalClipboard::pickSupportedMime(available);
    ASSERT_NE(nullptr, picked);
    EXPECT_STREQ("image/png", picked->mime);
    EXPECT_EQ(IClipboard::kBitmap, picked->format);
}

TEST(PortalClipboardTests, dib_png_roundtrip_32bit_preserves_pixels)
{
    std::string dib(40 + 2 * 2 * 4, '\0');
    dib[0] = 40;
    dib[4] = 2;
    dib[8] = 2;
    dib[12] = 1;
    dib[14] = 32;
    dib[40] = 0x10; dib[41] = 0x20; dib[42] = 0x30; dib[43] = static_cast<char>(0xFF);
    dib[44] = 0x40; dib[45] = 0x50; dib[46] = 0x60; dib[47] = static_cast<char>(0x80);
    dib[48] = static_cast<char>(0xAA); dib[49] = static_cast<char>(0xBB);
    dib[50] = static_cast<char>(0xCC); dib[51] = static_cast<char>(0xFF);
    dib[52] = 0x01; dib[53] = 0x02; dib[54] = 0x03; dib[55] = 0x04;

    const std::string png = PortalClipboard::encodeForMime("image/png", IClipboard::kBitmap, dib);
    ASSERT_GT(png.size(), 8u);
    EXPECT_EQ(static_cast<unsigned char>(png[0]), 0x89u);
    EXPECT_EQ(png[1], 'P');
    EXPECT_EQ(png[2], 'N');
    EXPECT_EQ(png[3], 'G');

    const std::string decoded = PortalClipboard::decodeForMime("image/png", IClipboard::kBitmap, png);
    ASSERT_EQ(dib.size(), decoded.size());
    EXPECT_EQ(dib.substr(40), decoded.substr(40));

    EXPECT_EQ("", PortalClipboard::pngToDib("not a png"));
}
#endif
