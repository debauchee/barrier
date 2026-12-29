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

#pragma once

#include "io/filesystem.h"

#include <cstddef>
#include <string>

//! Persistent storage helper for xdg-desktop-portal session restore tokens
/*!
Stores Wayland portal restore tokens in Barrier's XDG profile directory
with owner-only (0600) permissions and atomic writes so subsequent runs
reconnect without re-prompting the desktop permission dialog.
*/
class PortalRestoreToken {
public:
    enum class Kind {
        RemoteDesktop,
        InputCapture,
    };

    static constexpr std::size_t kMaxTokenLength = 4096;

    static barrier::fs::path tokenPath(Kind kind);

    static std::string load(Kind kind);
    static bool save(Kind kind, const std::string& token);
    static bool clear(Kind kind);

    static std::string load(const barrier::fs::path& path);
    static bool save(const barrier::fs::path& path, const std::string& token);
    static bool clear(const barrier::fs::path& path);
};
