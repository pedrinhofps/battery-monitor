#pragma once
#include <QDBusServiceWatcher>
#include <memory>
class TrayItem;

class Tray final : public QObject
{
public:
    Tray();
    ~Tray();
    void configure(bool enabled, bool portuguese);

private:
    QDBusServiceWatcher watcher_;
    std::unique_ptr<TrayItem> item_;
};
