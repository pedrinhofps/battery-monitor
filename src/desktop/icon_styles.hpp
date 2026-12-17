#pragma once
#include "../local_files.hpp"
#include "../solid/solid.hpp"
#include <QBuffer>
#include <QDir>
#include <QFileSystemWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>

// Client-only decoration keyed by the same opaque IDs as v1. Plasma never writes.
class IconStyles : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap styles READ styles NOTIFY stylesChanged)
public:
    IconStyles()
    {
        connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, &IconStyles::reload);
        reload();
    }
    QVariantMap styles() const { return styles_; }
    Q_INVOKABLE QUrl solidSource(const QString& kind, const QColor& ink, int size) const
    {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        if (!solid::render(kind, ink, size).save(&buffer, "PNG")) return {};
        return QUrl::fromEncoded("data:image/png;base64," + bytes.toBase64());
    }
signals:
    void stylesChanged();
protected:
    bool saveStyle(const QString& id, const QVariantMap& style)
    {
        if (id.isEmpty() || id.size() > 256 || !local_files::regularOrMissing(path_)) return false;
        reload();
        if (!valid_) return false;
        auto next = styles_;
        if (style.isEmpty()) next.remove(id);
        else next[id] = style;
        const auto bytes = QJsonDocument::fromVariant(next).toJson(QJsonDocument::Compact);
        if (bytes.size() > styleFileLimit || !QDir().mkpath(folder_) || !local_files::save(path_, bytes)) return false;
        reload();
        return styles_ == next;
    }
private:
    static constexpr int styleFileLimit = 1024 * 1024;
    const QString root_ = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QString folder_ = root_ + "/battery-monitor";
    const QString path_ = folder_ + "/icon-styles.json";
    QFileSystemWatcher watcher_;
    QVariantMap styles_;
    bool valid_ = true;
    void reload()
    {
        if (!local_files::regularOrMissing(path_)) { valid_ = false; return; }
        const auto dir = QDir(folder_).exists() ? folder_ : root_;
        if (!watcher_.directories().contains(dir)) {
            if (!watcher_.directories().isEmpty()) watcher_.removePaths(watcher_.directories());
            if (QDir(dir).exists()) watcher_.addPath(dir);
        }
        QFile file(path_);
        QJsonObject next;
        valid_ = false;
        if (file.exists()) {
            if (file.size() > styleFileLimit || !file.open(QIODevice::ReadOnly)) return;
            auto json = QJsonDocument::fromJson(file.read(styleFileLimit + 1));
            if (!json.isObject()) return;
            next = json.object();
        }
        valid_ = true;
        if (styles_ != next.toVariantMap()) {
            styles_ = next.toVariantMap();
            emit stylesChanged();
        }
    }
};
