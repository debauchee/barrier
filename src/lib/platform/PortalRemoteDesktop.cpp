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

#include "base/Log.h"
#include "platform/PortalRemoteDesktop.h"
#include "platform/PortalRestoreToken.h"
#include <cstdlib>
#include <cstring>
#if HAVE_LIBPORTAL_CLIPBOARD
#include "platform/PortalClipboard.h"
#endif

#include <sys/un.h> // for EIS fd hack, remove
#include <sys/socket.h> // for EIS fd hack, remove


PortalRemoteDesktop::PortalRemoteDesktop(EiScreen *screen,
                                         IEventQueue* events) :
    screen_(screen),
    events_(events),
    portal_(xdp_portal_new())
{
    glib_main_loop_ = g_main_loop_new(nullptr, true);
    glib_thread_ = new Thread([this](){ glib_thread(); });

    reconnect(0);
}

PortalRemoteDesktop::~PortalRemoteDesktop()
{
    if (g_main_loop_is_running(glib_main_loop_))
        g_main_loop_quit(glib_main_loop_);

    if (glib_thread_ != nullptr) {
        glib_thread_->cancel();
        glib_thread_->wait();
        delete glib_thread_;
        glib_thread_ = nullptr;

        g_main_loop_unref(glib_main_loop_);
        glib_main_loop_ = nullptr;
    }

    if (selection_transfer_signal_id_ && session_)
        g_signal_handler_disconnect(session_, selection_transfer_signal_id_);
    if (selection_owner_changed_signal_id_ && session_)
        g_signal_handler_disconnect(session_, selection_owner_changed_signal_id_);
    if (session_signal_id_ && session_)
        g_signal_handler_disconnect(session_, session_signal_id_);
    if (session_ != nullptr)
        g_object_unref(session_);
    g_object_unref(portal_);

    free(session_restore_token_);
}

gboolean PortalRemoteDesktop::timeout_handler()
{
    return true; // keep re-triggering
}

void PortalRemoteDesktop::reconnect(unsigned int timeout)
{
    auto init_cb = [](gpointer data) -> gboolean
    {
        return reinterpret_cast<PortalRemoteDesktop*>(data)->init_remote_desktop_session();
    };

    if (timeout > 0)
        g_timeout_add(timeout, init_cb, this);
    else
        g_idle_add(init_cb, this);
}

void PortalRemoteDesktop::cb_session_closed(XdpSession* session)
{
    LOG((CLOG_ERR "Our RemoteDesktop session was closed, re-connecting."));
    if (selection_transfer_signal_id_) {
        g_signal_handler_disconnect(session, selection_transfer_signal_id_);
        selection_transfer_signal_id_ = 0;
    }
    if (selection_owner_changed_signal_id_) {
        g_signal_handler_disconnect(session, selection_owner_changed_signal_id_);
        selection_owner_changed_signal_id_ = 0;
    }
    if (session_signal_id_) {
        g_signal_handler_disconnect(session, session_signal_id_);
        session_signal_id_ = 0;
    }
    events_->addEvent(Event(events_->forEiScreen().sessionClosed(), screen_->getEventTarget()));

    // gcc warning "Suspicious usage of 'sizeof(A*)'" can be ignored
    g_clear_object(&session_);

    reconnect(1000);
}

void PortalRemoteDesktop::cb_session_started(GObject* object, GAsyncResult* res)
{
    g_autoptr(GError) error = nullptr;
    auto session = XDP_SESSION(object);
    auto success = xdp_session_start_finish(session, res, &error);
    if (!success) {
        LOG((CLOG_ERR "Failed to start session"));
        g_main_loop_quit(glib_main_loop_);
        events_->addEvent(Event(Event::kQuit));
        return;
    }

#if HAVE_LIBPORTAL_CLIPBOARD
    if (!xdp_session_is_clipboard_enabled(session) && session_restore_token_ && !clipboard_retried_) {
        LOG((CLOG_WARN "clipboard not enabled on restored remote desktop session, discarding restore token to retry"));
        clipboard_retried_ = true;
        PortalRestoreToken::clear(PortalRestoreToken::Kind::RemoteDesktop);
        free(session_restore_token_);
        session_restore_token_ = nullptr;
        if (selection_transfer_signal_id_) {
            g_signal_handler_disconnect(session, selection_transfer_signal_id_);
            selection_transfer_signal_id_ = 0;
        }
        if (selection_owner_changed_signal_id_) {
            g_signal_handler_disconnect(session, selection_owner_changed_signal_id_);
            selection_owner_changed_signal_id_ = 0;
        }
        if (session_signal_id_) {
            g_signal_handler_disconnect(session, session_signal_id_);
            session_signal_id_ = 0;
        }
        g_clear_object(&session_);
        reconnect(0);
        return;
    }
#endif

    free(session_restore_token_);
    session_restore_token_ = xdp_session_get_restore_token(session);
    if (session_restore_token_ && session_restore_token_[0] != '\0') {
        PortalRestoreToken::save(PortalRestoreToken::Kind::RemoteDesktop, session_restore_token_);
        LOG((CLOG_DEBUG "saved remote desktop portal restore token"));
    }

    // ConnectToEIS requires version 2 of the xdg-desktop-portal (and the same
    // version in the impl.portal), i.e. you'll need an updated compositor on
    // top of everything...
    auto fd = -1;
#if HAVE_LIBPORTAL_SESSION_CONNECT_TO_EIS
    fd = xdp_session_connect_to_eis(session, &error);
#endif
    if (fd < 0) {
        g_main_loop_quit(glib_main_loop_);
        events_->addEvent(Event(Event::kQuit));
        return;
    }

    // Socket ownership is transferred to the EiScreen
    { int* fd_ptr = static_cast<int*>(std::malloc(sizeof(int))); *fd_ptr = fd; events_->addEvent(Event(events_->forEiScreen().connectedToEis(), screen_->getEventTarget(), fd_ptr)); }
}

void PortalRemoteDesktop::cb_init_remote_desktop_session(GObject* object, GAsyncResult* res)
{
    LOG((CLOG_DEBUG "Session ready"));
    g_autoptr(GError) error = nullptr;

    auto session = xdp_portal_create_remote_desktop_session_finish(XDP_PORTAL(object), res, &error);
    if (!session) {
        LOG((CLOG_ERR "Failed to initialize RemoteDesktop session: %s", error->message));
        // This was the first attempt to connect to the RD portal - quit if that fails.
        if (session_iteration_ == 0) {
            g_main_loop_quit(glib_main_loop_);
            events_->addEvent(Event(Event::kQuit));
        } else {
            this->reconnect(1000);
        }
        return;
    }

    session_ = session;
    ++session_iteration_;

    // FIXME: the lambda trick doesn't work here for unknown reasons, we need
    // the static function
    session_signal_id_ = g_signal_connect(G_OBJECT(session), "closed",
                                         G_CALLBACK(cb_session_closed_cb),
                                         this);

#if HAVE_LIBPORTAL_CLIPBOARD
    xdp_session_request_clipboard(session);
    selection_transfer_signal_id_ = g_signal_connect(G_OBJECT(session), "selection-transfer",
                                                     G_CALLBACK(cb_selection_transfer_cb),
                                                     this);
    selection_owner_changed_signal_id_ = g_signal_connect(G_OBJECT(session), "selection-owner-changed",
                                                          G_CALLBACK(cb_selection_owner_changed_cb),
                                                          this);
#endif

    LOG((CLOG_DEBUG "Session ready, starting"));
    xdp_session_start(session,
                      nullptr, // parent
                      nullptr, // cancellable
                      [](GObject *obj, GAsyncResult *res, gpointer data) {
                          reinterpret_cast<PortalRemoteDesktop*>(data)->cb_session_started(obj, res);
                      },
                      this);
}

#if !defined(HAVE_LIBPORTAL_CREATE_REMOTE_DESKTOP_SESSION_FULL)
static inline void
xdp_portal_create_remote_desktop_session_full(XdpPortal              *portal,
                                              XdpDeviceType           devices,
                                              XdpOutputType           outputs,
                                              XdpRemoteDesktopFlags   flags,
                                              XdpCursorMode           cursor_mode,
                                              XdpPersistMode          _unused1,
                                              const char             *_unused2,
                                              GCancellable           *cancellable,
                                              GAsyncReadyCallback     callback,
                                              gpointer                data)
{
    xdp_portal_create_remote_desktop_session(portal, devices, outputs,
                                             flags, cursor_mode, cancellable,
                                             callback, data);
}
#endif


gboolean PortalRemoteDesktop::init_remote_desktop_session()
{
    if (!session_restore_token_) {
        const std::string saved = PortalRestoreToken::load(PortalRestoreToken::Kind::RemoteDesktop);
        if (!saved.empty()) {
            session_restore_token_ = strdup(saved.c_str());
        }
    }
    LOG((CLOG_DEBUG "Setting up the RemoteDesktop session (%s)",
         session_restore_token_ ? "with saved restore token" : "fresh session"));
    xdp_portal_create_remote_desktop_session_full(
                portal_,
                static_cast<XdpDeviceType>(XDP_DEVICE_POINTER | XDP_DEVICE_KEYBOARD),
                XDP_OUTPUT_NONE,
                XDP_REMOTE_DESKTOP_FLAG_NONE,
                XDP_CURSOR_MODE_HIDDEN,
                XDP_PERSIST_MODE_PERSISTENT,
                session_restore_token_,
                nullptr, // cancellable
                [](GObject *obj, GAsyncResult *res, gpointer data) {
                    reinterpret_cast<PortalRemoteDesktop*>(data)->cb_init_remote_desktop_session(obj, res);
                },
                this);

    return false; // don't reschedule
}

void PortalRemoteDesktop::claim_clipboard() const
{
#if HAVE_LIBPORTAL_CLIPBOARD
    if (!session_) {
        LOG((CLOG_DEBUG "portal remote desktop clipboard claim deferred, no session yet"));
        return;
    }
    if (!xdp_session_is_clipboard_enabled(session_)) {
        LOG((CLOG_DEBUG "portal remote desktop clipboard not enabled on session, cannot claim"));
        return;
    }
    PortalClipboard::claimOwnership(screen_->get_clipboard_cache(), session_);
#endif
}

void PortalRemoteDesktop::cb_selection_transfer(XdpSession* session, const char* mime_type,
                                                std::uint32_t serial) const
{
#if HAVE_LIBPORTAL_CLIPBOARD
    PortalClipboard::serveSelectionTransfer(screen_->get_clipboard_cache(), session, mime_type, serial);
#else
    (void)session;
    (void)mime_type;
    (void)serial;
#endif
}

void PortalRemoteDesktop::cb_selection_owner_changed(XdpSession* session, char** mime_types,
                                                     gboolean is_owner) const
{
#if HAVE_LIBPORTAL_CLIPBOARD
    if (is_owner) {
        LOG((CLOG_DEBUG "portal remote desktop selection owner changed, we own it, ignoring"));
        return;
    }
    const std::size_t max_bytes = screen_->maximum_clipboard_size_kb() * 1024;
    if (PortalClipboard::readSelectionIntoCache(screen_->get_clipboard_cache(), session, mime_types, max_bytes)) {
        screen_->send_clipboard_event(events_->forClipboard().clipboardGrabbed(), kClipboardClipboard);
    }
#else
    (void)session;
    (void)mime_types;
    (void)is_owner;
#endif
}

void PortalRemoteDesktop::glib_thread()
{
    auto context = g_main_loop_get_context(glib_main_loop_);

    while (g_main_loop_is_running(glib_main_loop_)) {
        Thread::testCancel();
        g_main_context_iteration(context, true);
    }
}

