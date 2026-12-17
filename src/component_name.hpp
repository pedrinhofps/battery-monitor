#pragma once

#include <QString>

// v1 child keys encode the provider identity even while the child is absent.
inline QString componentParent(const QString& id)
{
    const auto slash = id.indexOf('/');
    if (slash <= 0 || slash == id.size() - 1 || id.lastIndexOf('/') != slash) return {};
    return id.left(slash);
}

inline QString componentSetName(const QString& name)
{
    const auto suffix = name.lastIndexOf(" · ");
    return suffix > 0 ? name.left(suffix) : name;
}

// v1 names carry an English suffix so older clients can distinguish the parts.
inline QString componentName(const QString& id, QString name, bool portuguese)
{
    if (!portuguese || !id.startsWith("bt:")) return name;
    if (id.endsWith("/left") && name.endsWith(" · Left")) return name.chopped(4) + "Esquerdo";
    if (id.endsWith("/right") && name.endsWith(" · Right")) return name.chopped(5) + "Direito";
    if (id.endsWith("/case") && name.endsWith(" · Case")) return name.chopped(4) + "Estojo";
    return name;
}
