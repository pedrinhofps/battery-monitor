#pragma once
#include "icon_styles.hpp"
#include <QUrl>

class Icons : public IconStyles
{
    Q_OBJECT
public:
    Q_INVOKABLE bool setStyle(const QString& id, const QVariantMap& style) { return saveStyle(id, style); }
    Q_INVOKABLE QString importFile(const QUrl& url) const;
    Q_INVOKABLE QUrl source(const QString& name) const;
};
