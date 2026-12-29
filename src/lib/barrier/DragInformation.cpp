/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2013-2016 Symless Ltd.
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

#include "barrier/DragInformation.h"
#include "base/Log.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace std;

DragInformation::DragInformation() :
    m_filename(),
    m_filesize(0)
{
}

static bool
isSafeBasename(const String& name)
{
    if (name.empty() || name == "." || name == "..") {
        return false;
    }
    if (name.find('/') != String::npos ||
        name.find('\\') != String::npos ||
        name.find(':') != String::npos ||
        name.find('\0') != String::npos) {
        return false;
    }
    return true;
}

void
DragInformation::parseDragInfo(DragFileList& dragFileList, UInt32 fileNum, String data)
{
    size_t startPos = 0;
    dragFileList.clear();

    UInt32 index = 0;
    while (index < fileNum && startPos < data.size()) {
        size_t commaPos = data.find(',', startPos);
        if (commaPos == String::npos || commaPos == startPos) {
            break;
        }

        String rawPath = data.substr(startPos, commaPos - startPos);
        size_t lastSep = rawPath.find_last_of("/\\");
        String filename = (lastSep != String::npos)
            ? rawPath.substr(lastSep + 1)
            : rawPath;

        startPos = commaPos + 1;

        size_t sizeCommaPos = data.find(',', startPos);
        size_t parsedSize = 0;
        if (sizeCommaPos != String::npos) {
            if (sizeCommaPos > startPos) {
                String sizeStr = data.substr(startPos, sizeCommaPos - startPos);
                parsedSize = stringToNum(sizeStr);
            }
            startPos = sizeCommaPos + 1;
        } else {
            if (startPos < data.size()) {
                String sizeStr = data.substr(startPos);
                parsedSize = stringToNum(sizeStr);
            }
            startPos = data.size();
        }

        if (!isSafeBasename(filename)) {
            LOG((CLOG_WARN "rejecting unsafe drag filename: %s", rawPath.c_str()));
            ++index;
            continue;
        }

        DragInformation di;
        di.setFilename(filename);
        di.setFilesize(parsedSize);
        dragFileList.push_back(di);
        ++index;
    }

    LOG((CLOG_DEBUG "drag info received, total drag file number: %i",
        dragFileList.size()));

    for (size_t i = 0; i < dragFileList.size(); ++i) {
        LOG((CLOG_DEBUG "dragging file %i name: %s",
            i + 1,
            dragFileList.at(i).getFilename().c_str()));
    }
}

String
DragInformation::getDragFileExtension(String filename)
{
    size_t findResult = string::npos;
    findResult = filename.find_last_of(".", filename.size());
    if (findResult != string::npos) {
        return filename.substr(findResult + 1, filename.size() - findResult - 1);
    }
    else {
        return "";
    }
}

int
DragInformation::setupDragInfo(DragFileList& fileList, String& output)
{
    int size = static_cast<int>(fileList.size());
    for (int i = 0; i < size; ++i) {
        output.append(fileList.at(i).getFilename());
        output.append(",");
        String filesize = getFileSize(fileList.at(i).getFilename());
        output.append(filesize);
        output.append(",");
    }
    return size;
}

bool
DragInformation::isFileValid(String filename)
{
    bool result = false;
    std::fstream file(filename.c_str(), ios::in|ios::binary);

    if (file.is_open()) {
        result = true;
    }

    file. close();

    return result;
}

size_t
DragInformation::stringToNum(String& str)
{
    istringstream iss(str.c_str());
    size_t size;
    iss >> size;
    return size;
}

String
DragInformation::getFileSize(String& filename)
{
    std::fstream file(filename.c_str(), ios::in|ios::binary);

    if (!file.is_open()) {
      throw std::runtime_error("failed to get file size");
    }

    // check file size
    file.seekg (0, std::ios::end);
    size_t size = (size_t)file.tellg();

    stringstream ss;
    ss << size;

    file. close();

    return ss.str();
}
