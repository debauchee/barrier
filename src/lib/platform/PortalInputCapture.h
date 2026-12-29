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
#include <cstdint>

#if HAVE_LIBPORTAL_INPUTCAPTURE

#include "mt/Thread.h"
#include "platform/EiScreen.h"

#include <glib.h>
#include <memory>
#include <libportal/portal.h>
#include <libportal/inputcapture.h>


class EiClipboard;

class PortalInputCapture {
public:
    PortalInputCapture(EiScreen *screen, IEventQueue *events);
    ~PortalInputCapture();
    void enable();
    void disable();
    void release();
    void release(double x, double y);
    bool is_active() const { return is_active_; }
    EiClipboard* get_clipboard(ClipboardID id) const;
    void claim_clipboard() const;

private:
    void glib_thread();
    gboolean timeout_handler();
    gboolean init_input_capture_session();
    void cb_init_input_capture_session(GObject* object, GAsyncResult *res);
    void setup_session(XdpInputCaptureSession* session);
#if HAVE_LIBPORTAL_INPUTCAPTURE_RESTORE
    void cb_session_started(GObject* object, GAsyncResult* res);
#endif
    void cb_set_pointer_barriers(GObject* object, GAsyncResult *res);
    void cb_session_closed(XdpSession *session);
    void cb_disabled(XdpInputCaptureSession* session, GVariant* option);
    void cb_activated(XdpInputCaptureSession* session, std::uint32_t activation_id,
                      GVariant* options);
    void cb_deactivated(XdpInputCaptureSession* session, std::uint32_t activation_id,
                        GVariant* options);
    void cb_zones_changed(XdpInputCaptureSession *session, GVariant *options);
    void cb_selection_transfer(XdpSession* session, const char* mime_type, std::uint32_t serial) const;
    void read_clipboard_selection(XdpSession* session) const;

    /// g_signal_connect callback wrapper
    static void cb_session_closed_cb(XdpSession* session, gpointer data)
    {
        reinterpret_cast<PortalInputCapture*>(data)->cb_session_closed(session);
    }
    static void cb_disabled_cb(XdpInputCaptureSession *session, GVariant* options, gpointer data)
    {
        reinterpret_cast<PortalInputCapture*>(data)->cb_disabled(session, options);
    }
    static void cb_activated_cb(XdpInputCaptureSession* session, std::uint32_t activation_id,
                                GVariant* options, gpointer data)
    {
        reinterpret_cast<PortalInputCapture*>(data)->cb_activated(session, activation_id, options);
    }
    static void cb_deactivated_cb(XdpInputCaptureSession* session, std::uint32_t activation_id,
                                  GVariant* options, gpointer data)
    {
        reinterpret_cast<PortalInputCapture*>(data)->cb_deactivated(session, activation_id,
                                                                    options);
    }
    static void cb_zones_changed_cb(XdpInputCaptureSession *session, GVariant *options,
                                    gpointer data)
    {
        reinterpret_cast<PortalInputCapture*>(data)->cb_zones_changed(session, options);
    }
    static void cb_selection_transfer_cb(XdpSession* session, const char* mime_type,
                                         guint serial, gpointer data)
    {
        reinterpret_cast<PortalInputCapture*>(data)->cb_selection_transfer(session, mime_type, serial);
    }

    int fake_eis_fd();

private:
    EiScreen* screen_ = nullptr;
    IEventQueue* events_ = nullptr;

    std::unique_ptr<Thread> glib_thread_;
    GMainLoop* glib_main_loop_ = nullptr;

    XdpPortal* portal_ = nullptr;
    XdpInputCaptureSession* session_ = nullptr;

    std::vector<guint> signals_;

    bool enabled_ = false;
    bool is_active_ = false;
    guint reenable_timeout_id_ = 0;
    std::uint32_t activation_id_ = 0;

    std::vector<XdpInputCapturePointerBarrier*> barriers_;
    EiClipboard* clipboard_ = nullptr;
};


#endif // HAVE_LIBPORTAL_INPUTCAPTURE
