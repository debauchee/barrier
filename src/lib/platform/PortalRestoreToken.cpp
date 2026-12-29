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

#include "platform/PortalRestoreToken.h"

#include "base/Log.h"
#include "common/DataDirectories.h"

#include <cctype>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace {

std::string trimAndValidate(const std::string& raw)
{
    std::size_t start = 0;
    while (start < raw.size() && std::isspace(static_cast<unsigned char>(raw[start]))) {
        ++start;
    }

    std::size_t end = raw.size();
    while (end > start && std::isspace(static_cast<unsigned char>(raw[end - 1]))) {
        --end;
    }

    if (end <= start) {
        return {};
    }

    const std::size_t len = end - start;
    if (len > PortalRestoreToken::kMaxTokenLength) {
        return {};
    }

    std::string token = raw.substr(start, len);
    for (unsigned char ch : token) {
        if (ch < 0x20 || ch == 0x7f) {
            return {};
        }
    }
    return token;
}

} // namespace

barrier::fs::path PortalRestoreToken::tokenPath(Kind kind)
{
    const char* filename = (kind == Kind::RemoteDesktop)
        ? "xdp-remote-desktop-restore-token"
        : "xdp-input-capture-restore-token";
    return barrier::DataDirectories::profile() / filename;
}

std::string PortalRestoreToken::load(Kind kind)
{
    return load(tokenPath(kind));
}

bool PortalRestoreToken::save(Kind kind, const std::string& token)
{
    return save(tokenPath(kind), token);
}

bool PortalRestoreToken::clear(Kind kind)
{
    return clear(tokenPath(kind));
}

std::string PortalRestoreToken::load(const barrier::fs::path& path)
{
    std::error_code ec;
    if (!barrier::fs::is_regular_file(path, ec) || ec) {
        return {};
    }

    std::ifstream in(path, std::ios::in | std::ios::binary);
    if (!in.is_open()) {
        return {};
    }

    std::ostringstream ss;
    ss << in.rdbuf();
    return trimAndValidate(ss.str());
}

bool PortalRestoreToken::save(const barrier::fs::path& path, const std::string& token)
{
    const std::string cleaned = trimAndValidate(token);
    if (cleaned.empty()) {
        return clear(path);
    }

    std::error_code ec;
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        barrier::fs::create_directories(parent, ec);
        if (ec) {
            LOG((CLOG_WARN "failed to create portal token directory %s: %s",
                 parent.c_str(), ec.message().c_str()));
            return false;
        }
    }

    barrier::fs::path tmpPath = path;
    tmpPath += ".tmp";

    const int fd = ::open(tmpPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        LOG((CLOG_WARN "failed to open portal restore token temp file %s: %s",
             tmpPath.c_str(), std::strerror(errno)));
        return false;
    }

    // Ensure strict 0600 permissions even if an older temp file existed
    (void)::fchmod(fd, 0600);

    const std::string payload = cleaned + "\n";
    std::size_t written = 0;
    while (written < payload.size()) {
        const ssize_t n = ::write(fd, payload.data() + written, payload.size() - written);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            LOG((CLOG_WARN "failed to write portal restore token: %s", std::strerror(errno)));
            ::close(fd);
            barrier::fs::remove(tmpPath, ec);
            return false;
        }
        written += static_cast<std::size_t>(n);
    }

    if (::close(fd) != 0) {
        barrier::fs::remove(tmpPath, ec);
        return false;
    }

    barrier::fs::rename(tmpPath, path, ec);
    if (ec) {
        LOG((CLOG_WARN "failed to install portal restore token %s: %s",
             path.c_str(), ec.message().c_str()));
        barrier::fs::remove(tmpPath, ec);
        return false;
    }

    return true;
}

bool PortalRestoreToken::clear(const barrier::fs::path& path)
{
    std::error_code ec;
    barrier::fs::remove(path, ec);
    return !ec;
}
