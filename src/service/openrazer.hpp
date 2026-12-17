#pragma once

#include <QDBusServiceWatcher>
#include <QTimer>
#include <QVariantMap>

class OpenRazer final : public QObject {
    Q_OBJECT
public:
    OpenRazer();
    void setCovered(QSet<QString> ids);
    const QVariantMap& devices() const { return readings_; }
    static QString identity(const QString& serial);

signals:
    void changed();

private slots:
    void topologyChanged();

private:
    struct Device {
        QString path, name, kind, transport;
        bool charge = false;
        quint64 generation = 0, request = 0;
    };
    void discover(bool retry);
    void inspect(const QString& id, const QString& path);
    void poll(const QString& id);
    void updateTimer();
    QDBusServiceWatcher watcher_;
    QTimer debounce_, timer_;
    QString owner_;
    quint64 generation_ = 0, sequence_ = 0;
    QMap<QString, Device> devices_;
    QSet<QString> covered_;
    QVariantMap readings_;
};
