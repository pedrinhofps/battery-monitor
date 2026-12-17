#pragma once
#include "core/monitor.hpp"
#include "openrazer.hpp"
#include "kernel_batteries.hpp"
#include <QDBusObjectPath>
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QTimer>
#include <QVariantMap>

class Settings;

class SystemBatteries final : public QObject {
    Q_OBJECT
public:
    SystemBatteries(QDBusConnection bus, const Settings& settings);
    const battery::Monitor::Mirrors& mirrors() const { return mirrors_; }
    QVariantMap devices(std::optional<battery::Clock::time_point>* deadline = nullptr) const;
    QSet<QString> confirmedAbsent() const { return disconnected_ | (removed_ - connected_); }

signals:
    void changed();

private slots:
    void podsEvent();
    void podsProperties(const QString& interface, const QVariantMap& changed, const QStringList& invalid);
    void blueEvent();
    void powerEvent();
    void powerRemoved(const QDBusObjectPath& path);
    void blueProperties(const QString& interface, const QVariantMap& changed, const QStringList& invalid);
    void powerProperties(const QString& interface, const QVariantMap& changed, const QStringList& invalid,
                         const QDBusMessage& signal);

private:
    void podsScan();
    void blueScan();
    void powerScan();
    void readPower(const QStringList& paths, bool replace);
    void publishPower();
    void updateCoverage();
    const Settings& settings_;
    QMap<QString, QString> legacyKeys_;
    KernelBatteries kernel_;
    OpenRazer razer_;
    QDBusConnection bus_;
    QDBusServiceWatcher owners_;
    QDBusServiceWatcher podsOwner_;
    QTimer podsTimer_;
    bool podsRunning_ = false;
    quint64 podsVersion_ = 0;
    QSet<QString> connected_;
    QVariantMap parts_;
    QTimer blueTimer_, powerTimer_;
    quint64 blueVersion_ = 0, powerVersion_ = 0;
    battery::Monitor::Mirrors mirrors_;
    QVariantMap blue_, power_;
    QSet<QString> disconnected_, pendingRemoved_, removed_;
    struct PowerEntry {
        QVariantMap reading;
        battery::Monitor::Mirrors mirrors;
        bool absent = false;
    };
    QMap<QString, PowerEntry> powerEntries_;
    QSet<QString> dirtyPower_, pendingPower_;
    bool enumeratePower_ = true;
};
