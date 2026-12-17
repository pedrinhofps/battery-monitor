#include <QIcon>
#include "client.hpp"
#include "icons.hpp"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTranslator>
#include <QImage>
#include <QPointer>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDBusConnection>
#include <QDBusMessage>

class Desktop final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.batterymonitor.Desktop1")
public:
    QPointer<QQuickWindow> window;
public slots:
    void Show(const QString& page)
    {
        if (!window) return;
        if (!page.isEmpty()) {
            window->setProperty("customize", page == "customize");
            window->setProperty("page", page == "settings" || page == "customize" ? 3 :
                                        page == "notifications" ? 2 : page == "widget" ? 1 : 0);
        }
        if (window->visibility() == QWindow::Minimized) window->showNormal();
        window->show();
        window->raise();
        window->requestActivate();
    }
    void Close() { if (window) window->close(); }
};

int main(int argc, char** argv)
{
    // These flat cards need no GPU effects. Preserve explicit renderer choices.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND") && qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND"))
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    QGuiApplication app(argc, argv);
    app.setApplicationVersion(BATTERY_VERSION);
    app.setDesktopFileName("battery-monitor");
    app.setWindowIcon(QIcon(":/battery-monitor.svg"));
    QGuiApplication::setApplicationDisplayName("Battery Monitor");
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOptions({
        {"demo", "Connect only to the simulated session service."},
        {"language", "Interface language (en or pt_BR).", "locale", QLocale::system().name()},
        {"theme", "Initial theme (system, dark or light).", "name", "system"},
        {"page", "Open devices, widget, settings, customize or notifications.", "page"},
        {"capture", "Save only this window as PNG and exit.", "file"},
        {"delay", "Capture delay in milliseconds.", "ms", "1200"},
        {"size", "Initial window size, e.g. 900x640.", "size"}
    });
    parser.process(app);
    Desktop desktop;
    auto bus = QDBusConnection::sessionBus();
    if (!parser.isSet("demo") && !parser.isSet("capture")) {
        const QString name = "org.batterymonitor.Desktop1";
        if (!bus.registerObject("/Desktop", &desktop, QDBusConnection::ExportAllSlots)) return 1;
        if (!bus.registerService(name)) {
            auto message = QDBusMessage::createMethodCall(name, "/Desktop", name, "Show");
            message << parser.value("page");
            return bus.call(message, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage ? 0 : 2;
        }
        // Losing the entire login bus also removes our single-instance name.
        // Loss of only Service1 still leaves the window available for recovery.
        bus.connect({}, "/org/freedesktop/DBus/Local", "org.freedesktop.DBus.Local",
                    "Disconnected", &app, SLOT(quit()));
        bus.connect("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1",
                    "org.batterymonitor.Monitor1", "Stopping", &app, SLOT(quit()));
    }
    QTranslator translator;
    const bool translated = translator.load(":/i18n/pt_BR.qm");
    Icons icons;
    Client client(parser.isSet("demo"), parser.isSet("language") ? parser.value("language") : QString{});
    QQmlApplicationEngine engine;
    bool portuguese = false;
    auto translate = [&] {
        const auto language = client.language();
        if (!translated || portuguese == language.startsWith("pt")) return;
        portuguese = !portuguese;
        if (portuguese) app.installTranslator(&translator);
        else app.removeTranslator(&translator);
        engine.retranslate();
    };
    translate();
    QObject::connect(&client, &Client::preferencesChanged, &engine, translate);
    engine.rootContext()->setContextProperty("icons", &icons);
    engine.rootContext()->setContextProperty("initialPage", parser.value("page"));
    engine.rootContext()->setContextProperty("client", &client);
    engine.rootContext()->setContextProperty("initialTheme", parser.isSet("theme") ? parser.value("theme") : QString{});
    const auto package = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
        "plasma/plasmoids/org.batterymonitor.panel", QStandardPaths::LocateDirectory);
    engine.rootContext()->setContextProperty("widgetFound", !package.isEmpty() &&
        QFileInfo::exists(package + "/metadata.json") && QFileInfo::exists(package + "/contents/ui/main.qml") &&
        QFileInfo::exists(package + "/contents/bridge/libbatterybridge.so"));
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty()) return 1;
    QPointer<QQuickWindow> window = qobject_cast<QQuickWindow*>(engine.rootObjects().front());
    desktop.window = window;
    const auto dimensions = parser.value("size").split('x');
    if (dimensions.size() == 2) window->resize(dimensions[0].toInt(), dimensions[1].toInt());
    if (parser.isSet("capture")) {
        QTimer::singleShot(parser.value("delay").toInt(), window, [&] {
            app.exit(window->grabWindow().save(parser.value("capture"), "PNG") ? 0 : 2);
        });
    }
    const int result = app.exec();
    // Canvas releases painting resources through deferred deletion.
    delete window.data();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return result;
}

#include "main.moc"
