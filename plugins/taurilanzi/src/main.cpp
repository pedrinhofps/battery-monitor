#include "assets.hpp"
#include "feed.hpp"
#include "render.hpp"
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QWebSocket>

namespace {
const QString uuid = "io.github.pedrinhofps.batterymonitor";
struct Key {
    QString action;
    bool visible = false, inspecting = false;
    QSize size;
    QJsonObject settings, lastScene, lastCatalog;
    QString png, sent;
};

class Plugin : public QObject {
    Feed feed;
    QWebSocket socket;
    QHash<QString, Key> keys;

    void send(QJsonObject data) {
        socket.sendTextMessage(QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact)));
    }
    void update(const QString &context, Key &key, bool initial = false) {
        if (!key.visible && !key.inspecting)
            return;
        bool wide = key.action == uuid + ".dashboard";
        auto next = scene(key.settings, feed.devices, wide);
        if (next != key.lastScene) {
            key.lastScene = next;
            key.png = render(next, key.size);
        }
        if (key.visible && key.sent != key.png) {
            send({{"event", "setImage"},
                  {"context", context},
                  {"payload", QJsonObject{{"image", key.png}, {"target", 0}}}});
            key.sent = key.png;
        }
        if (!key.inspecting)
            return;
        QJsonObject list;
        for (auto it = feed.devices.constBegin(); it != feed.devices.constEnd(); ++it)
            list[it.key()] = it.value().toObject().value("name");
        QJsonObject payload{{"image", key.png}, {"devices", list}, {"ready", feed.ready}};
        if (!initial && payload == key.lastCatalog)
            return;
        key.lastCatalog = payload;
        if (initial)
            payload["fonts"] = QJsonArray::fromStringList(families());
        send({{"event", "sendToPropertyInspector"},
              {"context", context},
              {"action", key.action},
              {"payload", payload}});
    }
    void receive(QJsonObject message) {
        auto action = message["action"].toString(), context = message["context"].toString(),
             event = message["event"].toString();
        if (context.isEmpty() || (action != uuid + ".device" && action != uuid + ".dashboard"))
            return;
        auto payload = message["payload"].toObject();
        if (event == "sendToPlugin" && payload.contains("importPng")) {
            if (!keys.value(context).inspecting)
                return;
            auto id = storeAsset(payload["importPng"].toString());
            send({{"event", "sendToPropertyInspector"},
                  {"context", context},
                  {"action", action},
                  {"payload", QJsonObject{{"asset", id}, {"request", payload["request"]}}}});
            return;
        }
        if (event == "keyDown") {
            if (keys.contains(context) && keys[context].visible && keys[context].settings["press"] == "open")
                QProcess::startDetached("/usr/bin/battery-monitor", {});
            return;
        }
        if (event != "willAppear" && event != "sendToPlugin" && !keys.contains(context))
            return;
        auto &key = keys[context];
        key.action = action;
        if (!key.size.isValid())
            key.size = QSize(action.endsWith(".dashboard") ? 452 : 196, 196);
        if (event == "willAppear") {
            key.visible = true;
            int w = payload["width"].toInt();
            if ((w == 196 || w == 452) && payload["height"].toInt() == 196 && key.size.width() != w) {
                key.size.setWidth(w);
                key.lastScene = {};
            }
            key.settings = payload["settings"].toObject();
        } else if (event == "didReceiveSettings") {
            key.settings = payload["settings"].toObject();
        } else if (event == "sendToPlugin") {
            key.inspecting = true;
            if (!key.visible)
                key.settings = payload["settings"].toObject();
        } else if (event == "willDisappear") {
            key.visible = false;
            key.sent.clear();
        } else if (event == "propertyInspectorDidDisappear") {
            key.inspecting = false;
        } else
            return;
        if (!key.visible && !key.inspecting) {
            keys.remove(context);
            return;
        }
        update(context, key, event == "sendToPlugin" && payload["init"].toBool());
    }

  public:
    explicit Plugin(quint16 port) {
        connect(&socket, &QWebSocket::connected, this,
                [this] { send({{"event", "registerPlugin"}, {"uuid", uuid}}); });
        connect(&socket, &QWebSocket::disconnected, qApp, &QCoreApplication::quit);
        connect(&socket, &QWebSocket::errorOccurred, this, [] { QCoreApplication::exit(1); });
        connect(&socket, &QWebSocket::textMessageReceived, this,
                [this](const QString &text) { receive(QJsonDocument::fromJson(text.toUtf8()).object()); });
        connect(&feed, &Feed::updated, this, [this] {
            for (auto it = keys.begin(); it != keys.end(); ++it)
                update(it.key(), it.value());
        });
        socket.open(QUrl(QString("ws://127.0.0.1:%1").arg(port)));
    }
};
} // namespace

int main(int argc, char **argv) {
    QMap<QString, QString> args;
    for (int i = 1; i + 1 < argc; i += 2)
        args[argv[i]] = argv[i + 1];
    auto port = args["-port"].toUShort();
    if (!port || args["-pluginUUID"] != uuid || args["-registerEvent"] != "registerPlugin")
        return 2;
    char platform[] = "-platform", offscreen[] = "offscreen";
    char *qtArgs[] = {argv[0], platform, offscreen, nullptr};
    int count = 3;
    QGuiApplication app(count, qtArgs);
    Plugin plugin(port);
    return app.exec();
}
