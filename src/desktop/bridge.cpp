#include "client.hpp"
#include <QQmlExtensionPlugin>
#include <QQmlEngine>
#include <QProcess>
#include "icon_path.hpp"
#include "icon_styles.hpp"

// One read-only client per QML engine. No desktop engine, providers or alert policy.
class PanelModel : public IconStyles {
    Q_OBJECT
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QVariantList cards READ cards NOTIFY cardsChanged)
    Q_PROPERTY(QVariantList known READ known NOTIFY changed)
    Q_PROPERTY(QString language READ language NOTIFY changed)
    Client client_{false};
public:
    PanelModel()
    {
        connect(&client_, &Client::updated, this, &PanelModel::changed);
        connect(&client_, &Client::cardsChanged, this, &PanelModel::cardsChanged);
    }
    QString status() const { return client_.status(); }
    QString language() const { return client_.language(); }
    QVariantList cards() const { return client_.cards(); }
    QVariantList known() const { return client_.known(); }

    Q_INVOKABLE QUrl source(const QString& name) const
    {
        return importedIcon(name);
    }
    Q_INVOKABLE bool openDesktop() const
    {
        return QProcess::startDetached(BATTERY_DESKTOP_PATH, {"--page", "devices"});
    }
signals:
    void changed();
    void cardsChanged();
};

class BatteryBridge : public QQmlExtensionPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char* uri) override
    {
        qmlRegisterSingletonType<PanelModel>(uri, 1, 0, "Monitor",
            [](QQmlEngine*, QJSEngine*) -> QObject* { return new PanelModel; });
    }
};
#include "bridge.moc"
