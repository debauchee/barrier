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

#include "AutoStartManager.h"
#include <gtest/gtest.h>

TEST(AutoStartManagerTests, FormatDesktopEntryQuotesSpaces)
{
    const QString entry = AutoStartManager::formatDesktopEntry(
        QStringLiteral("/opt/My Apps/barrier.AppImage"));
    EXPECT_TRUE(entry.contains(QStringLiteral("[Desktop Entry]")));
    EXPECT_TRUE(entry.contains(QStringLiteral("Exec=\"/opt/My Apps/barrier.AppImage\"")));
    EXPECT_TRUE(entry.contains(QStringLiteral("X-GNOME-Autostart-enabled=true")));
}

TEST(AutoStartManagerTests, FormatDesktopEntrySimplePath)
{
    const QString entry = AutoStartManager::formatDesktopEntry(QStringLiteral("/usr/bin/barrier"));
    EXPECT_TRUE(entry.contains(QStringLiteral("Exec=/usr/bin/barrier\n")));
}

TEST(AutoStartManagerTests, FormatLaunchAgentPlistEscapesXml)
{
    const QString plist = AutoStartManager::formatLaunchAgentPlist(
        QStringLiteral("/Applications/Barrier & Tools/Barrier.app/Contents/MacOS/barrier"));
    EXPECT_TRUE(plist.contains(QStringLiteral("<string>com.wxm0394.barrier</string>")));
    EXPECT_TRUE(plist.contains(
        QStringLiteral("<string>/Applications/Barrier &amp; Tools/Barrier.app/Contents/MacOS/barrier</string>")));
    EXPECT_TRUE(plist.contains(QStringLiteral("<key>RunAtLoad</key>")));
    EXPECT_TRUE(plist.contains(QStringLiteral("<true/>")));
}

TEST(AutoStartManagerTests, FormatWindowsRunCommandNormalizesSlashesAndQuotes)
{
    const QString cmd = AutoStartManager::formatWindowsRunCommand(
        QStringLiteral("C:/Program Files/Barrier/barrier.exe"));
    EXPECT_EQ(cmd.toStdString(), "\"C:\\Program Files\\Barrier\\barrier.exe\"");
}
