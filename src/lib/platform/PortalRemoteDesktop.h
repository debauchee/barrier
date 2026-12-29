/*  InputLeap -- mouse and keyboard sharing utility
    Copyright (C) InputLeap contributors

    This package is free software; you can redistribute it and/or
    modify it under the terms of the GNU General Public License
    found in the file LICENSE that should have accompanied this file.

    This package is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include "config.h"

#include "mt/Thread.h"
#include "platform/EiScreen.h"

#include <glib.h>
#include <libportal/portal.h>

#if !HAVE_LIBPORTAL_OUTPUT_NONE
// Added in libportal ad82a74 Jun 2022, not yet released in libportal 0.6
// should be used as a patch on ≤ 0.6, and non-git
#define XDP_OUTPUT_NONE (XdpOutputType)0
#endif


class PortalRemoteDesktop {
public:
    PortalRemoteDesktop(EiScreen *screen, IEventQueue *events);
    ~PortalRemoteDesktop();

    void claim_clipboard() const;

private:
    void glib_thread();
    gboolean timeout_handler();
    gboolean init_remote_desktop_session();
    void cb_init_remote_desktop_session(GObject* object, GAsyncResult* res);
    void cb_session_started(GObject* object, GAsyncResult* res);
    void cb_session_closed(XdpSession* session);
    void cb_selection_transfer(XdpSession* session, const char* mime_type, std::uint32_t serial) const;
    void cb_selection_owner_changed(XdpSession* session, char** mime_types, gboolean is_owner) const;
    void reconnect(unsigned int timeout=1000);

    /// g_signal_connect callback wrapper
    static void cb_session_closed_cb(XdpSession* session, gpointer data)
    {
        reinterpret_cast<PortalRemoteDesktop*>(data)->cb_session_closed(session);
    }
    static void cb_selection_transfer_cb(XdpSession* session, const char* mime_type,
                                         guint serial, gpointer data)
    {
        reinterpret_cast<PortalRemoteDesktop*>(data)->cb_selection_transfer(session, mime_type, serial);
    }
    static void cb_selection_owner_changed_cb(XdpSession* session, char** mime_types,
                                              gboolean is_owner, gpointer data)
    {
        reinterpret_cast<PortalRemoteDesktop*>(data)->cb_selection_owner_changed(session, mime_types, is_owner);
    }

    int fake_eis_fd();

private:
    EiScreen* screen_;
    IEventQueue* events_;

    Thread* glib_thread_;
    GMainLoop* glib_main_loop_ = nullptr;

    XdpPortal* portal_ = nullptr;
    XdpSession* session_ = nullptr;
    char *session_restore_token_ = nullptr;

    guint session_signal_id_ = 0;
    gulong selection_transfer_signal_id_ = 0;
    gulong selection_owner_changed_signal_id_ = 0;
    guint session_iteration_ = 0; /// The number of successful sessions we've had already
    bool clipboard_retried_ = false;
};

