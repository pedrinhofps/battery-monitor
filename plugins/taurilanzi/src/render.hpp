#pragma once
#include <QJsonObject>
#include <QSize>
QJsonObject scene(QJsonObject settings, const QJsonObject &devices, bool wide);
QString render(const QJsonObject &scene, QSize size);
QStringList families();
