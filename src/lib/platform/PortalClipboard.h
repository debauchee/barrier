/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2026 Barrier contributors
 * Adapted from Deskflow (SPDX-FileCopyrightText: (C) 2026 Synergy App Ltd)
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

#pragma once

#include "config.h"
#include "barrier/IClipboard.h"

#include <cstddef>
#include <cstdint>
#include <string>

#include <libportal/portal.h>
#if HAVE_LIBPORTAL_CLIPBOARD
#include <libportal/clipboard.h>
#endif

class EiClipboard;

//! Pure C++ / GLib helper for xdg-desktop-portal clipboard transfers
class PortalClipboard {
public:
    struct SupportedMime {
        const char* mime;
        IClipboard::EFormat format;
    };

    // Listed in preference order: richer formats first.
    static constexpr SupportedMime kSupportedMimes[] = {
#if HAVE_LIBPNG
        {"image/png", IClipboard::kBitmap},
#endif
        {"image/bmp", IClipboard::kBitmap},
        {"text/html", IClipboard::kHTML},
        {"text/plain;charset=utf-8", IClipboard::kText},
        {"text/plain", IClipboard::kText},
    };

    static constexpr int kReadTimeoutMs = 200;
    static constexpr int kWriteTimeoutMs = 200;
    static constexpr std::size_t kChunkBytes = 64 * 1024;

    static std::string formatMimeTypes(const char* const* mimeTypes);
    static const SupportedMime* findSupportedMime(const char* mime);
    static const SupportedMime* pickSupportedMime(const char* const* available);
    static std::string encodeFormat(IClipboard::EFormat format, const std::string& data);
    static std::string decodeFormat(IClipboard::EFormat format, const std::string& bytes);
    static std::string encodeForMime(const char* mime, IClipboard::EFormat format, const std::string& data);
    static std::string decodeForMime(const char* mime, IClipboard::EFormat format, const std::string& bytes);
    static std::string dibToBmp(const std::string& dib);
    static std::string bmpToDib(const std::string& bmp);
#if HAVE_LIBPNG
    static std::string dibToPng(const std::string& dib);
    static std::string pngToDib(const std::string& png);
#endif

#if HAVE_LIBPORTAL_CLIPBOARD
    static std::string readSelectionBytes(XdpSession* session, const char* mime, std::size_t maxBytes);

    /// Advertise the cache's formats to the portal selection.
    static void claimOwnership(EiClipboard* cache, XdpSession* session);

    /// Respond to a selection-transfer signal by writing the cache's bytes for
    /// \p mime to the portal-provided fd. Always calls write_done.
    static void serveSelectionTransfer(EiClipboard* cache, XdpSession* session,
                                       const char* mime, std::uint32_t serial);

    /// Read every supported format offered by the portal into the cache.
    /// Returns true if any data was deposited.
    static bool readSelectionIntoCache(EiClipboard* cache, XdpSession* session,
                                       const char* const* mimeTypes, std::size_t maxBytes);
#endif
};
