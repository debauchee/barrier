/*
 * barrier -- mouse and keyboard sharing utility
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

#include <QString>

class AutoStartManager
{
public:
    static bool isEnabled();
    static bool setEnabled(bool enabled, QString* errorMessage = nullptr);
    static QString resolveExecutablePath();

    // Pure formatting helpers (exposed for cross-platform unit tests)
    static QString formatDesktopEntry(const QString& execPath);
    static QString formatLaunchAgentPlist(const QString& execPath);
    static QString formatWindowsRunCommand(const QString& execPath);
};
