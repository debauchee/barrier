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

#include "platform/PortalInputCapture.h"
#include <cstdint>

#if HAVE_LIBPORTAL_INPUTCAPTURE

#include "base/Log.h"
#include "platform/EiClipboard.h"
#include "platform/PortalRestoreToken.h"
#if HAVE_LIBPORTAL_CLIPBOARD
#include "platform/PortalBarrierGeometry.h"
#include "platform/PortalClipboard.h"
#endif

#include <sys/un.h> // for EIS fd hack, remove
#include <sys/socket.h> // for EIS fd hack, remove


enum signals {
    SESSION_CLOSED,
    DISABLED,
    ACTIVATED,
    DEACTIVATED,
    ZONES_CHANGED,
#if HAVE_LIBPORTAL_CLIPBOARD
    SELECTION_TRANSFER,
#endif
    _N_SIGNALS,
};

PortalInputCapture::PortalInputCapture(EiScreen* screen, IEventQueue* events) :
    screen_(screen),
    events_(events),
    portal_(xdp_portal_new()),
    signals_(_N_SIGNALS)
{
    clipboard_ = new EiClipboard(kClipboardClipboard);

    glib_main_loop_ = g_main_loop_new(nullptr, true);
    glib_thread_ = std::make_unique<Thread>([this](){ glib_thread(); });

    auto init_capture_cb = [](gpointer data) -> gboolean
    {
        return reinterpret_cast<PortalInputCapture*>(data)->init_input_capture_session();
    };

    g_idle_add(init_capture_cb, this);
}

PortalInputCapture::~PortalInputCapture()
{
    if (reenable_timeout_id_ != 0) {
        g_source_remove(reenable_timeout_id_);
        reenable_timeout_id_ = 0;
    }

    if (g_main_loop_is_running(glib_main_loop_))
        g_main_loop_quit(glib_main_loop_);

    if (glib_thread_) {
        glib_thread_->cancel();
        glib_thread_->wait();
        glib_thread_.reset();

        g_main_loop_unref(glib_main_loop_);
        glib_main_loop_ = nullptr;
    }

    if (session_) {
        XdpSession *parent_session = xdp_input_capture_session_get_session(session_);
        g_signal_handler_disconnect(G_OBJECT(parent_session), signals_[SESSION_CLOSED]);
        g_signal_handler_disconnect(session_, signals_[DISABLED]);
        g_signal_handler_disconnect(session_, signals_[ACTIVATED]);
        g_signal_handler_disconnect(session_, signals_[DEACTIVATED]);
        g_signal_handler_disconnect(session_, signals_[ZONES_CHANGED]);
#if HAVE_LIBPORTAL_CLIPBOARD
        if (signals_[SELECTION_TRANSFER] != 0)
            g_signal_handler_disconnect(G_OBJECT(parent_session), signals_[SELECTION_TRANSFER]);
#endif
        g_object_unref(session_);
    }

    for (auto b : barriers_) {
        g_object_unref(b);
    }
    barriers_.clear();
    g_object_unref(portal_);
    delete clipboard_;
}

EiClipboard* PortalInputCapture::get_clipboard(ClipboardID id) const
{
    if (id == kClipboardClipboard) {
        return clipboard_;
    }
    return nullptr;
}

void PortalInputCapture::claim_clipboard() const
{
#if HAVE_LIBPORTAL_CLIPBOARD
    if (!session_) {
        LOG((CLOG_DEBUG "portal input capture clipboard claim deferred, no session yet"));
        return;
    }
    XdpSession* parent_session = xdp_input_capture_session_get_session(session_);
    PortalClipboard::claimOwnership(clipboard_, parent_session);
#endif
}

void PortalInputCapture::read_clipboard_selection(XdpSession* session) const
{
#if HAVE_LIBPORTAL_CLIPBOARD
    const std::size_t max_bytes = screen_->maximum_clipboard_size_kb() * 1024;
    const char** mime_types = xdp_session_get_selection_mime_types(session);
    if (!mime_types) {
        LOG((CLOG_DEBUG "clipboard has no mime types available to read"));
        return;
    }
    if (PortalClipboard::readSelectionIntoCache(clipboard_, session, mime_types, max_bytes)) {
        screen_->send_clipboard_event(events_->forClipboard().clipboardGrabbed(), kClipboardClipboard);
    }
#else
    (void)session;
#endif
}

void PortalInputCapture::cb_selection_transfer(XdpSession* session, const char* mime_type,
                                               std::uint32_t serial) const
{
#if HAVE_LIBPORTAL_CLIPBOARD
    if (is_active_) {
        LOG((CLOG_DEBUG "skipping clipboard selection transfer while input capture is active"));
        return;
    }
    PortalClipboard::serveSelectionTransfer(clipboard_, session, mime_type, serial);
#else
    (void)session;
    (void)mime_type;
    (void)serial;
#endif
}

gboolean PortalInputCapture::timeout_handler()
{
    return true; // keep re-triggering
}

int PortalInputCapture::fake_eis_fd()
{
    auto path = std::getenv("LIBEI_SOCKET");

    if (!path) {
        LOG((CLOG_DEBUG "Cannot fake EIS socket, LIBEI_SOCKET environment variable is unset"));
        return -1;
    }

    auto sock = socket(AF_UNIX, SOCK_STREAM|SOCK_NONBLOCK, 0);

    // Dealing with the socket directly because nothing in lib/... supports
    // AF_UNIX and I'm too lazy to fix all this for a temporary hack
    int fd = sock;
    struct sockaddr_un addr = {
        .sun_family = AF_UNIX,
        .sun_path = {0},
    };
    std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);

    auto result = connect(fd, (struct sockaddr*)&addr, sizeof(addr));
    if (result != 0) {
        LOG((CLOG_DEBUG "Faked EIS fd failed: %s", strerror(errno)));
    }

    return sock;
}

void PortalInputCapture::cb_session_closed(XdpSession* session)
{
    LOG((CLOG_ERR "Our InputCapture session was closed, exiting."));
    g_main_loop_quit(glib_main_loop_);
    events_->addEvent(Event(Event::kQuit));

    g_signal_handler_disconnect(session, signals_[SESSION_CLOSED]);
    signals_[SESSION_CLOSED] = 0;
}

void PortalInputCapture::setup_session(XdpInputCaptureSession* session)
{
    g_autoptr(GError) error = nullptr;
    auto fd = xdp_input_capture_session_connect_to_eis(session, &error);
    if (fd < 0) {
            LOG((CLOG_ERR "Failed to connect to EIS: %s", error->message));

            // FIXME: Development hack to avoid having to assemble all parts just for
            // testing this code.
            fd = fake_eis_fd();

            if (fd < 0) {
                g_main_loop_quit(glib_main_loop_);
                events_->addEvent(Event(Event::kQuit));
                return;
            }
    }
    // Socket ownership is transferred to the EiScreen
    { int* fd_ptr = static_cast<int*>(std::malloc(sizeof(int))); *fd_ptr = fd; events_->addEvent(Event(events_->forEiScreen().connectedToEis(), screen_->getEventTarget(), fd_ptr)); }

    // FIXME: the lambda trick doesn't work here for unknown reasons, we need
    // the static function
    signals_[DISABLED] = g_signal_connect(G_OBJECT(session), "disabled",
                                          G_CALLBACK(cb_disabled_cb),
                                          this);
    signals_[ACTIVATED] = g_signal_connect(G_OBJECT(session_), "activated",
                                            G_CALLBACK(cb_activated_cb),
                                            this);
    signals_[DEACTIVATED] = g_signal_connect(G_OBJECT(session_), "deactivated",
                                              G_CALLBACK(cb_deactivated_cb),
                                              this);
    signals_[ZONES_CHANGED] = g_signal_connect(G_OBJECT(session_), "zones-changed",
                                                G_CALLBACK(cb_zones_changed_cb),
                                                this);
    XdpSession *parent_session = xdp_input_capture_session_get_session(session);
    signals_[SESSION_CLOSED] = g_signal_connect(G_OBJECT(parent_session), "closed",
                                                G_CALLBACK(cb_session_closed_cb),
                                                this);
#if HAVE_LIBPORTAL_CLIPBOARD
    signals_[SELECTION_TRANSFER] = g_signal_connect(G_OBJECT(parent_session), "selection-transfer",
                                                    G_CALLBACK(cb_selection_transfer_cb),
                                                    this);
#endif

    cb_zones_changed(session_, nullptr);
}

void PortalInputCapture::cb_init_input_capture_session(GObject* object, GAsyncResult* res)
{
    LOG((CLOG_DEBUG "Session ready"));
    g_autoptr(GError) error = nullptr;

    auto session = xdp_portal_create_input_capture_session_finish(XDP_PORTAL(object), res, &error);
    if (!session) {
        LOG((CLOG_ERR "Failed to initialize InputCapture session, quitting: %s", error->message));
        g_main_loop_quit(glib_main_loop_);
        events_->addEvent(Event(Event::kQuit));
        return;
    }

    session_ = session;
    setup_session(session);
}

#if HAVE_LIBPORTAL_INPUTCAPTURE_RESTORE
void PortalInputCapture::cb_session_started(GObject* object, GAsyncResult* res)
{
    g_autoptr(GError) error = nullptr;
    auto* session = XDP_INPUT_CAPTURE_SESSION(object);
    if (!xdp_input_capture_session_start_finish(session, res, &error)) {
        LOG((CLOG_ERR "Failed to start InputCapture v2 session, quitting: %s",
             error ? error->message : "unknown error"));
        g_main_loop_quit(glib_main_loop_);
        events_->addEvent(Event(Event::kQuit));
        return;
    }

    const char* token = xdp_input_capture_session_get_restore_token(session);
    if (token && token[0] != '\0') {
        PortalRestoreToken::save(PortalRestoreToken::Kind::InputCapture, token);
        LOG((CLOG_DEBUG "saved input capture portal restore token"));
    }

    setup_session(session);
}
#endif

void PortalInputCapture::cb_set_pointer_barriers(GObject* object, GAsyncResult* res)
{
    g_autoptr(GError) error = nullptr;

    auto failed_list = xdp_input_capture_session_set_pointer_barriers_finish(session_, res, &error);
    if (failed_list) {
        auto it = failed_list;
        while (it) {
            guint id;
            g_object_get(it->data, "id", &id, nullptr);

            for (auto elem = barriers_.begin(); elem != barriers_.end(); elem++) {
                if (*elem == it->data) {
                    int x1, x2, y1, y2;

                    g_object_get(G_OBJECT(*elem), "x1", &x1, "x2", &x2, "y1", &y1, "y2", &y2, nullptr);

                    LOG((CLOG_WARN "Failed to apply barrier %d (%d/%d-%d/%d)", id, x1, y1, x2, y2));
                    g_object_unref(*elem);
                    barriers_.erase(elem);
                    break;
                }
            }
            it = it->next;
        }
    }
    g_list_free_full(failed_list, g_object_unref);

    enable();

}

gboolean PortalInputCapture::init_input_capture_session()
{
#if HAVE_LIBPORTAL_INPUTCAPTURE_RESTORE
    {
        g_autoptr(GError) error = nullptr;
        auto* session = xdp_portal_create_input_capture_session2_sync(portal_, nullptr, &error);
        if (session) {
            session_ = session;
#if HAVE_LIBPORTAL_CLIPBOARD
            xdp_session_request_clipboard(xdp_input_capture_session_get_session(session));
#endif
            xdp_input_capture_session_set_session_persistence(
                session, XDP_INPUT_CAPTURE_SESSION_PERSISTENCE_PERSISTENT);
            const std::string saved = PortalRestoreToken::load(PortalRestoreToken::Kind::InputCapture);
            if (!saved.empty()) {
                xdp_input_capture_session_set_restore_token(session, saved.c_str());
                LOG((CLOG_DEBUG "Setting up InputCapture v2 session with saved restore token"));
            } else {
                LOG((CLOG_DEBUG "Setting up InputCapture v2 fresh session"));
            }
            xdp_input_capture_session_start(
                session,
                nullptr, // parent
                static_cast<XdpInputCapability>(XDP_INPUT_CAPABILITY_KEYBOARD | XDP_INPUT_CAPABILITY_POINTER),
                nullptr, // cancellable
                [](GObject* obj, GAsyncResult* res, gpointer data) {
                    reinterpret_cast<PortalInputCapture*>(data)->cb_session_started(obj, res);
                },
                this);
            return false;
        }
        LOG((CLOG_DEBUG "InputCapture v2 unavailable (%s), falling back to v1",
             error ? error->message : "unsupported"));
    }
#endif
    LOG((CLOG_DEBUG "Setting up the InputCapture session"));
    xdp_portal_create_input_capture_session(
                portal_,
                nullptr, // parent
                static_cast<XdpInputCapability>(XDP_INPUT_CAPABILITY_KEYBOARD | XDP_INPUT_CAPABILITY_POINTER),
                nullptr, // cancellable
                [](GObject *obj, GAsyncResult *res, gpointer data) {
                reinterpret_cast<PortalInputCapture*>(data)->cb_init_input_capture_session(obj, res);
                },
                this);

    return false;
}

void PortalInputCapture::enable()
{
    if (!enabled_) {
        LOG((CLOG_DEBUG "Enabling the InputCapture session"));
        xdp_input_capture_session_enable(session_);
        enabled_ = true;
    }
}

void PortalInputCapture::disable()
{
    if (enabled_) {
        LOG((CLOG_DEBUG "Disabling the InputCapture session"));
        xdp_input_capture_session_disable(session_);
        enabled_ = false;
    }
}

void PortalInputCapture::release()
{
    LOG((CLOG_DEBUG "Releasing InputCapture with activation id %d", activation_id_));
    xdp_input_capture_session_release(session_, activation_id_);
    is_active_ = false;
}

void PortalInputCapture::release(double x, double y)
{
    LOG((CLOG_DEBUG "Releasing InputCapture with activation id %d at (%.1f,%.1f)", activation_id_, x, y));
    xdp_input_capture_session_release_at(session_, activation_id_, x, y);
    is_active_ = false;
}

void PortalInputCapture::cb_disabled(XdpInputCaptureSession* session, GVariant* options)
{
    LOG((CLOG_DEBUG "PortalInputCapture::cb_disabled"));

    if (!enabled_)
        return; // Nothing to do

    enabled_ = false;
    is_active_ = false;

    // FIXME: need some better heuristics here of when we want to enable again
    // But we don't know *why* we got disabled (and it's doubtfull we ever will), so
    // we just assume that the zones will change or something and we can re-enable again
    // ... very soon
    if (reenable_timeout_id_ != 0) {
        g_source_remove(reenable_timeout_id_);
        reenable_timeout_id_ = 0;
    }
    reenable_timeout_id_ = g_timeout_add(1000,
                  [](gpointer data) -> gboolean {
                      auto* self = reinterpret_cast<PortalInputCapture*>(data);
                      self->reenable_timeout_id_ = 0;
                      self->enable();
                      return G_SOURCE_REMOVE;
                  },
                  this);
}

void PortalInputCapture::cb_activated(XdpInputCaptureSession* session, std::uint32_t activation_id,
                                      GVariant* options)
{
    LOG((CLOG_DEBUG "PortalInputCapture::cb_activated() activation_id=%d", activation_id));

    if (options) {
        gdouble x, y;
        if (g_variant_lookup(options, "cursor_position", "(dd)", &x, &y)) {
            screen_->warpCursor((int) x, (int) y);
        } else {
            LOG((CLOG_WARN "Failed to get cursor_position"));
        }
    }
    else {
        LOG((CLOG_WARN "Activation has no options!"));
    }
    activation_id_ = activation_id;
    is_active_ = true;

#if HAVE_LIBPORTAL_CLIPBOARD
    if (session_) {
        XdpSession* parent_session = xdp_input_capture_session_get_session(session_);
        const char** mime_types = xdp_session_get_selection_mime_types(parent_session);
        if (mime_types && mime_types[0]) {
            LOG((CLOG_DEBUG "clipboard current selection mime types: %s",
                 PortalClipboard::formatMimeTypes(mime_types).c_str()));
            if (!xdp_session_is_selection_owned_by_session(parent_session)) {
                read_clipboard_selection(parent_session);
            }
        }
        claim_clipboard();
    }
#endif
}

void PortalInputCapture::cb_deactivated(XdpInputCaptureSession* session,
                                        std::uint32_t activation_id, GVariant* options)
{
    LOG((CLOG_DEBUG "PortalInputCapture::cb_deactivated() activation id=%i", activation_id));
    is_active_ = false;
}

void PortalInputCapture::cb_zones_changed(XdpInputCaptureSession* session, GVariant* options)
{
    for (auto b : barriers_)
        g_object_unref(b);
    barriers_.clear();

    std::vector<barrier::PortalZoneRect> zoneRects;
    auto zones = xdp_input_capture_session_get_zones(session);
    while (zones != nullptr) {
        guint w, h;
        gint x, y;
        g_object_get(zones->data, "width", &w, "height", &h, "x", &x, "y", &y, nullptr);
        LOG((CLOG_DEBUG "Zone at %dx%d@%d,%d", w, h, x, y));
        zoneRects.push_back({x, y, static_cast<int>(w), static_cast<int>(h)});
        zones = zones->next;
    }

    const auto outerBarriers = barrier::computeOuterEdgeBarriers(zoneRects);
    for (const auto& seg : outerBarriers) {
        const auto id = barriers_.size() + 1;
        const char* edgeName = "top";
        switch (seg.edge) {
        case barrier::PortalBarrierSegment::Edge::Top:    edgeName = "top"; break;
        case barrier::PortalBarrierSegment::Edge::Right:  edgeName = "right"; break;
        case barrier::PortalBarrierSegment::Edge::Left:   edgeName = "left"; break;
        case barrier::PortalBarrierSegment::Edge::Bottom: edgeName = "bottom"; break;
        }
        LOG((CLOG_DEBUG "Barrier (%s) %zd at %d,%d-%d,%d",
             edgeName, id, seg.x1, seg.y1, seg.x2, seg.y2));
        barriers_.push_back(XDP_INPUT_CAPTURE_POINTER_BARRIER(
                            g_object_new(XDP_TYPE_INPUT_CAPTURE_POINTER_BARRIER,
                                         "id", id,
                                         "x1", seg.x1,
                                         "y1", seg.y1,
                                         "x2", seg.x2,
                                         "y2", seg.y2,
                                         nullptr)));
    }

    GList* list = nullptr;
    for (auto const &b : barriers_) {
        list = g_list_append(list, b);
    }

    xdp_input_capture_session_set_pointer_barriers(
                session_,
                list,
                nullptr, // cancellable
                [](GObject *obj, GAsyncResult *res, gpointer data)
                {
                    reinterpret_cast<PortalInputCapture*>(data)->cb_set_pointer_barriers(obj, res);
                },
                this);
}

void PortalInputCapture::glib_thread()
{
    auto context = g_main_loop_get_context(glib_main_loop_);

    LOG((CLOG_DEBUG "GLib thread running"));

    while (g_main_loop_is_running(glib_main_loop_)) {
        Thread::testCancel();
        g_main_context_iteration(context, true);
    }

    LOG((CLOG_DEBUG "Shutting down GLib thread"));
}


#endif
