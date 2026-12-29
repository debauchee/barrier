/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2026 Barrier contributors
 * Adapted from Deskflow (SPDX-FileCopyrightText: (C) 2026 Red Hat, Inc.)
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

#include "barrier/IClipboard.h"
#include "barrier/clipboard_types.h"

#include <cstdint>
#include <mutex>

//! EI/Portal clipboard implementation
/*!
This class implements an in-memory clipboard cache for libei and
xdg-desktop-portal Wayland sessions. All accessors and mutators are
thread-safe so they can be shared between Barrier's event loop thread
and the GLib portal main loop thread.
*/
class EiClipboard : public IClipboard {
public:
    explicit EiClipboard(ClipboardID id);
    ~EiClipboard() override = default;

    //! Get clipboard ID
    ClipboardID getID() const { return m_id; }

    // IClipboard overrides
    bool empty() override;
    void add(EFormat, const String& data) override;
    bool open(Time) const override;
    void close() const override;
    Time getTime() const override;
    bool has(EFormat) const override;
    String get(EFormat) const override;

private:
    ClipboardID m_id;
    mutable bool m_open = false;
    mutable Time m_time = 0;
    mutable std::mutex m_mutex;
    bool m_owner = false;
    Time m_timeOwned = 0;
    bool m_added[kNumFormats] = {};
    String m_data[kNumFormats];
};
