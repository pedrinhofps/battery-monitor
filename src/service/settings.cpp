#include "settings.hpp"
#include "../component_name.hpp"
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QLockFile>
#include <QRegularExpression>
#include "../local_files.hpp"
#include <QStandardPaths>

namespace
{
constexpr int limit = 1024 * 1024;
QJsonObject defaults()
{
    return {{"theme", "system"},
            {"language", QLocale::system().language() == QLocale::Portuguese ? "pt_BR" : "en"},
            {"autostart", true},
            {"tray", false},
            {"close", "continue"},
            {"showDisconnected", false}};
}

QJsonObject preferences()
{
    return {{"name", ""},         {"icon", "auto"},          {"mode", "threshold"},
            {"color", "#32b48e"}, {"visibility", "inherit"}, {"low", 15},
            {"critical", 5},      {"notifyLow", true},       {"notifyCritical", true},
            {"connected", false}, {"disconnected", false},   {"full", false}};
}

bool valid(const QJsonObject& data)
{
    auto matches = [](QJsonObject value, QJsonObject schema) {
        if (value.keys() != schema.keys()) return false;
        for (auto it = schema.begin(); it != schema.end(); ++it)
            if (value.value(it.key()).type() != it.value().type()) return false;
        return true;
    };
    auto g = data["general"].toObject();
    if (data.size() != 3 || data["version"].toInt() != 1 || !data["devices"].isArray() ||
        !matches(g, defaults()) || !QStringList{"en", "pt_BR"}.contains(g["language"].toString()) ||
        !QStringList{"system", "light", "dark"}.contains(g["theme"].toString()) ||
        !QStringList{"continue", "hide", "quit"}.contains(g["close"].toString()))
        return false;
    QSet<QString> ids;
    auto schema = preferences();
    for (auto k : {"id", "original", "kind", "transport"})
        schema.insert(k, "");
    static const QRegularExpression icon(
        R"(\A(auto|mouse|headset|keyboard|phone|speaker|gamepad|device|[a-f0-9]{64}\.png)\z)");
    static const QRegularExpression color(R"(\A#[a-fA-F0-9]{6}\z)");
    for (auto item : data["devices"].toArray()) {
        auto d = item.toObject();
        auto id = d["id"].toString();
        if (id == "usb:373b:12cc:0503:01" && d.contains("keepLast")) {
            if (!d.take("keepLast").isBool()) return false;
        }
        int low = d["low"].toInt(-1), critical = d["critical"].toInt(-1);
        if (!matches(d, schema) || id.isEmpty() || id.size() > 256 || ids.contains(id) || critical < 0 || critical >= low ||
            low > 100 || d["original"].toString().size() > 128 || d["kind"].toString().size() > 32 ||
            d["transport"].toString().size() > 32 || d["name"].toString().size() > 80 ||
            d["name"].toString().contains(QRegularExpression("[\\x00-\\x1f]")) ||
            !icon.match(d["icon"].toString()).hasMatch() || !color.match(d["color"].toString()).hasMatch() ||
            !QStringList{"threshold", "gradient", "fixed"}.contains(d["mode"].toString()) ||
            !QStringList{"inherit", "show", "hide"}.contains(d["visibility"].toString()))
            return false;
        ids.insert(id);
    }
    return true;
}

QByteArray readFile(const QString& path)
{
    if (!local_files::regularOrMissing(path)) return {};
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.read(limit + 1) : QByteArray{};
}

} // namespace

Settings::Settings(bool memoryOnly)
    : data_{{"version", 1}, {"general", defaults()}, {"devices", QJsonArray{}}}
{
    if (memoryOnly) return;
    path_ = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
            "/battery-monitor/settings.json";
    if (!local_files::regularOrMissing(path_)) {
        protected_ = true;
        qWarning() << "Unsafe settings path, using read-only defaults";
        return;
    }
    disk_ = readFile(path_);
    auto current = QJsonDocument::fromJson(disk_).object();
    if (current["version"].toDouble() > 1 || disk_.size() > limit ||
        (QFile::exists(path_) && !QFileInfo(path_).isReadable())) {
        protected_ = true;
        qWarning() << "Unsupported settings, using read-only defaults";
    } else if (valid(current))
        data_ = current;
    else {
        auto backup = QJsonDocument::fromJson(readFile(path_ + ".bak")).object();
        if (valid(backup)) data_ = backup;
        if (QFile::exists(path_) || valid(backup)) {
            qWarning() << "Recovering battery monitor preferences";
            commit(data_);
        }
    }
}

QString Settings::json() const
{
    return QString::fromUtf8(QJsonDocument(data_).toJson(QJsonDocument::Compact));
}

bool Settings::commit(const QJsonObject& next)
{
    if (protected_ || !valid(next)) return false;
    if (!path_.isEmpty()) {
        auto bytes = QJsonDocument(next).toJson(QJsonDocument::Compact);
        if (bytes.size() > limit || !local_files::regularOrMissing(path_) ||
            !local_files::regularOrMissing(path_ + ".lock") || !QDir().mkpath(QFileInfo(path_).absolutePath())) return false;
        QLockFile lock(path_ + ".lock");
        if (!lock.tryLock() || readFile(path_) != disk_) return false;
        if (valid(QJsonDocument::fromJson(disk_).object()) && !local_files::save(path_ + ".bak", disk_)) return false;
        if (!local_files::save(path_, bytes)) return false;
        disk_ = bytes;
    }
    data_ = next;
    return true;
}

QJsonObject Settings::device(const QString& id) const
{
    for (auto entry : data_["devices"].toArray())
        if (entry.toObject()["id"] == id) return entry.toObject();
    return preferences();
}

bool Settings::discover(const QVariantMap& devices)
{
    auto list = data_["devices"].toArray();
    QSet<QString> known;
    for (const auto& item : list) known.insert(item.toObject()["id"].toString());
    for (auto it = devices.begin(); it != devices.end(); ++it) {
        auto d = it.value().toMap();
        // A case may first appear with only a timestamped, cached level.
        // Store its selectable identity, never the reading itself.
        const bool current = d.value("Availability") == "current" && d.contains("Percent");
        const bool cachedPart = d.contains("ParentId") && d.contains("Component") &&
            d.value("Availability") == "stale" && d.contains("LastPercent") && d.contains("LastValidMs");
        if (!current && !cachedPart) continue;
        const auto parent = d.value("ParentId").toString();
        if (!parent.isEmpty() && parent == componentParent(it.key()) &&
            it.key() == parent + "/" + d.value("Component").toString() && !known.contains(parent)) {
            // A settings row only. Never publish a fabricated parent battery.
            auto group = preferences();
            group["id"] = parent;
            group["original"] = componentSetName(d.value("Name").toString()).left(128);
            group["kind"] = "earbuds";
            group["transport"] = d.value("Transport").toString();
            int pos = 0;
            while (pos < list.size() && componentParent(list.at(pos).toObject()["id"].toString()) != parent)
                ++pos;
            list.insert(pos, group);
            known.insert(parent);
        }
        if (known.contains(it.key())) continue;
        known.insert(it.key());
        auto entry = preferences();
        entry["id"] = it.key();
        entry["original"] = d["Name"].toString().left(128);
        entry["kind"] = d["Kind"].toString();
        entry["transport"] = d["Transport"].toString();
        list.append(entry);
    }
    if (list.size() == data_["devices"].toArray().size()) return false;
    auto next = data_;
    next["devices"] = list;
    return commit(next);
}

QString Settings::update(const QString& expected, const QString& id, const QString& patch)
{
    if (expected != json()) return "conflict";
    if (patch.size() > 4096 || id.size() > 256) return "invalid";
    auto changes = QJsonDocument::fromJson(patch.toUtf8()).object();
    if (changes.isEmpty()) return "invalid";
    auto next = data_;
    auto list = data_["devices"].toArray();
    int index = 0;
    while (index < list.size() && list.at(index).toObject()["id"] != id)
        ++index;
    if (!id.isEmpty() && index == list.size()) return "unknown";
    if (!id.isEmpty() && changes.contains("move")) {
        int delta = changes["move"].toInt();
        if (changes.size() != 1 || (delta != 1 && delta != -1)) return "invalid";
        int dest = index + delta;
        if (componentParent(id).isEmpty()) {
            while (dest >= 0 && dest < list.size() &&
                   !componentParent(list.at(dest).toObject()["id"].toString()).isEmpty())
                dest += delta;
        }
        if (dest < 0 || dest >= list.size()) return "invalid";
        list.insert(dest, list.takeAt(index));
    } else {
        auto target = id.isEmpty() ? general() : list.at(index).toObject();
        auto schema = id.isEmpty() ? defaults() : preferences();
        if (id == "usb:373b:12cc:0503:01") schema["keepLast"] = false;
        if (changes == QJsonObject{{"reset", true}}) changes = schema;
        for (auto it = changes.begin(); it != changes.end(); ++it) {
            if (!schema.contains(it.key())) return "invalid";
            target[it.key()] = it.value();
        }
        if (target.contains("keepLast") && target["keepLast"].isBool() && !target["keepLast"].toBool()) target.remove("keepLast");
        if (id.isEmpty())
            next["general"] = target;
        else
            list[index] = target;
    }
    next["devices"] = list;
    if (!valid(next)) return "invalid";
    if (next == data_) return "ok";
    return commit(next) ? "ok" : "storage";
}
