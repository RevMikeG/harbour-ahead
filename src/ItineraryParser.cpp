#include "ItineraryParser.h"

#include <QMap>
#include <QCoreApplication>
#include <QVector>
#include <QDebug>
#include "FlexiblePolyline.h"
#include "NavGeo.h"
#include <cmath>

#include <QDateTime>
#include <QTimeZone>
#include <QGeoCoordinate>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

namespace {

QVariantList decodeCoords(const QString &polyline)
{
    QVariantList out;
    const auto pts = FlexiblePolyline::decode(polyline);
    out.reserve(pts.size());
    for (const auto &p : pts)
        out.append(QVariant::fromValue(QGeoCoordinate(p.lat, p.lng)));
    return out;
}

qint64 secondsBetween(const QString &a, const QString &b)
{
    const QDateTime da = QDateTime::fromString(a, Qt::ISODate);
    const QDateTime db = QDateTime::fromString(b, Qt::ISODate);
    if (!da.isValid() || !db.isValid())
        return -1;
    return da.secsTo(db);
}

QVariantMap parseStop(const QJsonObject &ev)
{
    QVariantMap m;
    const QJsonObject place = ev.value(QStringLiteral("place")).toObject();
    const QJsonObject loc = place.value(QStringLiteral("location")).toObject();
    const QString time = ev.value(QStringLiteral("time")).toString();
    const QDateTime dt = QDateTime::fromString(time, Qt::ISODate);
    const qint64 timeMs = dt.isValid() ? dt.toMSecsSinceEpoch() : -1;
    m[QStringLiteral("name")] = place.value(QStringLiteral("name")).toString();
    m[QStringLiteral("time")] = time;
    m[QStringLiteral("timeText")] = ItineraryParser::timeText(time);
    m[QStringLiteral("delay")] = ev.contains(QStringLiteral("delay")) ? ev.value(QStringLiteral("delay")).toInt() : -1;
    // Epoch milliseconds, parsed once here so navigation doesn't re-parse ISO
    // strings every tick. HERE's `time` is taken to already be the expected
    // (real-time) time, with `delay` only saying how far that is from the
    // schedule — so expectedMs == timeMs. Still to be confirmed against a live
    // response; if `time` turns out to be the scheduled time instead, this is
    // the one line to change (add the delay).
    m[QStringLiteral("timeMs")] = timeMs;
    m[QStringLiteral("expectedMs")] = timeMs;
    m[QStringLiteral("status")] = ev.value(QStringLiteral("status")).toString();
    m[QStringLiteral("platform")] = place.value(QStringLiteral("platform")).toString();
    m[QStringLiteral("lat")] = loc.value(QStringLiteral("lat")).toDouble();
    m[QStringLiteral("lng")] = loc.value(QStringLiteral("lng")).toDouble();
    return m;
}

// baseOffset shifts each action's `offset` from being an index into the section's
// own polyline to an index into some larger, already-flattened coordinate list
// (parseRoutes uses this to make route-level actions index route-level coordinates;
// transit leg actions are left leg-local, baseOffset = 0, since Navigator walks
// transit legs one at a time).
QVariantList parseActions(const QJsonArray &arr, int baseOffset = 0)
{
    QVariantList out;
    for (const auto &v : arr) {
        const QJsonObject a = v.toObject();
        QVariantMap m;
        m[QStringLiteral("action")] = a.value(QStringLiteral("action")).toString();
        m[QStringLiteral("direction")] = a.value(QStringLiteral("direction")).toString();
        m[QStringLiteral("severity")] = a.value(QStringLiteral("severity")).toString();
        m[QStringLiteral("instruction")] = a.value(QStringLiteral("instruction")).toString();
        m[QStringLiteral("length")] = a.value(QStringLiteral("length")).toInt();
        m[QStringLiteral("duration")] = a.value(QStringLiteral("duration")).toInt();
        m[QStringLiteral("exit")] = a.value(QStringLiteral("exit")).toInt();
        m[QStringLiteral("offset")] = baseOffset + a.value(QStringLiteral("offset")).toInt();
        out.append(m);
    }
    return out;
}


// Enrich existing navigation actions without changing their timing or order.
QStringList guidanceValues(const QJsonArray &values)
{
    QStringList out;
    for (const auto &v : values) {
        const QString value = v.toObject().value(QStringLiteral("value")).toString();
        if (!value.isEmpty() && !out.contains(value)) out.append(value);
    }
    return out;
}

QVariantMap junctionGuidance(const QJsonObject &a)
{
    QVariantMap g;
    const auto current = a.value(QStringLiteral("currentRoad")).toObject();
    const auto next = a.value(QStringLiteral("nextRoad")).toObject();
    QStringList names, refs;
    for (const auto &v : a.value(QStringLiteral("signpost")).toObject().value(QStringLiteral("labels")).toArray()) {
        const auto label = v.toObject();
        const QString name = label.value(QStringLiteral("name")).toObject().value(QStringLiteral("value")).toString();
        const QString ref = label.value(QStringLiteral("routeNumber")).toObject().value(QStringLiteral("value")).toString();
        if (!name.isEmpty() && !names.contains(name)) names.append(name);
        if (!ref.isEmpty() && !refs.contains(ref)) refs.append(ref);
    }
    g[QStringLiteral("destinations")] = names.join(QStringLiteral(" · "));
    g[QStringLiteral("ref")] = guidanceValues(next.value(QStringLiteral("number")).toArray()).join(QStringLiteral(" / "));
    if (g.value(QStringLiteral("ref")).toString().isEmpty())
        g[QStringLiteral("ref")] = refs.join(QStringLiteral(" / "));
    g[QStringLiteral("exitNo")] = guidanceValues(a.value(QStringLiteral("exitSign")).toObject().value(QStringLiteral("number")).toArray()).join(QStringLiteral(" / "));
    g[QStringLiteral("highway")] = current.value(QStringLiteral("type")).toString() == QLatin1String("highway")
            || next.value(QStringLiteral("type")).toString() == QLatin1String("highway");
    g[QStringLiteral("currentRoadName")] = guidanceValues(current.value(QStringLiteral("name")).toArray()).join(QStringLiteral(" / "));
    g[QStringLiteral("currentRoadRef")] = guidanceValues(current.value(QStringLiteral("number")).toArray()).join(QStringLiteral(" / "));
    g[QStringLiteral("roadName")] = guidanceValues(next.value(QStringLiteral("name")).toArray()).join(QStringLiteral(" / "));
    if (a.value(QStringLiteral("action")).toString() == QLatin1String("roundaboutExit"))
        g[QStringLiteral("roundaboutExit")] = a.value(QStringLiteral("exit")).toInt();
    for (const QString &key : {QStringLiteral("turnAngle"), QStringLiteral("roundaboutAngle")})
        if (a.value(key).isDouble()) g[key] = a.value(key).toDouble();
    return g;
}

// Signed bearing change in degrees: clockwise positive, anticlockwise negative.
double signedBearingChange(double from, double to)
{
    double a = std::fmod(to - from + 540.0, 360.0) - 180.0;
    return a;
}

// A schematic of the chosen path only. Do not infer the locations of other exits.
QVariantMap roundaboutGeometry(const QVariantList &coords, int entry, int exit)
{
    QVariantMap result;
    if (entry < 1 || exit <= entry || exit >= coords.size() - 1) return result;
    const auto at = [&coords](int i) { return coords.at(i).value<QGeoCoordinate>(); };
    const auto bearing = [&at](int i, int j) {
        const auto a = at(i), b = at(j);
        return NavGeo::bearingDegrees(a.latitude(), a.longitude(), b.latitude(), b.longitude());
    };
    for (int i = entry - 1; i <= exit + 1; ++i)
        if (!at(i).isValid()) return result;
    const auto distance = [&at](int i, int j) { return at(i).distanceTo(at(j)); };
    int before = entry - 1, after = exit + 1;
    while (before > 0 && distance(before, entry) < 8) --before;
    while (after + 1 < coords.size() && distance(exit, after) < 8) ++after;
    if (distance(before, entry) < 3 || distance(exit, after) < 3) return result;
    double sweep = 0, previous = 0;
    int segments = 0;
    for (int i = entry; i < exit; ++i) {
        if (distance(i, i + 1) < 1) continue;
        const double b = bearing(i, i + 1);
        if (segments) sweep += signedBearingChange(previous, b);
        previous = b;
        ++segments;
    }
    if (segments < 2 || std::abs(sweep) < 15 || std::abs(sweep) > 360) return result;
    result[QStringLiteral("roundaboutClockwise")] = sweep > 0;
    result[QStringLiteral("roundaboutExitBearing")] = signedBearingChange(bearing(before, entry), bearing(exit, after));
    return result;
}

// Expand basic continue actions containing detailed roundabouts. Use only
// explicit HERE entry/exit pairs and preserve the basic action's total timing.
void expandRoundabouts(QVariantList &actions, const QJsonArray &rich, const QVariantList &coords)
{
    if (actions.size()<2 || rich.isEmpty() || coords.size()<2) return;
    QVector<double> distance(coords.size(),0);
    for(int i=1;i<coords.size();++i) {
        const auto a=coords[i-1].value<QGeoCoordinate>(), b=coords[i].value<QGeoCoordinate>();
        if (!a.isValid() || !b.isValid()) return;
        distance[i]=distance[i-1]+a.distanceTo(b);
    }
    QVariantList expanded;
    for(int i=0;i<actions.size();++i) {
        const auto basic=actions[i].toMap();
        const auto kind=basic.value("action").toString();
        const int start=basic.value("offset").toInt();
        const int end=i+1<actions.size()?actions[i+1].toMap().value("offset").toInt():-1;
        if ((kind!=QLatin1String("continue") && kind!=QLatin1String("straight")) ||
            start<0 || end<=start || end>=coords.size() || distance[end]<=distance[start]) {
            expanded.append(basic); continue;
        }
        QVariantList replacements;
        bool valid=true;
        int lastExit=start-1;
        for(int j=0;j<rich.size();++j) {
            const auto entry=rich[j].toObject();
            const int offset=entry.value("offset").toInt(-1);
            if (offset<start || offset>=end) continue;
            const auto action=entry.value("action").toString();
            if(action==QLatin1String("roundaboutExit") || action==QLatin1String("roundaboutPass")) {valid=false;break;}
            if(action!=QLatin1String("roundaboutEnter")) continue;
            int k=j+1;
            while(k<rich.size() && rich[k].toObject().value("action").toString()==QLatin1String("roundaboutPass")) ++k;
            if(k>=rich.size()) {valid=false;break;}
            const auto exit=rich[k].toObject();
            const int exitOffset=exit.value("offset").toInt(-1);
            const int number=exit.value("exit").toInt();
            if(exit.value("action").toString()!=QLatin1String("roundaboutExit") ||
                offset<=lastExit || exitOffset<offset || exitOffset>=end || number<1 || number>30) {
                valid=false;break;
            }
            auto g=junctionGuidance(exit);
            const auto shape=roundaboutGeometry(coords,offset,exitOffset);
            for(auto it=shape.constBegin();it!=shape.constEnd();++it) g[it.key()]=it.value();
            const auto angle=exit.value("roundaboutAngle");
            if(angle.isDouble() && std::isfinite(angle.toDouble()) &&
               std::abs(angle.toDouble())>0 && std::abs(angle.toDouble())<=360) {
                const double a=angle.toDouble();
                g["roundaboutClockwise"]=a<0;
                g["roundaboutExitBearing"]=a<0?-180.0-a:180.0-a;
            }
            QVariantMap step{{"action","roundaboutExit"},{"offset",offset},{"exit",number},
                {"instruction",QCoreApplication::translate("ItineraryParser","At the roundabout, take exit %1").arg(number)},
                {"direction",exit.value("direction").toString()},{"junctionGuidance",g}};
            replacements.append(step);
            lastExit=exitOffset;
            j=k;
        }
        // When the English grouped instruction explicitly states a count,
        // do not replace it with a partial set of roundabouts.
        const auto count=QRegularExpression(QStringLiteral("\\b(?:pass|cross)\\s+(\\d+)\\s+roundabouts?\\b"),
            QRegularExpression::CaseInsensitiveOption).match(basic.value("instruction").toString());
        if(count.hasMatch() && count.captured(1).toInt()!=replacements.size()) valid=false;
        if(!valid || replacements.isEmpty()) {expanded.append(basic);continue;}
        if(replacements.first().toMap().value("offset").toInt()>start) {
            auto prefix=basic;
            prefix["instruction"]=QCoreApplication::translate("ItineraryParser","Continue");
            replacements.prepend(prefix);
        }
        const int duration=qMax(0,basic.value("duration").toInt());
        const int length=qMax(0,basic.value("length").toInt());
        int usedDuration=0,usedLength=0;
        for(int j=0;j<replacements.size();++j) {
            auto step=replacements[j].toMap();
            const int next=j+1<replacements.size()?replacements[j+1].toMap().value("offset").toInt():end;
            const double fraction=(distance[next]-distance[start])/(distance[end]-distance[start]);
            const int allocatedDuration=j+1==replacements.size()?duration:qRound(duration*fraction);
            const int allocatedLength=j+1==replacements.size()?length:qRound(length*fraction);
            step["duration"]=allocatedDuration-usedDuration;
            step["length"]=allocatedLength-usedLength;
            usedDuration=allocatedDuration;usedLength=allocatedLength;
            expanded.append(step);
        }
        qInfo("HERE roundabout expansion: %d individual instructions",replacements.size());
    }
    actions=expanded;
}

void enrichActions(QVariantList &actions, const QJsonArray &rich, int baseOffset, const QVariantList &coords)
{
    for (int i = 0; i < actions.size(); ++i) {
        QVariantMap action = actions.at(i).toMap();
        const int offset = action.value(QStringLiteral("offset")).toInt() - baseOffset;
        const QString kind = action.value(QStringLiteral("action")).toString();
        for (int j = 0; j < rich.size(); ++j) {
            const auto a = rich.at(j).toObject();
            if (!a.value(QStringLiteral("offset")).isDouble()
                || a.value(QStringLiteral("offset")).toInt() != offset
                || a.value(QStringLiteral("action")).toString() != kind) continue;
            QVariantMap g = junctionGuidance(a);
            // Detailed actions may provide a direction missing in basic actions.
            if (action.value(QStringLiteral("direction")).toString().isEmpty()) {
                const QString direction = a.value(QStringLiteral("direction")).toString();
                if (direction == QLatin1String("left") || direction == QLatin1String("right")
                    || direction == QLatin1String("slightLeft") || direction == QLatin1String("slightRight")
                    || direction == QLatin1String("sharpLeft") || direction == QLatin1String("sharpRight"))
                    action[QStringLiteral("direction")] = direction;
            }
            if (kind == QLatin1String("roundaboutEnter")) {
                // Roundabout pass actions can occur between entry and exit.
                int exitIndex = j + 1;
                while (exitIndex < rich.size() &&
                       rich.at(exitIndex).toObject().value(QStringLiteral("action")).toString() == QLatin1String("roundaboutPass"))
                    ++exitIndex;
                if (exitIndex < rich.size()) {
                    const auto exit = rich.at(exitIndex).toObject();
                    if (exit.value(QStringLiteral("action")).toString() == QLatin1String("roundaboutExit")) {
                        const auto eg = junctionGuidance(exit);
                        const auto geometry = roundaboutGeometry(coords, offset, exit.value(QStringLiteral("offset")).toInt(-1));
                        for (auto it = geometry.constBegin(); it != geometry.constEnd(); ++it) g[it.key()] = it.value();
                        for (const QString &key : {QStringLiteral("roundaboutExit"), QStringLiteral("roundaboutAngle")})
                            if (eg.contains(key)) g[key] = eg.value(key);
                    }
                }
            }
            action[QStringLiteral("junctionGuidance")] = g;
            break;
        }
        if (kind == QLatin1String("roundaboutEnter") || kind == QLatin1String("roundaboutExit")) {
            QVariantMap g = action.value(QStringLiteral("junctionGuidance")).toMap();
            // HERE basic actions can represent the entire roundabout as an
            // exit at the ENTRY offset. Pair it with the detailed entry/exit.
            if (kind == QLatin1String("roundaboutExit")) {
                const int ownNumber = action.value(QStringLiteral("exit")).toInt();
                const int boundary = i + 1 < actions.size()
                        ? actions.at(i + 1).toMap().value(QStringLiteral("offset")).toInt() - baseOffset
                        : coords.size();
                for (int j = 0; j + 1 < rich.size(); ++j) {
                    const auto entry = rich.at(j).toObject();
                    if (entry.value(QStringLiteral("action")).toString() != QLatin1String("roundaboutEnter")
                            || entry.value(QStringLiteral("offset")).toInt(-1) != offset) continue;
                    int k = j + 1;
                    while (k < rich.size() && rich.at(k).toObject().value(QStringLiteral("action")).toString() == QLatin1String("roundaboutPass")) ++k;
                    if (k >= rich.size()) break;
                    const auto exit = rich.at(k).toObject();
                    const int end = exit.value(QStringLiteral("offset")).toInt(-1);
                    const int number = exit.value(QStringLiteral("exit")).toInt();
                    if (exit.value(QStringLiteral("action")).toString() != QLatin1String("roundaboutExit")
                            || end <= offset || end >= boundary
                            || (ownNumber > 0 && number > 0 && ownNumber != number)) break;
                    const auto eg = junctionGuidance(exit);
                    for (auto it = eg.constBegin(); it != eg.constEnd(); ++it) g[it.key()] = it.value();
                    const auto geometry = roundaboutGeometry(coords, offset, end);
                    for (auto it = geometry.constBegin(); it != geometry.constEnd(); ++it) g[it.key()] = it.value();
                    // HERE's signed roundabout angle measures the schematic
                    // arc, not a signed vehicle heading change. Negative is
                    // left-hand traffic (clockwise circulation).
                    const auto angleValue = exit.value(QStringLiteral("roundaboutAngle"));
                    if (angleValue.isDouble()) {
                        const double angle = angleValue.toDouble();
                        if (std::isfinite(angle) && std::abs(angle) > 0 && std::abs(angle) <= 360) {
                            g[QStringLiteral("roundaboutClockwise")] = angle < 0;
                            g[QStringLiteral("roundaboutExitBearing")] = angle < 0 ? -180.0 - angle : 180.0 - angle;
                        }
                    }
                    break;
                }
            }
            const int ownExit = action.value(QStringLiteral("exit")).toInt();
            if (ownExit > 0 && g.value(QStringLiteral("roundaboutExit")).toInt() <= 0)
                g[QStringLiteral("roundaboutExit")] = ownExit;
            if (kind == QLatin1String("roundaboutEnter")) {
                // Basic actions and guidance-oriented actions are not always
                // one-to-one. Pair a basic entry with its next basic exit,
                // without requiring a matching detailed entry.
                for (int k = i + 1; k < actions.size(); ++k) {
                    const auto next = actions.at(k).toMap();
                    const auto nextKind = next.value(QStringLiteral("action")).toString();
                    if (nextKind == QLatin1String("roundaboutPass")) continue;
                    if (nextKind != QLatin1String("roundaboutExit")) break;
                    const int exitOffset = next.value(QStringLiteral("offset")).toInt() - baseOffset;
                    const int number = next.value(QStringLiteral("exit")).toInt();
                    if (number > 0 && g.value(QStringLiteral("roundaboutExit")).toInt() <= 0)
                        g[QStringLiteral("roundaboutExit")] = number;
                    const auto geometry = roundaboutGeometry(coords, offset, exitOffset);
                    for (auto it = geometry.constBegin(); it != geometry.constEnd(); ++it) g[it.key()] = it.value();
                    break;
                }
                // If the detailed action sequence contains a distinct entry
                // and exit, use it even when basic and detailed offsets differ.
                const int boundary = i + 1 < actions.size()
                    ? actions.at(i + 1).toMap().value(QStringLiteral("offset")).toInt() - baseOffset
                    : coords.size();
                for (int j = 0; j + 1 < rich.size(); ++j) {
                    const auto entry = rich.at(j).toObject();
                    const int entryOffset = entry.value(QStringLiteral("offset")).toInt(-1);
                    if (entry.value(QStringLiteral("action")).toString() != QLatin1String("roundaboutEnter")
                        || entryOffset < offset || entryOffset > boundary) continue;
                    int k = j + 1;
                    while (k < rich.size() && rich.at(k).toObject().value(QStringLiteral("action")).toString() == QLatin1String("roundaboutPass")) ++k;
                    if (k >= rich.size()) break;
                    const auto exit = rich.at(k).toObject();
                    if (exit.value(QStringLiteral("action")).toString() != QLatin1String("roundaboutExit")) break;
                    const int number = exit.value(QStringLiteral("exit")).toInt();
                    if (number > 0) g[QStringLiteral("roundaboutExit")] = number;
                    const auto geometry = roundaboutGeometry(coords, entryOffset, exit.value(QStringLiteral("offset")).toInt(-1));
                    for (auto it = geometry.constBegin(); it != geometry.constEnd(); ++it) g[it.key()] = it.value();
                    break;
                }
            }
            // Older/basic responses may expose the exit number only in
            // English instructions. Restrict this fallback to explicit ordinals.
            if (g.value(QStringLiteral("roundaboutExit")).toInt() <= 0) {
                const auto match = QRegularExpression(QStringLiteral("\\b(\\d+)(?:st|nd|rd|th)\\s+exit\\b|\\bexit\\s+(\\d+)\\b"),
                    QRegularExpression::CaseInsensitiveOption).match(action.value(QStringLiteral("instruction")).toString());
                if (match.hasMatch()) {
                    const int number = (match.captured(1).isEmpty() ? match.captured(2) : match.captured(1)).toInt();
                    if (number > 0 && number <= 30) g[QStringLiteral("roundaboutExit")] = number;
                }
            }
            action[QStringLiteral("junctionGuidance")] = g;
        }
        actions[i] = action;
    }
    // Preserve the same confirmed exit number and circulation on the paired
    // exit action. Do not reuse the entry-relative exit bearing at the exit.
    for (int i = 0; i < actions.size(); ++i) {
        const auto entry = actions.at(i).toMap();
        if (entry.value(QStringLiteral("action")).toString() != QLatin1String("roundaboutEnter")) continue;
        const auto eg = entry.value(QStringLiteral("junctionGuidance")).toMap();
        for (int j = i + 1; j < actions.size(); ++j) {
            auto exit = actions.at(j).toMap();
            const auto kind = exit.value(QStringLiteral("action")).toString();
            if (kind == QLatin1String("roundaboutPass")) continue;
            if (kind != QLatin1String("roundaboutExit")) break;
            auto g = exit.value(QStringLiteral("junctionGuidance")).toMap();
            if (g.value(QStringLiteral("roundaboutExit")).toInt() <= 0
                    && eg.value(QStringLiteral("roundaboutExit")).toInt() > 0)
                g[QStringLiteral("roundaboutExit")] = eg.value(QStringLiteral("roundaboutExit"));
            if (!g.contains(QStringLiteral("roundaboutClockwise")) && eg.contains(QStringLiteral("roundaboutClockwise")))
                g[QStringLiteral("roundaboutClockwise")] = eg.value(QStringLiteral("roundaboutClockwise"));
            exit[QStringLiteral("junctionGuidance")] = g;
            actions[j] = exit;
            break;
        }
    }
}

// Google-style encoded polyline with 6 decimal places (Valhalla's shape format).
QVariantList decodePolyline6(const QString &enc)
{
    QVariantList out;
    int index = 0, lat = 0, lng = 0;
    const int n = enc.size();
    auto next = [&](int &acc) {
        int shift = 0, result = 0, b;
        do {
            if (index >= n)
                return false;
            b = enc.at(index++).unicode() - 63;
            result |= (b & 0x1f) << shift;
            shift += 5;
        } while (b >= 0x20);
        acc += (result & 1) ? ~(result >> 1) : (result >> 1);
        return true;
    };
    while (index < n) {
        if (!next(lat) || !next(lng))
            break;
        out.append(QVariant::fromValue(QGeoCoordinate(lat / 1e6, lng / 1e6)));
    }
    return out;
}

// Valhalla maneuver type -> HERE-style action/direction, which the UI icons use.
void valhallaAction(int type, QString &action, QString &direction)
{
    direction.clear();
    switch (type) {
    case 1: case 2: case 3: action = QStringLiteral("depart"); break;
    case 4: case 5: case 6: action = QStringLiteral("arrive"); break;
    case 9: action = QStringLiteral("turn"); direction = QStringLiteral("slightRight"); break;
    case 10: action = QStringLiteral("turn"); direction = QStringLiteral("right"); break;
    case 11: action = QStringLiteral("turn"); direction = QStringLiteral("sharpRight"); break;
    case 12: case 13: action = QStringLiteral("uTurn"); break;
    case 14: action = QStringLiteral("turn"); direction = QStringLiteral("sharpLeft"); break;
    case 15: action = QStringLiteral("turn"); direction = QStringLiteral("left"); break;
    case 16: action = QStringLiteral("turn"); direction = QStringLiteral("slightLeft"); break;
    case 17: case 18: case 19: action = QStringLiteral("rampProceed"); break;
    case 20: action = QStringLiteral("exit"); direction = QStringLiteral("right"); break;
    case 21: action = QStringLiteral("exit"); direction = QStringLiteral("left"); break;
    case 23: action = QStringLiteral("fork"); direction = QStringLiteral("right"); break;
    case 24: action = QStringLiteral("fork"); direction = QStringLiteral("left"); break;
    case 26: action = QStringLiteral("roundaboutEnter"); break;
    case 27: action = QStringLiteral("roundaboutExit"); break;
    default: action = QStringLiteral("continue"); break;
    }
}

}

QVariantList ItineraryParser::parseValhalla(const QJsonObject &root, const QString &mode)
{
    const QJsonObject trip = root.value(QStringLiteral("trip")).toObject();
    const QJsonArray legsJson = trip.value(QStringLiteral("legs")).toArray();
    if (trip.value(QStringLiteral("status")).toInt(-1) != 0 || legsJson.isEmpty())
        return QVariantList();

    QVariantList coords, actions;
    int pointOffset = 0;
    for (const auto &lv : legsJson) {
        const QJsonObject lj = lv.toObject();
        QVariantList c = decodePolyline6(lj.value(QStringLiteral("shape")).toString());
        // Consecutive legs share their joint point: keep it once.
        const int skip = coords.isEmpty() ? 0 : 1;
        if (skip && !c.isEmpty())
            c.removeFirst();
        for (const auto &mv : lj.value(QStringLiteral("maneuvers")).toArray()) {
            const QJsonObject m = mv.toObject();
            QVariantMap a;
            QString action, direction;
            valhallaAction(m.value(QStringLiteral("type")).toInt(), action, direction);
            a[QStringLiteral("action")] = action;
            a[QStringLiteral("direction")] = direction;
            a[QStringLiteral("instruction")] = m.value(QStringLiteral("instruction")).toString();
            a[QStringLiteral("length")] = int(m.value(QStringLiteral("length")).toDouble() * 1000.0 + 0.5);
            a[QStringLiteral("duration")] = int(m.value(QStringLiteral("time")).toDouble() + 0.5);
            const int begin = qMax(0, m.value(QStringLiteral("begin_shape_index")).toInt() - skip);
            a[QStringLiteral("offset")] = pointOffset + begin;
            actions.append(a);
        }
        coords.append(c);
        pointOffset += c.size();
    }

    const QJsonObject sum = trip.value(QStringLiteral("summary")).toObject();
    const int duration = int(sum.value(QStringLiteral("time")).toDouble() + 0.5);
    const int length = int(sum.value(QStringLiteral("length")).toDouble() * 1000.0 + 0.5);
    const QDateTime depart = QDateTime::currentDateTime();
    const QString dep = depart.toString(Qt::ISODate);
    const QString arr = depart.addSecs(duration).toString(Qt::ISODate);

    QVariantMap leg;
    leg[QStringLiteral("type")] = mode;
    leg[QStringLiteral("duration")] = duration;
    leg[QStringLiteral("length")] = length;
    leg[QStringLiteral("coordinates")] = coords;
    leg[QStringLiteral("actions")] = actions;

    QVariantMap attribution;
    attribution[QStringLiteral("text")] = QStringLiteral("Routing: Valhalla (FOSSGIS) · Map data © OpenStreetMap contributors");

    QVariantMap it;
    it[QStringLiteral("mode")] = mode;
    it[QStringLiteral("duration")] = duration;
    it[QStringLiteral("baseDuration")] = duration;
    it[QStringLiteral("trafficDelay")] = 0;
    it[QStringLiteral("length")] = length;
    it[QStringLiteral("departureTime")] = dep;
    it[QStringLiteral("arrivalTime")] = arr;
    it[QStringLiteral("departureText")] = timeText(dep);
    it[QStringLiteral("arrivalText")] = timeText(arr);
    it[QStringLiteral("transfers")] = 0;
    it[QStringLiteral("walkDuration")] = 0;
    it[QStringLiteral("coordinates")] = coords;
    it[QStringLiteral("legs")] = QVariantList{leg};
    it[QStringLiteral("actions")] = actions;
    it[QStringLiteral("attributions")] = QVariantList{attribution};
    return QVariantList{it};
}

namespace {

QGeoCoordinate valhallaCoordinate(const QJsonValue &value)
{
    const auto point = value.toArray();
    if (point.size() != 2 || !point.at(0).isDouble() || !point.at(1).isDouble())
        return {};
    return QGeoCoordinate(point.at(1).toDouble(), point.at(0).toDouble());
}

QString valhallaLaneDirection(const QString &value, const QString &side)
{
    static const QMap<QString, QString> directions{
        {"left", "LEFT"}, {"right", "RIGHT"}, {"straight", "STRAIGHT"},
        {"slight left", "SLIGHT_LEFT"}, {"slight right", "SLIGHT_RIGHT"},
        {"sharp left", "SHARP_LEFT"}, {"sharp right", "SHARP_RIGHT"}
    };
    if (value == QLatin1String("uturn")) {
        if (side == QLatin1String("left")) return QStringLiteral("UTURN_RIGHT");
        if (side == QLatin1String("right")) return QStringLiteral("UTURN_LEFT");
        return {};
    }
    return directions.value(value);
}

QJsonObject valhallaManeuverIntersection(const QJsonObject &step, const QGeoCoordinate &anchor)
{
    // Valhalla emits lanes on the incoming edge at an intersection.
    // Only consume the first intersection at this maneuver's exact anchor;
    // later intersections in the same step may belong to different junctions.
    const auto intersections = step.value("intersections").toArray();
    if (intersections.isEmpty()) return {};
    const auto intersection = intersections.first().toObject();
    const auto location = valhallaCoordinate(intersection.value("location"));
    if (!location.isValid() || location.distanceTo(anchor) > 1.0) return {};
    return intersection;
}

QVariantList valhallaLanes(const QJsonObject &step, const QGeoCoordinate &anchor)
{
    const auto intersection = valhallaManeuverIntersection(step, anchor);
    const auto lanes = intersection.value("lanes").toArray();
    if (lanes.isEmpty() || lanes.size() > 8) return {};
    const auto side = step.value("driving_side").toString();
    QVariantList result;
    bool anyActive = false;
    for (const auto &entry : lanes) {
        const auto lane = entry.toObject();
        if (!lane.value("active").isBool() || !lane.value("valid").isBool()) return {};
        QVariantList directions;
        for (const auto &indication : lane.value("indications").toArray()) {
            const auto direction = valhallaLaneDirection(indication.toString(), side);
            if (direction.isEmpty()) return {};
            if (!directions.contains(direction)) directions.append(direction);
        }
        if (directions.isEmpty()) return {};
        QString follow, compatible;
        const auto indicated = valhallaLaneDirection(lane.value("valid_indication").toString(), side);
        const bool validDirection = !indicated.isEmpty() && directions.contains(indicated);
        if (lane.value("active").toBool()) {
            if (!lane.value("valid").toBool() || !validDirection) return {};
            follow = indicated;
            anyActive = true;
        } else if (lane.value("valid").toBool() && validDirection) {
            compatible = indicated;
        }
        QVariantMap resultLane{{"directions", directions}, {"follow", follow}};
        if (!compatible.isEmpty()) resultLane["validDirection"] = compatible;
        result.append(resultLane);
    }
    return anyActive ? result : QVariantList();
}

QString valhallaStepAction(const QString &type, const QString &modifier, QString &direction)
{
    static const QMap<QString, QString> modifiers{
        {"left", "left"}, {"right", "right"}, {"slight left", "slightLeft"},
        {"slight right", "slightRight"}, {"sharp left", "sharpLeft"}, {"sharp right", "sharpRight"}
    };
    direction = modifiers.value(modifier);
    if (type == QLatin1String("depart") || type == QLatin1String("arrive")) return type;
    if (type == QLatin1String("roundabout") || type == QLatin1String("rotary") ||
        type == QLatin1String("roundabout turn")) return QStringLiteral("roundaboutEnter");
    if (type == QLatin1String("exit roundabout") || type == QLatin1String("exit rotary"))
        return QStringLiteral("roundaboutExit");
    if (modifier == QLatin1String("uturn")) return QStringLiteral("uTurn");
    if (type == QLatin1String("off ramp")) return QStringLiteral("exit");
    if (type == QLatin1String("on ramp")) return QStringLiteral("rampProceed");
    if (type == QLatin1String("fork")) return QStringLiteral("fork");
    if (!direction.isEmpty()) return QStringLiteral("turn");
    return QStringLiteral("continue");
}

bool valhallaMetric(const QJsonValue &value, double maximum, int &result)
{
    const double number = value.toDouble(-1);
    if (!value.isDouble() || !std::isfinite(number) || number < 0 || number > maximum) return false;
    result = qRound(number);
    return true;
}

} // namespace

QVariantList ItineraryParser::parseValhallaDriving(const QJsonObject &root)
{
    if (root.value("code").toString() != QLatin1String("Ok")) return {};
    QVariantList output;
    const auto routes = root.value("routes").toArray();
    if (routes.isEmpty() || routes.size() > 3) return {};
    for (const auto &value : routes) {
        const auto route = value.toObject();
        int duration = 0, length = 0;
        if (!valhallaMetric(route.value("duration"), 86400 * 30, duration) ||
            !valhallaMetric(route.value("distance"), 40000000, length) ||
            duration <= 0 || length <= 0) continue;
        const auto legs = route.value("legs").toArray();
        if (legs.isEmpty() || legs.size() > 6) continue;
        QVariantList coordinates, actions, laneSections, stopOffsets;
        bool valid = true;
        for (int li = 0; valid && li < legs.size(); ++li) {
            const auto steps = legs.at(li).toObject().value("steps").toArray();
            if (steps.size() < 2) { valid = false; break; }
            for (int si = 0; valid && si < steps.size(); ++si) {
                const auto step = steps.at(si).toObject();
                const auto maneuver = step.value("maneuver").toObject();
                const auto type = maneuver.value("type").toString();
                const auto modifier = maneuver.value("modifier").toString();
                const auto instruction = maneuver.value("instruction").toString().trimmed();
                const auto anchor = valhallaCoordinate(maneuver.value("location"));
                const auto geometry = step.value("geometry").toObject();
                const auto points = geometry.value("coordinates").toArray();
                int seconds = 0, meters = 0;
                if (type.isEmpty() || instruction.isEmpty() || !anchor.isValid() ||
                    (si == 0) != (type == QLatin1String("depart")) ||
                    (si == steps.size() - 1) != (type == QLatin1String("arrive")) ||
                    geometry.value("type").toString() != QLatin1String("LineString") ||
                    points.isEmpty() ||
                    !valhallaMetric(step.value("duration"), 86400 * 30, seconds) ||
                    !valhallaMetric(step.value("distance"), 40000000, meters)) {
                    valid = false; break;
                }
                const auto first = valhallaCoordinate(points.first());
                if (!first.isValid() || first.distanceTo(anchor) > 1.0 ||
                    (!coordinates.isEmpty() &&
                     coordinates.last().value<QGeoCoordinate>().distanceTo(first) > 1.0)) {
                    valid = false; break;
                }
                const int offset = coordinates.isEmpty() ? 0 : coordinates.size() - 1;
                const int skip = coordinates.isEmpty() ? 0 : 1;
                for (int pi = skip; pi < points.size(); ++pi) {
                    const auto coordinate = valhallaCoordinate(points.at(pi));
                    if (!coordinate.isValid()) { valid = false; break; }
                    if (coordinates.isEmpty() || coordinates.last().value<QGeoCoordinate>() != coordinate)
                        coordinates.append(QVariant::fromValue(coordinate));
                }
                if (!valid) break;
                QString direction;
                const auto action = valhallaStepAction(type, modifier, direction);
                // A leg's intermediate arrival remains an arrival (the Navigator
                // uses it to recognise user stops). Do not invent a lane at it.
                QVariantMap guidance{{"ref", step.value("ref").toString()},
                    {"roadName", step.value("name").toString()},
                    {"destinations", step.value("destinations").toString()},
                    {"exitNo", step.value("exits").toString()}};
                // Classes describe the outgoing edge of this exact intersection.
                const auto intersection = valhallaManeuverIntersection(step, anchor);
                if (intersection.value("classes").toArray().contains(QJsonValue(QStringLiteral("motorway"))))
                    guidance["highway"] = true;
                // Preserve explicit ramp/fork/merge sign data without inferring
                // a motorway or a junction number from unrelated intersections.
                if (type == QLatin1String("off ramp") || type == QLatin1String("on ramp") ||
                    type == QLatin1String("fork") || type == QLatin1String("merge")) {
                    const auto junction = step.value("junction_name").toString().trimmed();
                    if (!junction.isEmpty() && junction.size() <= 120)
                        guidance["junctionName"] = junction;
                    if (!guidance.value("destinations").toString().trimmed().isEmpty())
                        guidance["explicitSignDestinations"] = true;
                }
                if (action == QLatin1String("roundaboutEnter")) {
                    const int exit = maneuver.value("exit").toInt();
                    if (exit > 0 && exit <= 30) guidance["roundaboutExit"] = exit;
                    const auto side = step.value("driving_side").toString();
                    if (side == QLatin1String("left") || side == QLatin1String("right"))
                        guidance["roundaboutClockwise"] = side == QLatin1String("left");
                }
                actions.append(QVariantMap{{"action", action}, {"direction", direction},
                    {"instruction", instruction}, {"offset", offset}, {"duration", seconds},
                    {"length", meters}, {"junctionGuidance", guidance}});
                if (si > 0 && si + 1 < steps.size()) {
                    const auto lanes = valhallaLanes(step, anchor);
                    if (!lanes.isEmpty())
                        laneSections.append(QVariantMap{{"startPointIndex", offset},
                            {"endPointIndex", offset}, {"lanes", lanes}});
                }
            }
            if (valid && li + 1 < legs.size()) stopOffsets.append(coordinates.size() - 1);
        }
        if (!valid || coordinates.size() < 2 || actions.size() < 2) continue;
        const auto departure = QDateTime::currentDateTime();
        const auto arrival = departure.addSecs(duration);
        const QVariantMap leg{{"type", "car"}, {"duration", duration}, {"length", length},
            {"coordinates", coordinates}, {"actions", actions}};
        const QVariantMap attribution{{"text", QStringLiteral("Routing: Valhalla · Map data © OpenStreetMap contributors")}};
        output.append(QVariantMap{{"provider", "valhalla"}, {"mode", "car"},
            {"duration", duration}, {"baseDuration", duration}, {"trafficDelay", 0},
            {"length", length}, {"departureTime", departure.toString(Qt::ISODate)},
            {"arrivalTime", arrival.toString(Qt::ISODate)}, {"departureText", departure.toString("hh:mm")},
            {"arrivalText", arrival.toString("hh:mm")}, {"transfers", 0}, {"walkDuration", 0},
            {"coordinates", coordinates}, {"actions", actions}, {"legs", QVariantList{leg}},
            {"stopOffsets", stopOffsets}, {"laneSections", laneSections},
            {"attributions", QVariantList{attribution}}});
    }
    return output;
}

QString ItineraryParser::timeText(const QString &iso)
{
    static const QRegularExpression re(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}T(\\d{2}:\\d{2})"));
    const auto m = re.match(iso);
    return m.hasMatch() ? m.captured(1) : QString();
}

// Slow stretches of a car section, as {start, end, level} indices into the
// section's coordinates (level 1 = moderate, 2 = heavy), from the ratio of
// the current to the free-flow speed in each span. Neighbouring spans of the
// same level are merged.
static QVariantList trafficSegments(const QJsonObject &section, int pointCount, int baseOffset)
{
    QVariantList out;
    const QJsonArray spans = section.value(QStringLiteral("spans")).toArray();
    int curLevel = 0, curStart = 0;
    auto flush = [&](int end) {
        if (curLevel > 0 && end > curStart) {
            QVariantMap m;
            m[QStringLiteral("start")] = baseOffset + curStart;
            m[QStringLiteral("end")] = baseOffset + end;
            m[QStringLiteral("level")] = curLevel;
            out.append(m);
        }
    };
    for (int i = 0; i < spans.size(); ++i) {
        const QJsonObject sp = spans[i].toObject();
        const QJsonObject dyn = sp.value(QStringLiteral("dynamicSpeedInfo")).toObject();
        const double base = dyn.value(QStringLiteral("baseSpeed")).toDouble();
        const double now = dyn.value(QStringLiteral("trafficSpeed")).toDouble();
        int level = 0;
        if (base > 0) {
            const double ratio = now / base;
            level = ratio < 0.4 ? 2 : (ratio < 0.7 ? 1 : 0);
        }
        const int start = qBound(0, sp.value(QStringLiteral("offset")).toInt(), pointCount - 1);
        if (level != curLevel) {
            flush(start);
            curLevel = level;
            curStart = start;
        }
    }
    flush(pointCount - 1);
    return out;
}

// Legal speed limit per stretch of the section (spans=speedLimit, metres per
// second) as {start, end, kmh} point ranges; stretches with no limit are left out.
static QVariantList speedLimitSegments(const QJsonObject &section, int pointCount, int baseOffset)
{
    QVariantList out;
    const QJsonArray spans = section.value(QStringLiteral("spans")).toArray();
    int curKmh = 0, curStart = 0;
    auto flush = [&](int end) {
        if (curKmh > 0 && end > curStart) {
            QVariantMap m;
            m[QStringLiteral("start")] = baseOffset + curStart;
            m[QStringLiteral("end")] = baseOffset + end;
            m[QStringLiteral("kmh")] = curKmh;
            out.append(m);
        }
    };
    for (int i = 0; i < spans.size(); ++i) {
        const QJsonObject sp = spans[i].toObject();
        const QJsonValue v = sp.value(QStringLiteral("speedLimit"));
        const double mps = v.isObject() ? v.toObject().value(QStringLiteral("speedLimit")).toDouble() : v.toDouble();
        const int kmh = mps > 0 ? int(mps * 3.6 + 0.5) : 0;
        const int start = qBound(0, sp.value(QStringLiteral("offset")).toInt(), pointCount - 1);
        if (kmh != curKmh) {
            flush(start);
            curKmh = kmh;
            curStart = start;
        }
    }
    flush(pointCount - 1);
    return out;
}

// Toll stretches of a section (spans=tollSystems + countryCode + segmentRef):
// the countries that charge, in route order, and the road segments to feed
// back as "avoid" to route around them.
static void tollStretches(const QJsonObject &section, QStringList *order, QMap<QString, QStringList> *segments)
{
    for (const QJsonValue &v : section.value(QStringLiteral("spans")).toArray()) {
        const QJsonObject sp = v.toObject();
        if (sp.value(QStringLiteral("tollSystems")).toArray().isEmpty())
            continue;
        const QString country = sp.value(QStringLiteral("countryCode")).toString();
        const QString ref = sp.value(QStringLiteral("segmentRef")).toString();
        if (country.isEmpty() || ref.isEmpty())
            continue;
        if (!order->contains(country))
            order->append(country);
        // The route reports "$0::377526182:$1:155956282#-0..1" (segment id,
        // direction travelled, range); avoiding wants "here:cm:segment:<id>#-".
        static const QRegularExpression refRe(QStringLiteral("^\\$\\d+::\\d+:\\$\\d+:(\\d+)#([+-]?)"));
        const QRegularExpressionMatch m = refRe.match(ref);
        if (!m.hasMatch())
            continue;
        const QString avoid = QStringLiteral("here:cm:segment:") + m.captured(1)
                              + (m.captured(2).isEmpty() ? QString() : QStringLiteral("#") + m.captured(2));
        QStringList &list = (*segments)[country];
        if (!list.contains(avoid))
            list.append(avoid);
    }
}

bool ItineraryParser::matchesVias(const QVariantMap &itinerary, const QVariantList &vias)
{
    const auto offsets=itinerary.value("stopOffsets").toList();
    const auto coords=itinerary.value("coordinates").toList();
    if (offsets.size()!=vias.size()) return false;
    int previous=-1;
    for(int i=0;i<vias.size();++i) {
        bool ok=false, latOk=false, lngOk=false;
        const int offset=offsets.at(i).toInt(&ok);
        if (!ok || offset<=previous || offset<0 || offset>=coords.size()-1) return false;
        const auto place=vias.at(i).toMap();
        const QGeoCoordinate requested(place.value("navLat",place.value("lat")).toDouble(&latOk),
                                       place.value("navLng",place.value("lng")).toDouble(&lngOk));
        const auto actual=coords.at(offset).value<QGeoCoordinate>();
        if (!latOk || !lngOk || !requested.isValid() || !actual.isValid() ||
                requested.distanceTo(actual)>75.0) return false;
        previous=offset;
    }
    return true;
}

QVariantList ItineraryParser::parseTomtom(const QJsonObject &root)
{
    QVariantList out;
    for (const auto &rv : root.value(QStringLiteral("routes")).toArray()) {
        const auto r = rv.toObject();
        const auto sum = r.value(QStringLiteral("summary")).toObject();
        QVariantList coords, actions, traffic, laneSections, speedLimits, stopOffsets;
        for (const auto &lv : r.value(QStringLiteral("legs")).toArray()) {
            for (const auto &pv : lv.toObject().value(QStringLiteral("points")).toArray()) {
                const auto p = pv.toObject();
                if (!p.value(QStringLiteral("latitude")).isDouble() || !p.value(QStringLiteral("longitude")).isDouble()) {
                    coords.clear();
                    break;
                }
                const QGeoCoordinate c(p.value(QStringLiteral("latitude")).toDouble(), p.value(QStringLiteral("longitude")).toDouble());
                if (!c.isValid()) { coords.clear(); break; }
                coords.append(QVariant::fromValue(c));
            }
            if (coords.isEmpty()) break;
            stopOffsets.append(coords.size()-1);
        }
        if (!stopOffsets.isEmpty()) stopOffsets.removeLast();
        if (coords.size() < 2) { qWarning("TomTom: missing route geometry"); continue; }
        const int duration = sum.value(QStringLiteral("travelTimeInSeconds")).toInt();
        const int length = sum.value(QStringLiteral("lengthInMeters")).toInt();
        if (duration <= 0 || length <= 0) { qWarning("TomTom: invalid route summary"); continue; }
        for (const auto &sv : r.value(QStringLiteral("sections")).toArray()) {
            const auto s = sv.toObject();
            const int start = s.value(QStringLiteral("startPointIndex")).toInt(-1);
            const int end = s.value(QStringLiteral("endPointIndex")).toInt(-1);
            if (start < 0 || end < start || end >= coords.size()) continue;
            const auto type = s.value(QStringLiteral("sectionType")).toString();
            if (type == QLatin1String("TRAFFIC") && end > start) {
                QVariantMap t;
                t[QStringLiteral("start")] = start;
                t[QStringLiteral("end")] = end;
                t[QStringLiteral("level")] = s.value(QStringLiteral("magnitudeOfDelay")).toInt() >= 3 ? 2 : 1;
                t[QStringLiteral("delaySeconds")] = s.value(QStringLiteral("delayInSeconds")).toInt();
                traffic.append(t);
            } else if (type == QLatin1String("SPEED_LIMIT") && end > start) {
                const auto limit = s.value(QStringLiteral("maxSpeedLimitInKmh"));
                const int kmh = limit.toInt();
                if (limit.isDouble() && kmh > 0 && kmh <= 250)
                    speedLimits.append(QVariantMap{{QStringLiteral("start"), start},
                                                  {QStringLiteral("end"), end},
                                                  {QStringLiteral("kmh"), kmh}});
            } else if (type == QLatin1String("LANES") && !s.value(QStringLiteral("lanes")).toArray().isEmpty()) {
                laneSections.append(s.toVariantMap());
            }
        }
        const auto instructions = r.value(QStringLiteral("guidance")).toObject().value(QStringLiteral("instructions")).toArray();
        bool valid = !instructions.isEmpty();
        int previous = -1;
        for (int i = 0; i < instructions.size(); ++i) {
            const auto in = instructions.at(i).toObject();
            const int index = in.value(QStringLiteral("pointIndex")).toInt(-1);
            if (index < 0 || index >= coords.size() || index < previous) { qWarning("TomTom: invalid instruction point index %d (previous %d, points %d)", index, previous, coords.size()); valid = false; break; }
            previous = index;
            const auto maneuver = in.value(QStringLiteral("maneuver")).toString();
            QString action = QStringLiteral("turn"), direction;
            if (maneuver == QLatin1String("DEPART")) action = QStringLiteral("depart");
            else if (maneuver.startsWith(QLatin1String("WAYPOINT_")) || maneuver == QLatin1String("ARRIVE") || maneuver.startsWith(QLatin1String("ARRIVE_"))) action = QStringLiteral("arrive");
            else if (maneuver.contains(QLatin1String("ROUNDABOUT")) && maneuver.startsWith(QLatin1String("EXIT_"))) action = QStringLiteral("roundaboutExit");
            else if (maneuver.contains(QLatin1String("ROUNDABOUT"))) action = QStringLiteral("roundaboutEnter");
            else if (maneuver.contains(QLatin1String("UTURN")) || maneuver.contains(QLatin1String("U_TURN"))) action = QStringLiteral("uTurn");
            else if (maneuver.startsWith(QLatin1String("KEEP_"))) action = QStringLiteral("fork");
            else if (maneuver.startsWith(QLatin1String("EXIT")) || maneuver == QLatin1String("TAKE_EXIT")
                     || maneuver.startsWith(QLatin1String("MOTORWAY_EXIT"))) action = QStringLiteral("exit");
            else if (maneuver.contains(QLatin1String("MOTORWAY"))
                     || maneuver == QLatin1String("ENTER_FREEWAY")
                     || maneuver == QLatin1String("ENTER_HIGHWAY")
                     || maneuver == QLatin1String("ENTRANCE_RAMP")) action = QStringLiteral("ramp");
            else if (maneuver == QLatin1String("STRAIGHT") || maneuver == QLatin1String("FOLLOW")) action = QStringLiteral("continue");
            if (maneuver == QLatin1String("BEAR_LEFT")) direction = QStringLiteral("slightLeft");
            else if (maneuver == QLatin1String("BEAR_RIGHT")) direction = QStringLiteral("slightRight");
            else if (maneuver == QLatin1String("SHARP_LEFT")) direction = QStringLiteral("sharpLeft");
            else if (maneuver == QLatin1String("SHARP_RIGHT")) direction = QStringLiteral("sharpRight");
            else if (maneuver.contains(QLatin1String("LEFT"))) direction = QStringLiteral("left");
            else if (maneuver.contains(QLatin1String("RIGHT"))) direction = QStringLiteral("right");
            QVariantMap g;
            QStringList refs;
            for (const auto &v : in.value(QStringLiteral("roadNumbers")).toArray())
                if (v.isString()) refs.append(v.toString());
            g[QStringLiteral("ref")] = refs.join(QStringLiteral(" / "));
            g[QStringLiteral("roadName")] = in.value(QStringLiteral("street")).toString();
            g[QStringLiteral("exitNo")] = in.value(QStringLiteral("exitNumber")).toString();
            g[QStringLiteral("destinations")] = in.value(QStringLiteral("signpostText")).toString();
            if (maneuver.startsWith(QLatin1String("MOTORWAY_EXIT"))
                || maneuver == QLatin1String("ENTER_MOTORWAY")
                || maneuver == QLatin1String("ENTER_FREEWAY")
                || maneuver == QLatin1String("ENTER_HIGHWAY"))
                g[QStringLiteral("highway")] = true;
            if (action == QLatin1String("exit") && direction.isEmpty()
                && in.value(QStringLiteral("turnAngleInDecimalDegrees")).isDouble()) {
                const double angle = in.value(QStringLiteral("turnAngleInDecimalDegrees")).toDouble();
                if (angle < -5) direction = QStringLiteral("left");
                else if (angle > 5) direction = QStringLiteral("right");
            }
            if (in.value(QStringLiteral("turnAngleInDecimalDegrees")).isDouble())
                g[QStringLiteral("turnAngle")] = in.value(QStringLiteral("turnAngleInDecimalDegrees")).toDouble();
            if (in.value(QStringLiteral("roundaboutExitNumber")).toInt() > 0)
                g[QStringLiteral("roundaboutExit")] = in.value(QStringLiteral("roundaboutExitNumber")).toInt();
            const QString drivingSide = in.value(QStringLiteral("drivingSide")).toString();
            if ((action == QLatin1String("roundaboutEnter") || action == QLatin1String("roundaboutExit"))
                    && (drivingSide == QLatin1String("LEFT") || drivingSide == QLatin1String("RIGHT")))
                g[QStringLiteral("roundaboutClockwise")] = drivingSide == QLatin1String("LEFT");
            if (action == QLatin1String("uTurn") && direction.isEmpty()) {
                if (drivingSide == QLatin1String("LEFT")) direction = QStringLiteral("right");
                else if (drivingSide == QLatin1String("RIGHT")) direction = QStringLiteral("left");
            }
            QVariantMap a;
            a[QStringLiteral("action")] = action;
            a[QStringLiteral("direction")] = direction;
            a[QStringLiteral("instruction")] = in.value(QStringLiteral("message")).toString();
            a[QStringLiteral("offset")] = index;
            const auto next = i + 1 < instructions.size() ? instructions.at(i + 1).toObject() : QJsonObject();
            const int elapsed = in.value(QStringLiteral("travelTimeInSeconds")).toInt();
            const int distance = in.value(QStringLiteral("routeOffsetInMeters")).toInt();
            a[QStringLiteral("duration")] = qMax(0, next.value(QStringLiteral("travelTimeInSeconds")).toInt(duration) - elapsed);
            a[QStringLiteral("length")] = qMax(0, next.value(QStringLiteral("routeOffsetInMeters")).toInt(length) - distance);
            if (action == QLatin1String("roundaboutEnter")) {
                // Routing v1 provides quantized roundabout directions, not a
                // measured overall exit angle. Use these only as a schematic.
                const QString side = in.value(QStringLiteral("drivingSide")).toString();
                if (side == QLatin1String("LEFT") || side == QLatin1String("RIGHT")) {
                    double bearing = 0;
                    bool known = true;
                    if (maneuver == QLatin1String("ROUNDABOUT_LEFT")) bearing = -90;
                    else if (maneuver == QLatin1String("ROUNDABOUT_RIGHT")) bearing = 90;
                    else if (maneuver == QLatin1String("ROUNDABOUT_BACK")) bearing = 180;
                    else if (maneuver != QLatin1String("ROUNDABOUT_CROSS")) known = false;
                    if (known) {
                        g[QStringLiteral("roundaboutClockwise")] = side == QLatin1String("LEFT");
                        g[QStringLiteral("roundaboutExitBearing")] = bearing;
                    }
                }
                const QString nextKind = next.value(QStringLiteral("maneuver")).toString();
                if (nextKind.startsWith(QLatin1String("EXIT_")) && nextKind.contains(QLatin1String("ROUNDABOUT"))) {
                    const auto geometry = roundaboutGeometry(coords, index, next.value(QStringLiteral("pointIndex")).toInt(-1));
                    for (auto it = geometry.constBegin(); it != geometry.constEnd(); ++it) g[it.key()] = it.value();
                    const int exitNo = next.value(QStringLiteral("roundaboutExitNumber")).toInt();
                    if (exitNo > 0) g[QStringLiteral("roundaboutExit")] = exitNo;
                }
            }
            a[QStringLiteral("junctionGuidance")] = g;
            actions.append(a);
        }
        if (!valid || actions.size() < 2 || actions.last().toMap().value(QStringLiteral("action")).toString() != QLatin1String("arrive")) {
            qWarning("TomTom: rejected instructions (count %d, valid %d, final arrival %d)", instructions.size(), int(valid), int(!actions.isEmpty() && actions.last().toMap().value(QStringLiteral("action")).toString() == QLatin1String("arrive")));
            continue;
        }
        QVariantMap it, leg;
        const auto dep = sum.value(QStringLiteral("departureTime")).toString();
        const auto arr = sum.value(QStringLiteral("arrivalTime")).toString();
        it[QStringLiteral("provider")] = QStringLiteral("tomtom");
        it[QStringLiteral("mode")] = QStringLiteral("car");
        it[QStringLiteral("duration")] = duration;
        it[QStringLiteral("baseDuration")] = sum.value(QStringLiteral("noTrafficTravelTimeInSeconds")).toInt(duration);
        it[QStringLiteral("trafficDelay")] = sum.value(QStringLiteral("trafficDelayInSeconds")).toInt();
        it[QStringLiteral("length")] = length;
        it[QStringLiteral("departureTime")] = dep;
        it[QStringLiteral("arrivalTime")] = arr;
        it[QStringLiteral("departureText")] = timeText(dep);
        it[QStringLiteral("arrivalText")] = timeText(arr);
        it[QStringLiteral("coordinates")] = coords;
        it[QStringLiteral("actions")] = actions;
        it[QStringLiteral("traffic")] = traffic;
        it[QStringLiteral("laneSections")] = laneSections;
        it[QStringLiteral("stopOffsets")] = stopOffsets;
        it[QStringLiteral("speedLimits")] = speedLimits;
        it[QStringLiteral("transfers")] = 0;
        it[QStringLiteral("walkDuration")] = 0;
        leg[QStringLiteral("type")] = QStringLiteral("car");
        leg[QStringLiteral("coordinates")] = coords;
        leg[QStringLiteral("actions")] = actions;
        leg[QStringLiteral("duration")] = duration;
        leg[QStringLiteral("length")] = length;
        it[QStringLiteral("legs")] = QVariantList{leg};
        it[QStringLiteral("attributions")] = QVariantList();
        out.append(it);
    }
    return out;
}

QVariantList ItineraryParser::parseRoutes(const QJsonObject &root, const QString &mode)
{
    QVariantList out;
    for (const auto &rv : root.value(QStringLiteral("routes")).toArray()) {
        const QJsonArray sections = rv.toObject().value(QStringLiteral("sections")).toArray();
        if (sections.isEmpty())
            continue;
        int duration = 0, base = 0, length = 0;
        // Running count of coordinate *points* seen so far, not sections: `coords`
        // below is a list-of-per-section-lists (each append() adds one nested
        // QVariantList), so coords.size() would only count sections.
        int pointOffset = 0;
        QVariantList coords, legs, actions, traffic, speedLimits, stopOffsets;
        QStringList tollOrder;
        QMap<QString, QStringList> tollSegs;
        for (const auto &sv : sections) {
            const QJsonObject s = sv.toObject();
            QJsonObject sum = s.value(QStringLiteral("summary")).toObject();
            if (sum.isEmpty())
                sum = s.value(QStringLiteral("travelSummary")).toObject();
            const int d = sum.value(QStringLiteral("duration")).toInt();
            duration += d;
            base += sum.contains(QStringLiteral("baseDuration")) ? sum.value(QStringLiteral("baseDuration")).toInt() : d;
            length += sum.value(QStringLiteral("length")).toInt();
            const QVariantList c = decodeCoords(s.value(QStringLiteral("polyline")).toString());
            QVariantList aLocal = parseActions(s.value(QStringLiteral("actions")).toArray());
            QVariantList a = parseActions(s.value(QStringLiteral("actions")).toArray(), pointOffset);
            if (mode == QLatin1String("car")) {
                const auto rich = s.value(QStringLiteral("turnByTurnActions")).toArray();
                enrichActions(aLocal, rich, 0, c);
                expandRoundabouts(aLocal, rich, c);
                a.clear();
                for(const auto &v:aLocal) {
                    auto step=v.toMap();
                    step["offset"]=step.value("offset").toInt()+pointOffset;
                    a.append(step);
                }
                traffic.append(trafficSegments(s, c.size(), pointOffset));
                speedLimits.append(speedLimitSegments(s, c.size(), pointOffset));
                tollStretches(s, &tollOrder, &tollSegs);
            }
            coords.append(c);
            pointOffset += c.size();
            if (mode == QLatin1String("car") && legs.size() < sections.size()-1 && !c.isEmpty())
                stopOffsets.append(pointOffset-1);
            actions.append(a);
            QVariantMap leg;
            leg[QStringLiteral("type")] = mode;
            leg[QStringLiteral("duration")] = d;
            leg[QStringLiteral("length")] = sum.value(QStringLiteral("length")).toInt();
            leg[QStringLiteral("coordinates")] = c;
            leg[QStringLiteral("actions")] = aLocal;
            leg[QStringLiteral("from")] = parseStop(s.value(QStringLiteral("departure")).toObject());
            leg[QStringLiteral("to")] = parseStop(s.value(QStringLiteral("arrival")).toObject());
            legs.append(leg);
        }
        const QString dep = sections.first().toObject().value(QStringLiteral("departure")).toObject().value(QStringLiteral("time")).toString();
        const QString arr = sections.last().toObject().value(QStringLiteral("arrival")).toObject().value(QStringLiteral("time")).toString();
        QVariantMap it;
        it[QStringLiteral("mode")] = mode;
        it[QStringLiteral("duration")] = duration;
        it[QStringLiteral("baseDuration")] = base;
        it[QStringLiteral("routeHandle")] = rv.toObject().value(QStringLiteral("routeHandle")).toString();
        it[QStringLiteral("trafficDelay")] = mode == QLatin1String("car") ? qMax(0, duration - base) : 0;
        it[QStringLiteral("length")] = length;
        it[QStringLiteral("departureTime")] = dep;
        it[QStringLiteral("arrivalTime")] = arr;
        it[QStringLiteral("departureText")] = timeText(dep);
        it[QStringLiteral("arrivalText")] = timeText(arr);
        it[QStringLiteral("transfers")] = 0;
        it[QStringLiteral("walkDuration")] = mode == QLatin1String("pedestrian") ? duration : 0;
        it[QStringLiteral("coordinates")] = coords;
        it[QStringLiteral("legs")] = legs;
        it[QStringLiteral("actions")] = actions;
        it[QStringLiteral("traffic")] = traffic;
        it[QStringLiteral("speedLimits")] = speedLimits;
        // Countries with toll roads on this route, and per country the
        // segments to avoid to get around them.
        QVariantMap tollMap;
        for (auto t = tollSegs.constBegin(); t != tollSegs.constEnd(); ++t)
            tollMap[t.key()] = t.value();
        it[QStringLiteral("stopOffsets")] = stopOffsets;
        it[QStringLiteral("tollCountries")] = tollOrder;
        it[QStringLiteral("tollSegments")] = tollMap;
        it[QStringLiteral("attributions")] = QVariantList();
        out.append(it);
    }
    return out;
}

QVariantList ItineraryParser::parseTransit(const QJsonObject &root)
{
    QVariantList out;
    for (const auto &rv : root.value(QStringLiteral("routes")).toArray()) {
        const QJsonArray sections = rv.toObject().value(QStringLiteral("sections")).toArray();
        if (sections.isEmpty())
            continue;
        QVariantList legs, coords, attributions;
        QSet<QString> seenAttr;
        int transitLegs = 0, walk = 0, length = 0, sumDur = 0;
        for (const auto &sv : sections) {
            const QJsonObject s = sv.toObject();
            const QJsonObject tr = s.value(QStringLiteral("transport")).toObject();
            const QJsonObject ts = s.value(QStringLiteral("travelSummary")).toObject();
            const QVariantMap from = parseStop(s.value(QStringLiteral("departure")).toObject());
            const QVariantMap to = parseStop(s.value(QStringLiteral("arrival")).toObject());
            int d = ts.value(QStringLiteral("duration")).toInt();
            if (d <= 0) {
                const qint64 secs = secondsBetween(from.value(QStringLiteral("time")).toString(), to.value(QStringLiteral("time")).toString());
                d = secs > 0 ? int(secs) : 0;
            }
            const QString type = s.value(QStringLiteral("type")).toString();
            QVariantMap leg;
            leg[QStringLiteral("type")] = type;
            leg[QStringLiteral("transportMode")] = tr.value(QStringLiteral("mode")).toString();
            leg[QStringLiteral("lineName")] = tr.value(QStringLiteral("name")).toString();
            leg[QStringLiteral("headsign")] = tr.value(QStringLiteral("headsign")).toString();
            leg[QStringLiteral("lineColor")] = tr.value(QStringLiteral("color")).toString();
            leg[QStringLiteral("lineTextColor")] = tr.value(QStringLiteral("textColor")).toString();
            leg[QStringLiteral("agency")] = s.value(QStringLiteral("agency")).toObject().value(QStringLiteral("name")).toString();
            leg[QStringLiteral("from")] = from;
            leg[QStringLiteral("to")] = to;
            leg[QStringLiteral("duration")] = d;
            leg[QStringLiteral("length")] = ts.value(QStringLiteral("length")).toInt();
            const QVariantList c = decodeCoords(s.value(QStringLiteral("polyline")).toString());
            leg[QStringLiteral("coordinates")] = c;
            coords.append(c);
            QVariantList stops;
            for (const auto &iv : s.value(QStringLiteral("intermediateStops")).toArray())
                stops.append(parseStop(iv.toObject().value(QStringLiteral("departure")).toObject()));
            leg[QStringLiteral("stops")] = stops;
            leg[QStringLiteral("actions")] = parseActions(s.value(QStringLiteral("actions")).toArray());
            legs.append(leg);

            if (type == QLatin1String("transit")) ++transitLegs;
            else if (type == QLatin1String("pedestrian")) walk += d;
            length += ts.value(QStringLiteral("length")).toInt();
            sumDur += d;

            for (const auto &av : s.value(QStringLiteral("attributions")).toArray()) {
                const QJsonObject a = av.toObject();
                const QString text = a.value(QStringLiteral("text")).toString();
                if (text.isEmpty() || seenAttr.contains(text))
                    continue;
                seenAttr.insert(text);
                QVariantMap am;
                am[QStringLiteral("text")] = text;
                am[QStringLiteral("href")] = a.value(QStringLiteral("href")).toString();
                am[QStringLiteral("type")] = a.value(QStringLiteral("type")).toString();
                attributions.append(am);
            }
        }
        const QVariantMap firstFrom = legs.first().toMap().value(QStringLiteral("from")).toMap();
        const QVariantMap lastTo = legs.last().toMap().value(QStringLiteral("to")).toMap();
        const QString dep = firstFrom.value(QStringLiteral("time")).toString();
        const QString arr = lastTo.value(QStringLiteral("time")).toString();
        const qint64 total = secondsBetween(dep, arr);

        QVariantMap it;
        it[QStringLiteral("mode")] = QStringLiteral("transit");
        it[QStringLiteral("duration")] = total > 0 ? int(total) : sumDur;
        it[QStringLiteral("baseDuration")] = it.value(QStringLiteral("duration"));
        it[QStringLiteral("trafficDelay")] = 0;
        it[QStringLiteral("length")] = length;
        it[QStringLiteral("departureTime")] = dep;
        it[QStringLiteral("arrivalTime")] = arr;
        it[QStringLiteral("departureText")] = timeText(dep);
        it[QStringLiteral("arrivalText")] = timeText(arr);
        it[QStringLiteral("transfers")] = qMax(0, transitLegs - 1);
        it[QStringLiteral("walkDuration")] = walk;
        it[QStringLiteral("coordinates")] = coords;
        it[QStringLiteral("legs")] = legs;
        it[QStringLiteral("actions")] = QVariantList();
        it[QStringLiteral("attributions")] = attributions;
        out.append(it);
    }
    return out;
}


namespace {
// MOTIS v6 uses Google encoded polylines with six decimal places.
QVariantList motisGeometry(const QJsonObject &geometry)
{
    const QString points = geometry.value("points").toString();
    const int precision = geometry.value("precision").toInt(6);
    if (precision != 6 || points.size() > 2000000) return {};
    int pos = 0;
    qint64 lat = 0, lon = 0;
    auto read = [&points, &pos](qint64 &delta) {
        quint64 value = 0;
        for (int shift = 0; shift <= 30 && pos < points.size(); shift += 5) {
            const int c = points.at(pos++).unicode() - 63;
            if (c < 0 || c > 63) return false;
            value |= quint64(c & 31) << shift;
            if (!(c & 32)) {
                delta = (value & 1) ? -qint64((value >> 1) + 1) : qint64(value >> 1);
                return true;
            }
        }
        return false;
    };
    QVariantList coords;
    while (pos < points.size()) {
        qint64 dy, dx;
        if (!read(dy) || !read(dx)) return {};
        lat += dy; lon += dx;
        const QGeoCoordinate c(lat / 1e6, lon / 1e6);
        if (!c.isValid() || coords.size() >= 100000) return {};
        coords.append(QVariant::fromValue(c));
    }
    return coords;
}

// Map only documented step directions, keeping station-level information.
QVariantList motisWalkActions(const QJsonArray &steps, const QVariantList &geometry,
                              const QVariantMap &destination)
{
    if (steps.isEmpty() || geometry.size() < 2) return {};
    QVariantList actions;
    int cursor = 0;
    for (const auto &v : steps) {
        const auto step = v.toObject();
        const auto path = motisGeometry(step.value("polyline").toObject());
        if (path.isEmpty()) return {};
        const auto start = path.first().value<QGeoCoordinate>();
        int offset = -1;
        // Match in sequence rather than searching the whole route for a
        // possibly repeated coordinate at a station or interchange.
        for (int i = cursor; i < geometry.size(); ++i) {
            if (start.distanceTo(geometry.at(i).value<QGeoCoordinate>()) <= 2.0) {
                offset = i;
                break;
            }
        }
        if (offset < 0) return {};
        cursor = offset;
        const QString direction = step.value("relativeDirection").toString();
        QString action = "continue", side, instruction;
        auto tr = [](const char *text) { return QCoreApplication::translate("TransitousWalking", text); };
        if (direction == "DEPART") { action = "depart"; instruction = tr("Start walking"); }
        else if (direction == "LEFT" || direction == "HARD_LEFT" || direction == "SLIGHTLY_LEFT") {
            action = "turn"; side = "left";
            instruction = direction == "SLIGHTLY_LEFT" ? tr("Bear left") :
                direction == "HARD_LEFT" ? tr("Turn sharply left") : tr("Turn left");
        } else if (direction == "RIGHT" || direction == "HARD_RIGHT" || direction == "SLIGHTLY_RIGHT") {
            action = "turn"; side = "right";
            instruction = direction == "SLIGHTLY_RIGHT" ? tr("Bear right") :
                direction == "HARD_RIGHT" ? tr("Turn sharply right") : tr("Turn right");
        } else if (direction == "UTURN_LEFT" || direction == "UTURN_RIGHT") {
            action = "uTurn"; side = direction == "UTURN_LEFT" ? "left" : "right";
            instruction = tr("Turn back");
        } else if (direction == "STAIRS") {
            const double from = step.value("fromLevel").toDouble(), to = step.value("toLevel").toDouble();
            instruction = to > from ? tr("Take the stairs up") :
                to < from ? tr("Take the stairs down") : tr("Take the stairs");
        } else if (direction == "ELEVATOR") instruction = tr("Take the lift");
        else if (direction == "CIRCLE_CLOCKWISE" || direction == "CIRCLE_COUNTERCLOCKWISE")
            instruction = tr("Follow the circular path");
        else if (direction == "CONTINUE") instruction = tr("Continue walking");
        else return {}; // Unknown direction: do not invent a manoeuvre.
        const QString street = step.value("streetName").toString();
        if (!street.isEmpty()) instruction += tr(" — %1").arg(street);
        actions.append(QVariantMap{{"action", action}, {"direction", side},
            {"instruction", instruction}, {"offset", offset},
            {"length", qMax(0, step.value("distance").toInt())}, {"duration", 0},
            {"fromLevel", step.value("fromLevel").toDouble()},
            {"toLevel", step.value("toLevel").toDouble()}, {"motisDirection", direction}});
    }
    actions.append(QVariantMap{{"action", "arrive"}, {"offset", geometry.size()-1},
        {"instruction", QCoreApplication::translate("TransitousWalking", "Arrive at %1").arg(destination.value("name").toString())},
        {"length", 0}, {"duration", 0}});
    return actions;
}


QVariantList motisWalkingActions(const QJsonArray &steps, const QVariantList &geometry,
                                const QString &destination, int duration)
{
    if (geometry.size() < 2 || steps.isEmpty()) return {};
    QVariantList actions;
    int previous = 0;
    for (const auto &v : steps) {
        const auto step = v.toObject();
        const auto points = motisGeometry(step.value("polyline").toObject());
        if (points.isEmpty()) return {};
        const auto start = points.first().value<QGeoCoordinate>();
        int offset = -1;
        double nearest = 15.0;
        for (int i = previous; i < geometry.size(); ++i) {
            const double distance = start.distanceTo(geometry.at(i).value<QGeoCoordinate>());
            if (distance < nearest) { nearest = distance; offset = i; }
        }
        if (offset < 0) return {};
        previous = offset;
        const auto direction = step.value("relativeDirection").toString();
        QString action = "continue", turn, instruction;
        if (direction == "DEPART") { action = "depart"; instruction = QCoreApplication::translate("ItineraryParser", "Start walking"); }
        else if (direction == "LEFT" || direction == "HARD_LEFT" || direction == "SLIGHTLY_LEFT") {
            action = "turn"; turn = "left"; instruction = QCoreApplication::translate("ItineraryParser", "Turn left");
        } else if (direction == "RIGHT" || direction == "HARD_RIGHT" || direction == "SLIGHTLY_RIGHT") {
            action = "turn"; turn = "right"; instruction = QCoreApplication::translate("ItineraryParser", "Turn right");
        } else if (direction == "STAIRS") instruction = QCoreApplication::translate("ItineraryParser", "Take the stairs");
        else if (direction == "ELEVATOR") instruction = QCoreApplication::translate("ItineraryParser", "Take the lift");
        else if (direction == "UTURN_LEFT" || direction == "UTURN_RIGHT") {
            action = "uTurn"; instruction = QCoreApplication::translate("ItineraryParser", "Turn back");
        } else if (direction == "CONTINUE") {
            if (actions.isEmpty() && offset == 0) {
                action = "depart";
                instruction = QCoreApplication::translate("ItineraryParser", "Start walking");
            } else instruction = QCoreApplication::translate("ItineraryParser", "Continue walking");
        }
        else return {}; // Do not invent roundabout exits or unknown manoeuvres.
        const QString street = step.value("streetName").toString();
        if (!street.isEmpty()) instruction = QCoreApplication::translate("ItineraryParser", "%1 — %2").arg(instruction, street);
        actions.append(QVariantMap{{"action", action}, {"direction", turn}, {"instruction", instruction},
            {"offset", offset}, {"length", qMax(0, step.value("distance").toInt())},
            {"duration", 0}, {"fromLevel", step.value("fromLevel").toVariant()},
            {"toLevel", step.value("toLevel").toVariant()}});
    }
    if (actions.first().toMap().value("offset").toInt() != 0) return {};
    double total = 0;
    for (const auto &v : actions) total += v.toMap().value("length").toDouble();
    int assigned = 0;
    for (int i = 0; i < actions.size(); ++i) {
        auto a = actions.at(i).toMap();
        const int seconds = i == actions.size()-1 ? duration-assigned :
            (total > 0 ? int(duration * a.value("length").toDouble() / total) : 0);
        a["duration"] = qMax(0, seconds);
        assigned += seconds;
        actions[i] = a;
    }
    actions.append(QVariantMap{{"action", "arrive"}, {"offset", geometry.size()-1},
        {"length", 0}, {"duration", 0}, {"instruction",
        destination.isEmpty() ? QCoreApplication::translate("ItineraryParser", "Arrive") :
        QCoreApplication::translate("ItineraryParser", "Arrive at %1").arg(destination)}});
    return actions;
}

QString motisMode(const QString &mode)
{
    if (mode == "WALK" || mode == "FOOT") return "pedestrian";
    if (mode == "BUS" || mode == "COACH") return "bus";
    if (mode == "TRAM") return "lightRail";
    if (mode == "SUBWAY") return "subway";
    if (mode == "SUBURBAN") return "regionalTrain";
    if (mode == "RAIL" || mode == "REGIONAL_RAIL" || mode == "REGIONAL_FAST_RAIL"
        || mode == "LONG_DISTANCE" || mode == "HIGHSPEED_RAIL" || mode == "NIGHT_RAIL")
        return "train";
    if (mode == "FERRY") return "ferry";
    return QString();
}

QVariantMap motisStop(const QJsonObject &p, const QString &expected,
                     const QString &scheduled, bool realtime)
{
    if (!p.value("lat").isDouble() || !p.value("lon").isDouble()) return {};
    const QGeoCoordinate c(p.value("lat").toDouble(), p.value("lon").toDouble());
    const auto e = QDateTime::fromString(expected, Qt::ISODate);
    const auto s = QDateTime::fromString(scheduled, Qt::ISODate);
    if (!c.isValid() || !e.isValid()) return {};
    QDateTime local = e;
    const QTimeZone zone(p.value("tz").toString().toUtf8());
    if (zone.isValid()) local = e.toTimeZone(zone);
    const QString iso = local.toString(Qt::ISODate);
    return {{"name", p.value("name").toString()}, {"lat", c.latitude()},
        {"lng", c.longitude()}, {"stopId", p.value("stopId").toString()},
        {"time", iso}, {"timeText", local.toString("HH:mm")}, {"localDate",local.date().toString(Qt::ISODate)},
        {"timeMs", e.toMSecsSinceEpoch()}, {"expectedMs", e.toMSecsSinceEpoch()},
        {"scheduledMs", s.isValid() ? s.toMSecsSinceEpoch() : qint64(-1)},
        {"scheduledTime", scheduled}, {"realTime", realtime},
        {"delay", realtime && s.isValid() ? int(s.secsTo(e)) : -1},
        {"platform", p.value("track").toString(p.value("scheduledTrack").toString())},
        {"scheduledPlatform", p.value("scheduledTrack").toString()}};
}
}

static QVariantList parseTransitousJourneys(const QJsonArray &journeys, bool walkingOnly)
{
    QVariantList out;
    for (const auto &value : journeys) {
        const auto journey = value.toObject();
        QVariantList legs, coords;
        int rides = 0, boardings = 0, walk = 0, length = 0;
        bool valid = true, completeGeometry = true, completeWalking = true;
        qint64 previousEnd = -1;
        for (const auto &lv : journey.value("legs").toArray()) {
            const auto l = lv.toObject();
            const QString mode = motisMode(l.value("mode").toString());
            if (mode.isEmpty() || l.value("cancelled").toBool()) { valid = false; break; }
            const bool walking = mode == "pedestrian";
            const bool realtime = !walking && l.value("realTime").toBool();
            const auto from = motisStop(l.value("from").toObject(), l.value("startTime").toString(),
                                       l.value("scheduledStartTime").toString(), realtime);
            const auto to = motisStop(l.value("to").toObject(), l.value("endTime").toString(),
                                     l.value("scheduledEndTime").toString(), realtime);
            if (from.isEmpty() || to.isEmpty()) { valid = false; break; }
            const qint64 start = from.value("expectedMs").toLongLong();
            const qint64 end = to.value("expectedMs").toLongLong();
            if (end < start || (previousEnd >= 0 && start < previousEnd) ||
                end - start > 7LL * 86400000) { valid = false; break; }
            previousEnd = end;
            const int duration = int((end - start) / 1000);
            const auto geometry = motisGeometry(l.value("legGeometry").toObject());
            if (geometry.size() < 2) completeGeometry = false;
            coords.append(geometry);
            double distance = 0;
            for (int i = 1; i < geometry.size(); ++i)
                distance += geometry.at(i-1).value<QGeoCoordinate>().distanceTo(geometry.at(i).value<QGeoCoordinate>());
            const int metres = qMax(0, l.value("distance").toInt(int(distance)));
            QVariantList stops;
            for (const auto &sv : l.value("intermediateStops").toArray()) {
                const auto p = sv.toObject();
                const auto stop = motisStop(p, p.value("departure").toString(p.value("arrival").toString()),
                    p.value("scheduledDeparture").toString(p.value("scheduledArrival").toString()), realtime);
                if (!stop.isEmpty()) stops.append(stop);
            }
            QString line = l.value("displayName").toString();
            if (line.isEmpty()) line = l.value("routeShortName").toString();
            if (line.isEmpty()) line = l.value("routeLongName").toString();
            const bool stayOn = !walking && l.value("interlineWithPreviousLeg").toBool();
            if (stayOn && (legs.isEmpty() || legs.last().toMap().value("type").toString() != "transit")) {
                valid = false; break;
            }
            const auto actions = walking ? motisWalkingActions(l.value("steps").toArray(), geometry,
                to.value("name").toString(), duration) : QVariantList();
            if (walking && actions.isEmpty()) completeWalking = false;
            QVariantMap leg{{"stayOnVehicle", stayOn}, {"type", walking ? "pedestrian" : "transit"},
                {"transportMode", mode}, {"lineName", line}, {"headsign", l.value("headsign").toString()},
                {"lineColor", l.value("routeColor").toString()}, {"lineTextColor", l.value("routeTextColor").toString()},
                {"agency", l.value("agencyName").toString()}, {"tripId", l.value("tripId").toString()},
                {"realTime", realtime}, {"from", from}, {"to", to}, {"duration", duration},
                {"length", metres}, {"coordinates", geometry}, {"stops", stops}, {"actions", actions},
                {"walkingInstructionsAvailable", walking && !actions.isEmpty()},
                {"geometryAvailable", geometry.size() >= 2}};
            legs.append(leg);
            if (walking) walk += duration; else { ++rides; if (!stayOn) ++boardings; }
            length += metres;
        }
        if (!valid || legs.isEmpty() || (walkingOnly ? rides != 0 : rides == 0)) continue;
        const auto from = legs.first().toMap().value("from").toMap();
        const auto to = legs.last().toMap().value("to").toMap();
        const qint64 total = (to.value("expectedMs").toLongLong() - from.value("expectedMs").toLongLong()) / 1000;
        if (total < 0 || total > 7LL * 86400) continue;
        QVariantList attribution{QVariantMap{{"text", "Transitous / OpenStreetMap contributors"},
            {"href", "https://transitous.org/sources/"}, {"type", "data"}}};
        out.append(QVariantMap{{"provider", "transitous"}, {"mode", walkingOnly ? "pedestrian" : "transit"},
            {"duration", int(total)}, {"baseDuration", int(total)}, {"trafficDelay", 0},
            {"length", length}, {"departureTime", from.value("time")}, {"arrivalTime", to.value("time")},
            {"departureText", from.value("timeText")}, {"arrivalText", to.value("timeText")},
            {"departureDate",from.value("localDate")},{"arrivalDate",to.value("localDate")},
            {"transfers", qMax(0, boardings-1)}, {"walkDuration", walk}, {"coordinates", coords},
            {"legs", legs}, {"actions", walkingOnly && legs.size() == 1 ? legs.first().toMap().value("actions").toList() : QVariantList()}, {"attributions", attribution},
            {"geometryComplete", completeGeometry}, {"walkingInstructionsComplete", completeWalking}, {"itineraryId", journey.value("id").toString(journey.value("itineraryId").toString())}});
    }
    return out;
}

QVariantList ItineraryParser::parseTransitous(const QJsonObject &root)
{
    return parseTransitousJourneys(root.value("itineraries").toArray(), false);
}

QVariantList ItineraryParser::parseTransitousWalking(const QJsonObject &root)
{
    return parseTransitousJourneys(root.value("direct").toArray(), true);
}

QVariantList ItineraryParser::parseTransitousStops(const QJsonObject &root)
{
    QVariantList stops;
    QSet<QString> seen;
    for (const auto &v : root.value("stops").toArray()) {
        const auto stop = v.toObject();
        const auto id = stop.value("stopId").toString(stop.value("id").toString());
        const auto name = stop.value("name").toString().trimmed();
        if (stop.contains("type") && stop.value("type").toString() != QLatin1String("STOP")) continue;
        if (id.isEmpty() || id.size() > 1024 || name.isEmpty() || seen.contains(id) ||
            !stop.value("lat").isDouble() || !stop.value("lon").isDouble()) continue;
        const QGeoCoordinate coordinate(stop.value("lat").toDouble(), stop.value("lon").toDouble());
        if (!coordinate.isValid()) continue;
        seen.insert(id);
        QStringList modes;
        for (const auto &mode : stop.value("modes").toArray()) {
            const auto normalized = motisMode(mode.toString());
            if (!normalized.isEmpty() && !modes.contains(normalized)) modes.append(normalized);
        }
        // Geocoding provides administrative areas in increasing detail.
        // Keep the most local distinct name and a broader region for disambiguation.
        QString local, region;
        double localLevel = -1, regionLevel = -1;
        for (const auto &value : stop.value("areas").toArray()) {
            const auto area = value.toObject();
            const QString label = area.value("name").toString().trimmed();
            const double level = area.value("adminLevel").toDouble(-1);
            if (label.isEmpty() || label.compare(name,Qt::CaseInsensitive)==0) continue;
            if (level >= 7 && level > localLevel) {
                local = label;
                localLevel = level;
            } else if (level >= 3 && level <= 6 && level > regionLevel) {
                region = label;
                regionLevel = level;
            }
        }
        QStringList localityParts;
        if (!local.isEmpty()) localityParts.append(local);
        if (!region.isEmpty() && region.compare(local,Qt::CaseInsensitive)!=0) localityParts.append(region);
        const QString locality = localityParts.join(", ");
        stops.append(QVariantMap{{"id",id},{"stopId",id},{"name",name},{"locality",locality},{"lat",coordinate.latitude()},
            {"lng",coordinate.longitude()},{"navLat",coordinate.latitude()},{"navLng",coordinate.longitude()},
            {"provider","transitous"},{"category","transitStop"},{"modes",modes}});
        if (stops.size() >= 500) break;
    }
    return stops;
}

QVariantMap ItineraryParser::parseTransitousTrip(const QJsonObject &root, const QString &tripId)
{
    if (tripId.isEmpty()) return {};
    QVariantList stops, segments;
    QVariantMap result;
    bool matched = false;
    for (const auto &value : root.value("legs").toArray()) {
        const auto leg = value.toObject();
        const QString mode = motisMode(leg.value("mode").toString());
        if (mode.isEmpty() || mode == QLatin1String("pedestrian")) continue;
        if (leg.value("tripId").toString() != tripId) continue;
        matched = true;
        if (result.isEmpty()) {
            result["agency"] = leg.value("agencyName").toString();
            const auto bikes = leg.value("bikesAllowed");
            result["bicycleCarriage"] = bikes.isBool() ? (bikes.toBool() ? QStringLiteral("allowed") : QStringLiteral("notAllowed")) : QStringLiteral("unknown");
            const auto wheelchair = leg.value("wheelchairAccessible").toString();
            result["wheelchairAccess"] = wheelchair == QLatin1String("ACCESSIBLE") ? QStringLiteral("accessible") :
                wheelchair == QLatin1String("NOT_ACCESSIBLE") ? QStringLiteral("notAccessible") : QStringLiteral("unknown");
            const auto reservation = leg.value("reservation").toString();
            result["reservationStatus"] = reservation == QLatin1String("NONE") ? QStringLiteral("none") :
                reservation == QLatin1String("REQUIRED") ? QStringLiteral("required") :
                reservation == QLatin1String("OPTIONAL") ? QStringLiteral("optional") : QStringLiteral("unknown");
            result["lineName"] = leg.value("routeShortName").toString();
            result["transportMode"] = mode;
            result["origin"] = leg.value("from").toObject().value("name").toString();
        }
        result["destination"] = leg.value("to").toObject().value("name").toString();
        QJsonArray places;
        places.append(leg.value("from"));
        for (const auto &p : leg.value("intermediateStops").toArray()) places.append(p);
        places.append(leg.value("to"));
        const bool legCancelled = leg.value("cancelled").toBool();
        for (int i = 0; i < places.size(); ++i) {
            const auto place = places.at(i).toObject();
            const QString id = place.value("stopId").toString();
            const QString name = place.value("name").toString();
            if (id.isEmpty() || name.isEmpty()) continue;
            const QTimeZone zone(place.value("tz").toString().toUtf8());
            auto clock = [&zone](const QDateTime &t) -> QString {
                if (!t.isValid()) return {};
                return (zone.isValid() ? t.toTimeZone(zone) : t.toLocalTime()).toString("HH:mm");
            };
            QVariantMap stop{{"stopId",id},{"name",name},{"tripId",leg.value("tripId").toString()},
                {"cancelled",legCancelled || place.value("cancelled").toBool()},
                {"pickupAllowed",place.value("pickupType").toString() != QLatin1String("NOT_ALLOWED")},
                {"dropoffAllowed",place.value("dropoffType").toString() != QLatin1String("NOT_ALLOWED")},
                {"platform",place.value("track").toString(place.value("scheduledTrack").toString())}};
            if (place.value("lat").isDouble() && place.value("lon").isDouble()) {
                const QGeoCoordinate coord(place.value("lat").toDouble(),place.value("lon").toDouble());
                if (coord.isValid()) {
                    stop["lat"] = coord.latitude();
                    stop["lng"] = coord.longitude();
                }
            }
            for (const QString &kind : {QString("arrival"),QString("departure")}) {
                const QString scheduledKey = kind == QLatin1String("arrival") ? "scheduledArrival" : "scheduledDeparture";
                auto scheduled = QDateTime::fromString(place.value(scheduledKey).toString(),Qt::ISODate);
                auto expected = QDateTime::fromString(place.value(kind).toString(),Qt::ISODate);
                if (kind == QLatin1String("departure") && i == 0) {
                    if (!scheduled.isValid()) scheduled = QDateTime::fromString(leg.value("scheduledStartTime").toString(),Qt::ISODate);
                    if (!expected.isValid()) expected = QDateTime::fromString(leg.value("startTime").toString(),Qt::ISODate);
                }
                if (kind == QLatin1String("arrival") && i == places.size()-1) {
                    if (!scheduled.isValid()) scheduled = QDateTime::fromString(leg.value("scheduledEndTime").toString(),Qt::ISODate);
                    if (!expected.isValid()) expected = QDateTime::fromString(leg.value("endTime").toString(),Qt::ISODate);
                }
                const bool live = leg.value("realTime").toBool() && expected.isValid() &&
                    place.value(kind + "TimestampReason").toString() != QLatin1String("NO_RT_DATA");
                const auto shown=live ? expected : scheduled.isValid() ? scheduled : expected;
                stop[kind+"Date"]=shown.isValid() ? (zone.isValid() ? shown.toTimeZone(zone) : shown.toLocalTime()).date().toString(Qt::ISODate) : QString();
                stop[kind + "Scheduled"] = clock(scheduled);
                stop[kind + "Expected"] = live ? clock(expected) : QString();
                stop[kind + "Text"] = clock(live ? expected : scheduled.isValid() ? scheduled : expected);
                stop[kind + "Live"] = live;
            }
            if (stops.size() >= 2000) return {};
            stops.append(stop);
        }
        const auto coordinates = motisGeometry(leg.value("legGeometry").toObject());
        segments.append(QVariantMap{{"coordinates",coordinates},{"transportMode",mode},
            {"lineColor",leg.value("routeColor").toString()}});
    }
    if (!matched || stops.isEmpty()) return {};
    result["tripId"] = tripId;
    result["stops"] = stops;
    result["segments"] = segments;
    return result;
}

QVariantList ItineraryParser::parseTransitousBoard(const QJsonObject &root, bool arrivals)
{
    QVariantList rows;
    for (const auto &v : root.value("stopTimes").toArray()) {
        const auto event = v.toObject();
        const auto place = event.value("place").toObject();
        const QString mode = motisMode(event.value("mode").toString());
        if (mode.isEmpty() || mode == QLatin1String("pedestrian")) continue;
        const auto scheduled = QDateTime::fromString(place.value(arrivals ? "scheduledArrival" : "scheduledDeparture").toString(), Qt::ISODate);
        const auto expected = QDateTime::fromString(place.value(arrivals ? "arrival" : "departure").toString(), Qt::ISODate);
        const bool cancelled = event.value("cancelled").toBool() || event.value("tripCancelled").toBool() || place.value("cancelled").toBool();
        const QString reason = place.value(arrivals ? "arrivalTimestampReason" : "departureTimestampReason").toString();
        const bool live = event.value("realTime").toBool() && expected.isValid() && reason != QLatin1String("NO_RT_DATA");
        const bool restricted = event.value("pickupDropoffType").toString() == QLatin1String("NOT_ALLOWED") ||
            place.value(arrivals ? "dropoffType" : "pickupType").toString() == QLatin1String("NOT_ALLOWED");
        if (restricted && !cancelled) continue;
        const auto shown = live ? expected : scheduled.isValid() ? scheduled : expected;
        if (!shown.isValid()) continue;
        const QTimeZone zone(place.value("tz").toString().toUtf8());
        auto clock = [&zone](const QDateTime &t) -> QString {
            if (!t.isValid()) return {};
            return (zone.isValid() ? t.toTimeZone(zone) : t.toLocalTime()).toString("HH:mm");
        };
        const bool delayKnown = live && scheduled.isValid();
        const qint64 delay = delayKnown ? scheduled.secsTo(expected) : 0;
        QString status = "scheduled";
        if (cancelled) status = "cancelled";
        else if (delayKnown) status = delay >= 60 ? "delayed" : delay <= -60 ? "early" : "onTime";
        else if (live) status = "live";
        QString destination = arrivals ? event.value("tripFrom").toObject().value("name").toString() : event.value("headsign").toString();
        if (destination.isEmpty() && !arrivals) destination = event.value("tripTo").toObject().value("name").toString();
        const QString line = event.value("routeShortName").toString();
        rows.append(QVariantMap{
            {"tripId", event.value("tripId").toString()}, {"serviceId", event.value("displayName").toString()}, {"stopId", place.value("stopId").toString()},
            {"stopName", place.value("name").toString()}, {"transportMode", mode},
            {"lineName", line}, {"headsign", destination}, {"agency", event.value("agencyName").toString()},
            {"lineColor", event.value("routeColor").toString()}, {"lineTextColor", event.value("routeTextColor").toString()},
            {"scheduledMs", scheduled.isValid() ? scheduled.toMSecsSinceEpoch() : qint64(-1)},
            {"scheduledText", clock(scheduled)}, {"expectedText", live ? clock(expected) : QString()},
            {"timeText", clock(shown)}, {"timeMs", shown.toMSecsSinceEpoch()},
            {"localDate",(zone.isValid() ? shown.toTimeZone(zone) : shown.toLocalTime()).date().toString(Qt::ISODate)},
            {"realTime", live}, {"cancelled", cancelled}, {"delayKnown", delayKnown},
            {"delaySeconds", delay}, {"status", status},
            {"platform", place.value("track").toString(place.value("scheduledTrack").toString())},
            {"scheduledPlatform", place.value("scheduledTrack").toString()}
        });
        if (rows.size() >= 100) break;
    }
    return rows;
}

bool ItineraryParser::transitousGuidanceEligible(const QVariantMap &itinerary)
{
    if (itinerary.value("provider").toString() != QLatin1String("transitous") ||
        itinerary.value("mode").toString() != QLatin1String("transit") ||
        itinerary.value("itineraryId").toString().trimmed().isEmpty() ||
        itinerary.value("itineraryId").toString().size() > 8192 ||
        !itinerary.value("geometryComplete").toBool() ||
        !itinerary.value("walkingInstructionsComplete").toBool()) return false;
    const auto legs = itinerary.value("legs").toList();
    bool hasRide = false, previousRide = false;
    qint64 previousEnd = -1;
    for (const auto &value : legs) {
        const auto leg = value.toMap();
        const auto type = leg.value("type").toString();
        const bool ride = type == QLatin1String("transit");
        if ((!ride && type != QLatin1String("pedestrian")) ||
            leg.value("cancelled").toBool() ||
            !leg.value("geometryAvailable").toBool() ||
            (leg.value("stayOnVehicle").toBool() && (!ride || !previousRide))) return false;
        const auto from = leg.value("from").toMap();
        const auto to = leg.value("to").toMap();
        bool startOk = false, endOk = false;
        const qint64 start = from.value("expectedMs").toLongLong(&startOk);
        const qint64 end = to.value("expectedMs").toLongLong(&endOk);
        if (!startOk || !endOk || start <= 0 || end < start || start < previousEnd) return false;
        previousEnd = end;
        const auto geometry = leg.value("coordinates").toList();
        if (geometry.size() < 2) return false;
        for (const auto &point : geometry)
            if (!point.value<QGeoCoordinate>().isValid()) return false;
        if (ride) {
            if (leg.value("tripId").toString().isEmpty() ||
                from.value("stopId").toString().isEmpty() ||
                to.value("stopId").toString().isEmpty()) return false;
            hasRide = true;
        } else {
            const auto actions = leg.value("actions").toList();
            if (!leg.value("walkingInstructionsAvailable").toBool() || actions.size() < 2 ||
                actions.first().toMap().value("action").toString() != QLatin1String("depart") ||
                actions.last().toMap().value("action").toString() != QLatin1String("arrive")) return false;
            int previousOffset = -1;
            for (const auto &value : actions) {
                const auto action = value.toMap();
                bool ok = false;
                const int offset = action.value("offset").toInt(&ok);
                if (!ok || offset < 0 || offset < previousOffset || offset >= geometry.size() ||
                    action.value("instruction").toString().isEmpty()) return false;
                previousOffset = offset;
            }
            if (actions.first().toMap().value("offset").toInt() != 0 ||
                previousOffset != geometry.size() - 1) return false;
        }
        previousRide = ride;
    }
    return hasRide && itinerary.value("coordinates").toList().size() >= 2;
}

QVariantList ItineraryParser::parsePlaces(const QJsonObject &root)
{
    QVariantList out;
    for (const auto &v : root.value(QStringLiteral("items")).toArray()) {
        const QJsonObject o = v.toObject();
        QJsonObject pos = o.value(QStringLiteral("position")).toObject();
        if (pos.isEmpty())
            continue;   // query/category suggestions without a location
        const QJsonArray access = o.value(QStringLiteral("access")).toArray();
        const QJsonObject nav = access.isEmpty() ? pos : access.first().toObject();
        const QJsonObject addr = o.value(QStringLiteral("address")).toObject();
        const QJsonArray cats = o.value(QStringLiteral("categories")).toArray();
        QVariantMap m;
        m[QStringLiteral("id")] = o.value(QStringLiteral("id")).toString();
        m[QStringLiteral("title")] = o.value(QStringLiteral("title")).toString();
        QString label = addr.value(QStringLiteral("label")).toString();
        if (label.startsWith(m.value(QStringLiteral("title")).toString() + QStringLiteral(", ")))
            label = label.mid(m.value(QStringLiteral("title")).toString().size() + 2);
        m[QStringLiteral("address")] = label;
        m[QStringLiteral("resultType")] = o.value(QStringLiteral("resultType")).toString();
        m[QStringLiteral("category")] = cats.isEmpty() ? QString() : cats.first().toObject().value(QStringLiteral("name")).toString();
        m[QStringLiteral("distance")] = o.contains(QStringLiteral("distance")) ? o.value(QStringLiteral("distance")).toInt() : -1;
        m[QStringLiteral("lat")] = pos.value(QStringLiteral("lat")).toDouble();
        m[QStringLiteral("lng")] = pos.value(QStringLiteral("lng")).toDouble();
        m[QStringLiteral("navLat")] = nav.value(QStringLiteral("lat")).toDouble();
        m[QStringLiteral("navLng")] = nav.value(QStringLiteral("lng")).toDouble();
        out.append(m);
    }
    return out;
}

QString ItineraryParser::errorMessage(const QJsonObject &root)
{
    QString msg = root.value(QStringLiteral("title")).toString();
    const QString cause = root.value(QStringLiteral("cause")).toString();
    if (!cause.isEmpty())
        msg += (msg.isEmpty() ? QString() : QStringLiteral(": ")) + cause;
    if (msg.isEmpty())
        msg = root.value(QStringLiteral("error_description")).toString();
    if (msg.isEmpty())
        msg = root.value(QStringLiteral("error")).toString();   // Valhalla
    return msg;
}
