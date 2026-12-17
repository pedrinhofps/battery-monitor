#include "../launcher.hpp"
#include "autostart.hpp"
#include <QCoreApplication>
#include <QDir>
#include "../local_files.hpp"
#include <QSettings>
#include <QStandardPaths>

namespace
{
const QString entry = "autostart/battery-monitor.desktop";
}

bool Autostart::active()
{
    const auto path = QStandardPaths::locate(QStandardPaths::GenericConfigLocation, entry);
    if (path.isEmpty() || !local_files::regularOrMissing(path) || QFileInfo(path).size() > 65536) return false;
    QSettings file(path, QSettings::IniFormat);
    const auto target = file.value("Desktop Entry/TryExec").toString();
    if (!target.isEmpty() && !QFileInfo(target).isExecutable()) return false;
    if (!launcher::portable().isEmpty() && target != launcher::portable()) return false;
    return !file.value("Desktop Entry/Hidden", false).toBool() && file.contains("Desktop Entry/Exec");
}

bool Autostart::setEnabled(bool enabled)
{
    const auto image = launcher::portable();
    auto exe = image.isEmpty() ? QCoreApplication::applicationFilePath() : image;
    if (!QDir::isAbsolutePath(exe) || (enabled && !QFileInfo(exe).isExecutable())) return false;
    const auto tryExec = QString(exe).replace("\\", "\\\\").toUtf8();
    if (exe.contains('\n') || exe.contains('\r')) return false;
    // Escape the quoted Exec argument first, then the desktop entry string.
    exe.replace("\\", "\\\\")
        .replace("\"", "\\\"")
        .replace("$", "\\$")
        .replace("`", "\\`")
        .replace("%", "%%");
    exe.replace("\\", "\\\\");
    QFile source(":/session/battery-monitor.desktop.in");
    if (!source.open(QIODevice::ReadOnly)) return false;
    auto bytes = source.readAll()
                     .replace("@HIDDEN@", enabled ? "false" : "true")
                     .replace("@TRY_EXEC@", tryExec)
                     .replace("@EXEC@", "\"" + exe.toUtf8() + "\"" + (image.isEmpty() ? "" : " --service"));
    const auto root = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (!QDir(root).mkpath("autostart")) return false;
    if (!enabled)
        bytes = "[Desktop Entry]\nType=Application\nName=Battery Monitor\nHidden=true\n";
    const auto user = root + "/" + entry;
    if (!local_files::regularOrMissing(user)) return false;
    // Let the package own the default. Removing it then leaves no launch command.
    if (image.isEmpty()) {
        for (const auto& path : QStandardPaths::locateAll(QStandardPaths::GenericConfigLocation, entry)) {
            if (path == user || !local_files::regularOrMissing(path)) continue;
            QSettings system(path, QSettings::IniFormat);
            if (system.value("Desktop Entry/TryExec").toString() != QCoreApplication::applicationFilePath()) continue;
            if (enabled) return !QFileInfo::exists(user) || QFile::remove(user);
            break;
        }
    }
    return local_files::save(user, bytes);
}
