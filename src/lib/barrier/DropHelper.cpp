/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2014-2016 Symless Ltd.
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

#include "barrier/DropHelper.h"

#include "base/Log.h"
#include "io/filesystem.h"

#include <fstream>

void
DropHelper::writeToDir(const String& destination, DragFileList& fileList, String& data)
{
    LOG((CLOG_DEBUG "dropping file, files=%i target=%s", fileList.size(), destination.c_str()));

    if (destination.empty() || fileList.empty()) {
        LOG((CLOG_ERR "drop file failed: drop target is empty"));
        return;
    }

    const String& rawFilename = fileList.at(0).getFilename();
    if (rawFilename.empty() || rawFilename == "." || rawFilename == ".." ||
        rawFilename.find('/') != String::npos ||
        rawFilename.find('\\') != String::npos ||
        rawFilename.find(':') != String::npos ||
        rawFilename.find('\0') != String::npos) {
        LOG((CLOG_ERR "drop file rejected: unsafe filename \"%s\"", rawFilename.c_str()));
        fileList.clear();
        return;
    }

    const barrier::fs::path baseDir = barrier::fs::u8path(destination).lexically_normal();
    const barrier::fs::path filePart = barrier::fs::u8path(rawFilename);
    if (filePart.has_parent_path() || filePart.has_root_path()) {
        LOG((CLOG_ERR "drop file rejected: path traversal attempt \"%s\"", rawFilename.c_str()));
        fileList.clear();
        return;
    }

    const barrier::fs::path dropTarget = (baseDir / filePart).lexically_normal();
    if (dropTarget.parent_path() != baseDir) {
        LOG((CLOG_ERR "drop file rejected: target escapes destination directory"));
        fileList.clear();
        return;
    }

    std::fstream file;
    barrier::open_utf8_path(file, dropTarget, std::ios::out | std::ios::binary);
    if (!file.is_open()) {
        LOG((CLOG_ERR "drop file failed: can not open %s", dropTarget.u8string().c_str()));
        fileList.clear();
        return;
    }

    file.write(data.c_str(), data.size());
    file.close();

    LOG((CLOG_INFO "dropped file \"%s\" in \"%s\"", rawFilename.c_str(), destination.c_str()));
    fileList.clear();
}
