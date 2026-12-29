/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) Barrier contributors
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

#include "ipc/IpcCommandValidator.h"

#include <algorithm>
#include <cctype>

namespace barrier {

namespace {

std::string toLowerAscii(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string normalizePathForCompare(const std::string& raw)
{
    std::string s = raw;
    std::replace(s.begin(), s.end(), '\\', '/');
    return fs::u8path(s).lexically_normal().generic_u8string();
}

std::string extractFirstToken(const std::string& command)
{
    size_t i = 0;
    while (i < command.size() && std::isspace(static_cast<unsigned char>(command[i]))) {
        ++i;
    }
    if (i >= command.size()) {
        return "";
    }

    if (command[i] == '"') {
        size_t end = command.find('"', i + 1);
        if (end == std::string::npos) {
            return "";
        }
        return command.substr(i + 1, end - i - 1);
    }

    size_t end = i;
    while (end < command.size() && !std::isspace(static_cast<unsigned char>(command[end]))) {
        ++end;
    }
    return command.substr(i, end - i);
}

} // namespace

bool isAllowedDaemonCommand(const std::string& command, const fs::path& allowedDir)
{
    if (command.empty() || allowedDir.empty()) {
        return false;
    }
    if (command.find('\0') != std::string::npos ||
        command.find('\r') != std::string::npos ||
        command.find('\n') != std::string::npos) {
        return false;
    }

    const std::string exeToken = extractFirstToken(command);
    if (exeToken.empty()) {
        return false;
    }

    const std::string normExe = normalizePathForCompare(exeToken);
    const fs::path exePath = fs::u8path(normExe);
    const std::string baseName = toLowerAscii(exePath.filename().u8string());

    if (baseName != "barriers.exe" && baseName != "barrierc.exe" &&
        baseName != "barriers" && baseName != "barrierc") {
        return false;
    }

    std::string normAllowed = normalizePathForCompare(allowedDir.u8string());
    while (normAllowed.size() > 1 && normAllowed.back() == '/') {
        normAllowed.pop_back();
    }

    std::string normParent = exePath.parent_path().generic_u8string();
    while (normParent.size() > 1 && normParent.back() == '/') {
        normParent.pop_back();
    }

    return toLowerAscii(normParent) == toLowerAscii(normAllowed);
}

} // namespace barrier
