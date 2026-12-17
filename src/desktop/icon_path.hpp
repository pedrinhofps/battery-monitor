#pragma once
#include <QCryptographicHash>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include "../local_files.hpp"

inline QString iconDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/battery-monitor/icons/";
}

inline QUrl importedIcon(const QString& name)
{
    static const QRegularExpression pattern(R"(\A[a-f0-9]{64}\.png\z)");
    if (!pattern.match(name).hasMatch()) return {};
    QFile file(iconDirectory() + name);
    const QFileInfo info(file);
    if (!local_files::regularOrMissing(file.fileName(), 2) || !info.isFile() || info.size() > 1024 * 1024 || !file.open(QIODevice::ReadOnly))
        return {};
    const auto data = file.read(1024 * 1024);
    if (!data.startsWith("\x89PNG\r\n\x1a\n") ||
        QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() != name.left(64).toLatin1())
        return {};
    return QUrl::fromLocalFile(file.fileName());
}
