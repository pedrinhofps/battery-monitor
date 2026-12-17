#pragma once

#include <optional>
#include <QSet>
#include <QTimer>
#include <QVariantMap>

class KernelBatteries final : public QObject {
    Q_OBJECT
public:
    KernelBatteries();
    void setCovered(QSet<QString> covered);
    // Empty key for unrelated sources, nullopt for rejected driver data.
    struct Identity {
        QString id, name, kind, transport;
    };
    std::optional<Identity> identity(QString native) const;
    const QVariantMap& devices() const { return readings_; }

signals:
    void changed();

private:
    void scan();
    void schedule();
    QString root_;
    QTimer debounce_, refresh_;
    bool watching_ = false;
    QSet<QString> covered_, candidates_;
    QVariantMap readings_;
};
