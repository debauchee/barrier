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

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>

namespace {

QString xmlEscape(QString value)
{
    value.replace('&', QStringLiteral("&amp;"));
    value.replace('<', QStringLiteral("&lt;"));
    value.replace('>', QStringLiteral("&gt;"));
    value.replace('"', QStringLiteral("&quot;"));
    value.replace('\'', QStringLiteral("&apos;"));
    return value;
}

#if defined(Q_OS_LINUX)
QString linuxAutoStartPath()
{
    QString configRoot = qEnvironmentVariable("XDG_CONFIG_HOME").trimmed();
    if (configRoot.isEmpty()) {
        configRoot = QDir::homePath() + QStringLiteral("/.config");
    }
    return QDir(configRoot).filePath(QStringLiteral("autostart/barrier.desktop"));
}
#elif defined(Q_OS_MAC)
QString macLaunchAgentPath()
{
    return QDir::homePath() + QStringLiteral("/Library/LaunchAgents/com.wxm0394.barrier.plist");
}
#elif defined(Q_OS_WIN)
const char* const kWindowsRunKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const char* const kWindowsRunValueName = "Barrier";
#endif

bool writeFileAtomically(const QString& path, const QByteArray& content, QString* errorMessage)
{
    QFileInfo info(path);
    QDir parentDir = info.dir();
    if (!parentDir.exists() && !parentDir.mkpath(QStringLiteral("."))) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("Failed to create directory: %1").arg(parentDir.path());
        }
        return false;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorMessage != nullptr) {
            *errorMessage = file.errorString();
        }
        return false;
    }
    if (file.write(content) != content.size() || !file.commit()) {
        if (errorMessage != nullptr) {
            *errorMessage = file.errorString();
        }
        return false;
    }
    return true;
}

} // namespace

QString AutoStartManager::resolveExecutablePath()
{
#if defined(Q_OS_LINUX)
    const QString appImagePath = qEnvironmentVariable("APPIMAGE").trimmed();
    if (!appImagePath.isEmpty() && QFileInfo::exists(appImagePath)) {
        return appImagePath;
    }
#endif
    const QString appPath = QCoreApplication::applicationFilePath();
#if defined(Q_OS_WIN)
    return QDir::toNativeSeparators(appPath);
#else
    return appPath;
#endif
}

QString AutoStartManager::formatDesktopEntry(const QString& execPath)
{
    QString escaped = execPath;
    escaped.replace('\\', QStringLiteral("\\\\"));
    escaped.replace('"', QStringLiteral("\\\""));
    if (escaped.contains(' ') || escaped.contains('\t')) {
        escaped = QStringLiteral("\"%1\"").arg(escaped);
    }

    QString out;
    QTextStream ts(&out);
    ts << "[Desktop Entry]\n"
       << "Type=Application\n"
       << "Version=1.0\n"
       << "Name=Barrier\n"
       << "Comment=Mouse and keyboard sharing utility\n"
       << "Exec=" << escaped << "\n"
       << "Icon=barrier\n"
       << "Terminal=false\n"
       << "X-GNOME-Autostart-enabled=true\n";
    return out;
}

QString AutoStartManager::formatLaunchAgentPlist(const QString& execPath)
{
    const QString escapedExec = xmlEscape(execPath);
    QString out;
    QTextStream ts(&out);
    ts << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
       << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
       << "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
       << "<plist version=\"1.0\">\n"
       << "<dict>\n"
       << "    <key>Label</key>\n"
       << "    <string>com.wxm0394.barrier</string>\n"
       << "    <key>ProgramArguments</key>\n"
       << "    <array>\n"
       << "        <string>" << escapedExec << "</string>\n"
       << "    </array>\n"
       << "    <key>RunAtLoad</key>\n"
       << "    <true/>\n"
       << "    <key>KeepAlive</key>\n"
       << "    <false/>\n"
       << "</dict>\n"
       << "</plist>\n";
    return out;
}

QString AutoStartManager::formatWindowsRunCommand(const QString& execPath)
{
    QString native = execPath;
    native.replace('/', '\\');
    return QStringLiteral("\"%1\"").arg(native);
}

bool AutoStartManager::isEnabled()
{
#if defined(Q_OS_LINUX)
    return QFileInfo::exists(linuxAutoStartPath());
#elif defined(Q_OS_MAC)
    return QFileInfo::exists(macLaunchAgentPath());
#elif defined(Q_OS_WIN)
    QSettings reg(QString::fromLatin1(kWindowsRunKey), QSettings::NativeFormat);
    return reg.contains(QString::fromLatin1(kWindowsRunValueName));
#else
    return false;
#endif
}

bool AutoStartManager::setEnabled(bool enabled, QString* errorMessage)
{
#if defined(Q_OS_LINUX)
    const QString path = linuxAutoStartPath();
    if (!enabled) {
        if (!QFile::exists(path)) {
            return true;
        }
        QFile file(path);
        if (!file.remove()) {
            if (errorMessage != nullptr) {
                *errorMessage = file.errorString();
            }
            return false;
        }
        return true;
    }
    const QByteArray payload = formatDesktopEntry(resolveExecutablePath()).toUtf8();
    return writeFileAtomically(path, payload, errorMessage);
#elif defined(Q_OS_MAC)
    const QString path = macLaunchAgentPath();
    if (!enabled) {
        if (!QFile::exists(path)) {
            return true;
        }
        QFile file(path);
        if (!file.remove()) {
            if (errorMessage != nullptr) {
                *errorMessage = file.errorString();
            }
            return false;
        }
        return true;
    }
    const QByteArray payload = formatLaunchAgentPlist(resolveExecutablePath()).toUtf8();
    return writeFileAtomically(path, payload, errorMessage);
#elif defined(Q_OS_WIN)
    QSettings reg(QString::fromLatin1(kWindowsRunKey), QSettings::NativeFormat);
    const QString key = QString::fromLatin1(kWindowsRunValueName);
    if (!enabled) {
        reg.remove(key);
    } else {
        reg.setValue(key, formatWindowsRunCommand(resolveExecutablePath()));
    }
    reg.sync();
    if (reg.status() != QSettings::NoError) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("Failed to update Windows startup registry entry.");
        }
        return false;
    }
    return true;
#else
    Q_UNUSED(enabled);
    if (errorMessage != nullptr) {
        *errorMessage = QStringLiteral("Autostart is not supported on this platform.");
    }
    return false;
#endif
}
