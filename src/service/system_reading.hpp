#pragma once

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QVariantMap>

namespace system_reading {
inline QString key(const QString& source, const QString& value)
{
    const auto digest = QCryptographicHash::hash(value.toUtf8(), QCryptographicHash::Sha256);
    return source + ":" + QString::fromLatin1(digest.toHex().left(32));
}

inline QString address(QString text)
{
    static const QRegularExpression mac("^(?:[0-9A-F]{2}:){5}[0-9A-F]{2}$");
    text = text.toUpper().replace('_', ':');
    return mac.match(text).hasMatch() ? text : QString{};
}

inline QVariantMap fields(QString name, QString type, QString link, int percent, QString charge)
{
    return {{"Name", name}, {"Kind", type}, {"Transport", link}, {"Percent", percent},
            {"Experimental", false}, {"Availability", "current"}, {"Connection", "responding"},
            {"Charge", charge}, {"Fault", "none"}};
}
} // namespace system_reading
