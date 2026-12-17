#pragma once
#include <QJsonObject>
#include <QVariantMap>

class Settings
{
public:
    explicit Settings(bool memoryOnly = false);
    QString json() const;
    QJsonObject general() const { return data_["general"].toObject(); }
    QJsonObject device(const QString& id) const;
    bool discover(const QVariantMap& devices);
    QString update(const QString& expected, const QString& id, const QString& patch);

private:
    bool commit(const QJsonObject& next);
    QJsonObject data_;
    QString path_;
    QByteArray disk_;
    bool protected_ = false;
};
