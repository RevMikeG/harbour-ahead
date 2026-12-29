#pragma once

#include <QJsonArray>
#include <QStringList>
#include <QVector>

// One classifier for the local OpenMapTiles style and the MVT tap picker.
// Class values are sometimes broad (e.g. fuel includes charging_station).
// Specific groups must precede broader ones, and new types fall into Other.
namespace LocalPoiGroups {
struct Rule {
    QString id;
    QStringList types;
};

inline const QVector<Rule> &rules()
{
    static const QVector<Rule> value{
        {"charging", {"charging_station"}},
        {"fuel", {"fuel"}},
        {"parking", {"parking", "parking_entrance", "parking_space"}},
        {"health", {"hospital", "clinic", "doctors", "dentist", "pharmacy", "chemist",
                    "nursing_home", "healthcare", "optician"}},
        {"food", {"cafe", "restaurant", "fast_food", "food_court", "pub", "bar",
                  "beer", "biergarten", "ice_cream"}},
        {"groceries", {"grocery", "supermarket", "convenience", "greengrocer", "deli",
                       "delicatessen", "marketplace"}},
        {"shops", {"shop", "bakery", "butcher", "clothing_store", "clothes",
                   "alcohol_shop", "department_store", "mall", "hairdresser", "florist"}},
        {"transport", {"bus", "bus_stop", "bus_station", "railway", "station", "halt",
                       "tram_stop", "subway", "entrance", "subway_entrance",
                       "train_station_entrance", "ferry_terminal", "aerialway", "taxi"}},
        {"lodging", {"lodging", "hotel", "motel", "hostel", "guest_house", "bed_and_breakfast",
                     "campsite", "camp_site", "caravan_site", "chalet", "alpine_hut"}},
        {"tourism", {"attraction", "viewpoint", "museum", "art_gallery", "gallery",
                     "artwork", "castle", "ruins", "zoo", "theme_park", "information"}},
        {"worship", {"place_of_worship", "church", "mosque", "synagogue", "temple"}}
    };
    return value;
}

inline QStringList ids()
{
    QStringList result;
    for (const auto &rule : rules()) result.append(rule.id);
    result.append("other");
    return result;
}

inline QStringList canonical(const QStringList &disabled)
{
    QStringList result;
    for (const auto &id : ids())
        if (disabled.contains(id)) result.append(id);
    return result;
}

inline QString group(const QString &type, const QString &subtype)
{
    for (const auto &rule : rules())
        if (rule.types.contains(type) || rule.types.contains(subtype)) return rule.id;
    return QStringLiteral("other");
}

inline QJsonArray labels(const QStringList &values)
{
    QJsonArray result;
    for (const auto &value : values) result.append(value);
    return result;
}

inline QJsonArray matches(const QString &property, const QStringList &types)
{
    // 'match' accepts a string or an array of string labels, not a literal expression.
    return QJsonArray{"match", QJsonArray{"get", property}, labels(types), true, false};
}

inline QJsonArray classifier()
{
    QJsonArray result{"case"};
    for (const auto &rule : rules()) {
        result.append(QJsonArray{"any", matches("class", rule.types),
                                 matches("subclass", rule.types)});
        result.append(rule.id);
    }
    result.append(QStringLiteral("other"));
    return result;
}

inline QJsonArray filter(const QStringList &disabled)
{
    const auto valid = canonical(disabled);
    if (valid.isEmpty()) return {};
    return QJsonArray{"match", classifier(), labels(valid), false, true};
}
}
