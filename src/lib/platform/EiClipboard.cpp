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

#include "platform/EiClipboard.h"
#include "base/Log.h"

#include <cstdint>

EiClipboard::EiClipboard(ClipboardID id) : m_id(id)
{
    open(0);
    empty();
    close();
}

bool EiClipboard::empty()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_open) {
        LOG((CLOG_WARN "cannot empty EI clipboard, not open"));
        return false;
    }

    for (std::int32_t index = 0; index < kNumFormats; ++index) {
        m_data[index].clear();
        m_added[index] = false;
    }

    m_timeOwned = m_time;
    m_owner = true;

    return true;
}

void EiClipboard::add(EFormat format, const String& data)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_open) {
        LOG((CLOG_WARN "cannot add to EI clipboard, not open"));
        return;
    }

    if (!m_owner) {
        LOG((CLOG_WARN "cannot add to EI clipboard, not owner"));
        return;
    }

    const auto formatID = static_cast<int>(format);
    if (formatID < 0 || formatID >= kNumFormats) {
        LOG((CLOG_WARN "cannot add to EI clipboard, invalid format %d", formatID));
        return;
    }

    m_data[formatID] = data;
    m_added[formatID] = true;
}

bool EiClipboard::open(Time time) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_open) {
        LOG((CLOG_DEBUG "skipping EI clipboard open, already open"));
        return true;
    }

    m_open = true;
    m_time = time;

    return true;
}

void EiClipboard::close() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_open) {
        LOG((CLOG_WARN "EI clipboard is not open"));
    }
    m_open = false;
}

EiClipboard::Time EiClipboard::getTime() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_timeOwned;
}

bool EiClipboard::has(EFormat format) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_open) {
        LOG((CLOG_WARN "cannot check for EI clipboard format, not open"));
        return false;
    }

    const auto formatID = static_cast<int>(format);
    if (formatID < 0 || formatID >= kNumFormats) {
        return false;
    }

    return m_added[formatID];
}

String EiClipboard::get(EFormat format) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_open) {
        LOG((CLOG_WARN "cannot get EI clipboard format, not open"));
        return "";
    }

    const auto formatID = static_cast<int>(format);
    if (formatID < 0 || formatID >= kNumFormats) {
        return "";
    }

    return m_data[formatID];
}
