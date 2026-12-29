#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <algorithm>

// Interpret the map-manager replies from OSM Scout Server 3.1.7.
// Only data from the server is displayed; no access to its files.
namespace OfflineMapCatalog {
inline QJsonDocument document(const QString &text)
{
    if (text.size() > 2 * 1024 * 1024) return {};
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(text.toUtf8(), &error);
    return error.error == QJsonParseError::NoError ? doc : QJsonDocument();
}

inline bool validId(const QString &id)
{
    if (id.isEmpty() || id.size() > 256 || id.startsWith('/') || id.contains("..")) return false;
    for (const auto ch : id)
        if (ch.unicode() < 32 || ch.unicode() == 127) return false;
    return true;
}

inline bool item(const QJsonObject &obj, QVariantMap &row)
{
    const auto id = obj.value("id").toString();
    const auto name = obj.value("name").toString();
    if (!validId(id) || name.trimmed().isEmpty() || name.size() > 512) return false;
    row = {{"id", id}, {"name", name}};
    const auto size = obj.value("size").toString();
    if (!size.isEmpty() && size.size() <= 40) row.insert("size", size);
    return true;
}

inline bool tree(const QJsonObject &node, QVariantList &rows,
                 QStringList parents = {}, int depth = 0)
{
    if (depth > 16 || node.value("type").toString() != "dir" ||
            !node.value("children").isArray() || rows.size() > 15000) return false;
    for (const auto &value : node.value("children").toArray()) {
        if (!value.isObject()) return false;
        const auto child = value.toObject();
        const auto type = child.value("type").toString();
        if (type == "dir") {
            const auto name = child.value("name").toString();
            if (name.isEmpty() || name.size() > 512) return false;
            auto path = parents;
            path.append(name);
            if (!tree(child, rows, path, depth + 1)) return false;
        } else if (type == "non-dir") {
            QVariantMap row;
            if (!item(child, row) || rows.size() >= 15000) return false;
            auto path = parents;
            path.append(row.value("name").toString());
            row["name"] = path.join(" / ");
            rows.append(row);
        } else {
            return false;
        }
    }
    return true;
}

inline bool merge(const QString &available, const QString &requested,
                  const QString &provided, const QString &updates,
                  QVariantList &result)
{
    const auto a = document(available);
    const auto r = document(requested);
    const auto p = document(provided);
    const auto u = document(updates);
    if (!a.isObject() || !a.object().value("countries").isArray() ||
            !r.isObject() || !p.isObject() || !u.isArray()) return false;
    QVariantList subscribed, catalogue;
    if (!tree(r.object(), subscribed) || !tree(p.object(), catalogue)) return false;
    QMap<QString, QVariantMap> rows;
    for (const auto &v : catalogue) {
        auto row = v.toMap();
        row["provided"] = true;
        rows.insert(row.value("id").toString(), row);
    }
    for (const auto &v : subscribed) {
        auto row = v.toMap();
        const auto id = row.value("id").toString();
        row["provided"] = rows.value(id).value("provided", false);
        row["subscribed"] = true;
        rows.insert(id, row);
    }
    const auto installed = a.object().value("countries").toArray();
    if (installed.size() > 15000 || u.array().size() > 15000) return false;
    for (const auto &v : installed) {
        QVariantMap row;
        if (!v.isObject() || !item(v.toObject(), row)) return false;
        const auto id = row.value("id").toString();
        if (!rows.contains(id)) rows.insert(id, row);
        rows[id]["installed"] = true;
    }
    for (const auto &v : u.array()) {
        if (!v.isObject()) return false;
        const auto id = v.toObject().value("id").toString();
        if (!validId(id)) return false;
        if (rows.contains(id)) rows[id]["update"] = true;
    }
    QVariantList out;
    for (auto row : rows) {
        for (const auto &key : QStringList{"provided", "subscribed", "installed", "update"})
            if (!row.contains(key)) row.insert(key, false);
        out.append(row);
    }
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return QString::localeAwareCompare(a.toMap().value("name").toString(),
                                           b.toMap().value("name").toString()) < 0;
    });
    result = out;
    return true;
}
}
