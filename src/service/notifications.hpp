#pragma once
#include <QSet>
#include <QVariantMap>
#include <optional>
class Settings;

class Notifications
{
public:
    void observe(const QVariantMap& devices, const QSet<QString>& absent, const Settings& settings);

private:
    struct State {
        std::optional<bool> connected, full;
        int low = -1, critical = -1;
        bool lowArmed = false, criticalArmed = false, resetAfterGap = false;
        QString inputTransport;
    };
    QMap<QString, State> states_;
};
