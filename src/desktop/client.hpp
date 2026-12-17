#pragma once
#include <QDBusServiceWatcher>
#include <QTimer>
#include <QVariantList>

class Client final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString status READ status NOTIFY updated)
    Q_PROPERTY(QVariantList cards READ cards NOTIFY cardsChanged)
    Q_PROPERTY(QVariantMap general READ general NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantList known READ known NOTIFY preferencesChanged)
    Q_PROPERTY(QString revision READ revision NOTIFY preferencesChanged)
    Q_PROPERTY(QString language READ language NOTIFY preferencesChanged)
    Q_PROPERTY(bool autostartActive READ autostartActive NOTIFY updated)
    Q_PROPERTY(bool simulated READ simulated CONSTANT)
    Q_PROPERTY(qlonglong nowMs READ nowMs NOTIFY tick)
    Q_PROPERTY(QString reason READ reason NOTIFY updated)
public:
    explicit Client(bool demo, QString languageOverride = {});
    QString language() const;
    qlonglong nowMs() const;
    QString status() const { return status_; }
    QVariantList cards() const { return cards_; }
    QVariantMap general() const { return settings_.value("general").toMap(); }
    QVariantList known() const;
    QString revision() const { return revision_; }
    Q_INVOKABLE void edit(QString expected, QString id, QVariantMap patch);
    bool autostartActive() const { return autostart_; }
    Q_INVOKABLE void stopMonitoring();
    Q_INVOKABLE bool startMonitoring();
    bool simulated() const { return demo_; }
    QString reason() const { return reason_; }
signals:
    void updated();
    void cardsChanged();
    void tick();
    void preferencesChanged();
    void failed(QString reason);
private slots:
    void disconnected();
    void properties(const QString& interface, const QVariantMap& changed, const QStringList& invalid);
private:
    void read();
    void preferences(QString json);
    QString revision_, languageOverride_;
    QVariantMap settings_;
    void rebuild();
    void scheduleExpiry();
    void reset(QString state);
    QString service_, status_ = "loading", reason_;
    bool demo_;
    bool autostart_ = false;
    QDBusServiceWatcher watcher_;
    QVariantMap devices_;
    QVariantList cards_;
    QTimer age_;
    quint64 generation_ = 0;
};
