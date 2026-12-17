#pragma once

#include <QFileInfo>
#include <QSaveFile>

// XDG roots are user-selected. Never follow links inside application-managed paths.
// Reject special files before opening them (a FIFO could block the session thread).
namespace local_files {
inline bool regularOrMissing(const QString& path, int parents = 1)
{
    QFileInfo info(path);
    if (info.isSymLink() || (info.exists() && !info.isFile())) return false;
    for (int i = 0; i < parents; ++i) {
        info = QFileInfo(info.absolutePath());
        if (info.isSymLink() || (info.exists() && !info.isDir())) return false;
    }
    return true;
}

inline bool save(const QString& path, const QByteArray& bytes, int parents = 1)
{
    if (!regularOrMissing(path, parents)) return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) &&
           file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) &&
           file.write(bytes) == bytes.size() && file.commit();
}
}
