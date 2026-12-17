#pragma once
#include <QDBusServiceWatcher>
#include <QJsonObject>
#include <QTimer>

class Feed : public QObject {
    Q_OBJECT
  public:
    Feed();
    QJsonObject devices;
    bool ready = false;
  signals:
    void updated();
  private slots:
    void changed(QString, QVariantMap, QStringList);

  private:
    void read();
    void apply(const QVariantMap &);
    void project();
    QDBusServiceWatcher owner;
    QTimer expiry;
    QVariantMap raw;
    QJsonObject names;
    quint64 generation = 0;
};
