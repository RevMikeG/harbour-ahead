#pragma once
#include <QObject>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGeoCoordinate>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <cmath>

class ScoutMatcher : public QObject {
    Q_OBJECT
public:
    explicit ScoutMatcher(QObject *parent = nullptr) : QObject(parent) { clock.start(); }
    Q_INVOKABLE void reset() {
        ++generation;
        cached = QJsonObject();
        retryAfter = 0;
        if (session) {
            auto msg = message("Stop");
            msg << 1;
            QDBusConnection::sessionBus().asyncCall(msg, 1000);
            session = false;
        }
    }
    Q_INVOKABLE void update(double lat, double lng, double accuracy, double heading) {
        if (pending || clock.elapsed() < retryAfter || accuracy < 0 || accuracy > 35) return;
        auto msg = message("Update");
        msg << 1 << lat << lng << accuracy;
        pending = true;
        session = true;
        const auto gen = generation;
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 1500), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                [this, gen, lat, lng, heading, accuracy](QDBusPendingCallWatcher *w) {
            QDBusPendingReply<QString> reply = *w;
            w->deleteLater();
            pending = false;
            if (gen != generation) return;
            if (reply.isError()) {
                cached = QJsonObject();
                retryAfter = clock.elapsed() + 10000;
                return;
            }
            const auto doc = QJsonDocument::fromJson(reply.value().toUtf8());
            if (!doc.isObject()) { cached = QJsonObject(); return; }
            const auto delta = doc.object();
            for (auto it = delta.begin(); it != delta.end(); ++it) cached[it.key()] = it.value();
            const auto la = cached.value(QStringLiteral("latitude"));
            const auto lo = cached.value(QStringLiteral("longitude"));
            if (!la.isDouble() || !lo.isDouble()) return;
            const QGeoCoordinate raw(lat, lng), matched(la.toDouble(), lo.toDouble());
            if (!matched.isValid() || raw.distanceTo(matched) > qBound(12.0, accuracy * 1.5, 35.0)) return;
            double direction = heading;
            const auto valid = cached.value(QStringLiteral("direction_valid"));
            const auto dir = cached.value(QStringLiteral("direction"));
            if ((valid.toInt() == 1 || valid.toBool()) && dir.isDouble()
                && dir.toDouble() >= 0 && dir.toDouble() <= 360) {
                const double d = dir.toDouble();
                if (heading >= 0 && std::abs(std::remainder(d - heading, 360.0)) > 60) return;
                direction = d;
            }
            emit matchedFix(lat, lng, matched.latitude(), matched.longitude(), direction);
        });
    }
signals:
    void matchedFix(double rawLat, double rawLng, double lat, double lng, double heading);
private:
    static QDBusMessage message(const char *method) {
        return QDBusMessage::createMethodCall(QStringLiteral("io.github.rinigus.OSMScoutServer"),
            QStringLiteral("/io/github/rinigus/OSMScoutServer/mapmatching"),
            QStringLiteral("io.github.rinigus.OSMScoutServer.mapmatching"), QString::fromLatin1(method));
    }
    QElapsedTimer clock;
    QJsonObject cached;
    qint64 retryAfter = 0;
    unsigned generation = 0;
    bool pending = false, session = false;
};
