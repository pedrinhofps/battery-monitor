#include "../launcher.hpp"
#include "tray.hpp"
#include <QDBusConnection>
#include <QCoreApplication>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QProcess>
#include <csignal>

namespace
{
const QString watcher = "org.kde.StatusNotifierWatcher";
const QString connection = "battery-status-notifier";
const QString menuPath = "/Menu";
void openWindow(const QString& page)
{
    QProcess desktop;
    launcher::prepare(desktop, false, {"--page", page});
    desktop.setChildProcessModifier([] {
        sigset_t empty;
        sigemptyset(&empty);
        sigprocmask(SIG_SETMASK, &empty, nullptr);
    });
    if (!desktop.startDetached()) qWarning() << "Cannot open Battery Monitor";
}
} // namespace

// com.canonical.dbusmenu represents each child as a variant containing another layout.
struct MenuLayout {
    int id = 0;
    QVariantMap properties;
    QVariantList children;
};
Q_DECLARE_METATYPE(MenuLayout)
QDBusArgument& operator<<(QDBusArgument& arg, const MenuLayout& item)
{
    arg.beginStructure();
    arg << item.id << item.properties << item.children;
    arg.endStructure();
    return arg;
}
const QDBusArgument& operator>>(const QDBusArgument& arg, MenuLayout& item)
{
    arg.beginStructure();
    arg >> item.id >> item.properties >> item.children;
    arg.endStructure();
    return arg;
}

class Menu final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.canonical.dbusmenu")
    Q_PROPERTY(uint Version READ version CONSTANT)
    Q_PROPERTY(QString TextDirection READ direction CONSTANT)
    Q_PROPERTY(QString Status READ status CONSTANT)
public:
    explicit Menu(bool pt)
        : labels_{"", pt ? "Abrir Battery Monitor" : "Open Battery Monitor",
                  pt ? "Configurações" : "Settings", pt ? "Encerrar monitoramento" : "Stop monitoring"}
    {
        qDBusRegisterMetaType<MenuLayout>();
    }
    uint version() const { return 3; }
    QString direction() const { return "ltr"; }
    QString status() const { return "normal"; }
public slots:
    uint GetLayout(int parentId, int depth, const QStringList&, MenuLayout& layout)
    {
        layout.id = parentId;
        if (parentId == 0) {
            layout.properties.insert("children-display", "submenu");
            if (depth != 0)
                for (int i = 1; i < labels_.size(); ++i)
                    layout.children.append(QVariant::fromValue(MenuLayout{i, {{"label", labels_[i]}}, {}}));
        } else
            layout.properties.insert("label", labels_.value(parentId));
        return 1;
    }
    bool AboutToShow(int) { return false; }
    void Event(int id, const QString& event, const QDBusVariant&, uint)
    {
        if (event != "clicked") return;
        if (id == 1 || id == 2) openWindow(id == 2 ? "settings" : "devices");
        if (id == 3) QCoreApplication::quit();
    }

private:
    QStringList labels_;
};

class TrayItem final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")
    Q_PROPERTY(QString Category READ category CONSTANT)
    Q_PROPERTY(QString Id READ id CONSTANT)
    Q_PROPERTY(QString Title READ title CONSTANT)
    Q_PROPERTY(QString Status READ status CONSTANT)
    Q_PROPERTY(QString IconName READ icon CONSTANT)
    Q_PROPERTY(QDBusObjectPath Menu READ menu CONSTANT)
    Q_PROPERTY(bool ItemIsMenu READ isMenu CONSTANT)
public:
    explicit TrayItem(bool pt)
        : portuguese(pt), menu_(pt),
          bus_(QDBusConnection::connectToBus(QDBusConnection::SessionBus, connection))
    {
        if (bus_.registerObject("/StatusNotifierItem", this,
                                QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots) &&
            bus_.registerObject(menuPath, &menu_,
                                QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots))
            announce();
    }
    ~TrayItem() override { QDBusConnection::disconnectFromBus(connection); }
    void announce()
    {
        auto msg = QDBusMessage::createMethodCall(watcher, "/StatusNotifierWatcher", watcher,
                                                  "RegisterStatusNotifierItem");
        msg.setAutoStartService(false);
        msg << QStringLiteral("/StatusNotifierItem");
        bus_.send(msg);
    }
    QString category() const { return "Hardware"; }
    QString id() const { return "battery-monitor"; }
    QString title() const { return "Battery Monitor"; }
    QString status() const { return "Active"; }
    QString icon() const { return "battery-good"; }
    QDBusObjectPath menu() const { return QDBusObjectPath(menuPath); }
    bool isMenu() const { return false; }
    const bool portuguese;
public slots:
    void Activate(int, int) { openWindow("devices"); }
    void SecondaryActivate(int, int) { openWindow("settings"); }

private:
    Menu menu_;
    QDBusConnection bus_;
};

Tray::Tray() : watcher_(watcher, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForRegistration)
{
    connect(&watcher_, &QDBusServiceWatcher::serviceRegistered, this, [this] {
        if (item_) item_->announce();
    });
}
Tray::~Tray() = default;
void Tray::configure(bool enabled, bool portuguese)
{
    if (item_ && (!enabled || item_->portuguese != portuguese)) item_.reset();
    if (enabled && !item_) item_ = std::make_unique<TrayItem>(portuguese);
}

#include "tray.moc"
