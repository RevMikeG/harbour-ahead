#include "OfflineMapController.h"
#include "OfflineMapCatalog.h"

#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusArgument>

namespace {
const QString Service = QStringLiteral("io.github.rinigus.OSMScoutServer");
const QString Path = QStringLiteral("/io/github/rinigus/OSMScoutServer/manager");
const QString Manager = QStringLiteral("io.github.rinigus.OSMScoutServer.manager");
const QString Properties = QStringLiteral("org.freedesktop.DBus.Properties");
const QStringList Methods{"getAvailableCountries", "getRequestedCountries",
                          "getProvidedCountries", "updatesFound"};
const QStringList Flags{"storageAvailable", "ready", "downloading", "deleting", "missing"};
}

OfflineMapController::OfflineMapController(QObject *parent) : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect(Service, Path, Manager, "downloadProgress", this, SLOT(onProgress(QString)));
    bus.connect(Service, Path, Manager, "errorMessage", this, SLOT(onServerError(QString)));
}

void OfflineMapController::call(const QString &iface, const QString &method,
                                const QVariantList &args, Handler handler)
{
    auto msg = QDBusMessage::createMethodCall(Service, Path, iface, method);
    msg.setArguments(args);
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(msg, 15000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, watcher, handler]() {
        const auto reply = watcher->reply();
        watcher->deleteLater();
        if (reply.type() == QDBusMessage::ErrorMessage) {
            fail(tr("Map manager unavailable (%1). Open OSM Scout Server and use its Map Manager if access is restricted.")
                 .arg(reply.errorName()));
            return;
        }
        handler(reply);
    });
}

void OfflineMapController::fail(const QString &message)
{
    m_busy = false;
    m_available = false;
    m_status.clear();
    m_regions.clear();
    m_progress.clear();
    m_error = message;
    emit changed();
}

void OfflineMapController::refresh()
{
    if (m_busy) return;
    m_busy = true;
    m_error.clear();
    m_replies.clear();
    m_pendingStatus.clear();
    emit changed();
    call(Properties, "GetAll", {Manager}, [this](const QDBusMessage &reply) {
        if (reply.arguments().size() != 1) {
            fail(tr("Unexpected map manager status."));
            return;
        }
        const auto properties = qdbus_cast<QVariantMap>(reply.arguments().first());
        for (const auto &flag : Flags) {
            if (properties.value(flag).type() != QVariant::Bool) {
                fail(tr("Incompatible map manager status."));
                return;
            }
            m_pendingStatus.insert(flag, properties.value(flag));
        }
        readList(0);
    });
}

void OfflineMapController::readList(int index)
{
    if (index == Methods.size()) {
        QVariantList rows;
        if (!OfflineMapCatalog::merge(m_replies.at(0), m_replies.at(1),
                                      m_replies.at(2), m_replies.at(3), rows)) {
            fail(tr("Unsupported map catalogue response."));
            return;
        }
        m_regions = rows;
        m_status = m_pendingStatus;
        if (!m_status.value("downloading").toBool()) m_progress.clear();
        m_available = true;
        m_busy = false;
        emit changed();
        return;
    }
    call(Manager, Methods.at(index), {}, [this, index](const QDBusMessage &reply) {
        if (reply.arguments().size() != 1 || reply.arguments().first().type() != QVariant::String) {
            fail(tr("Incompatible map catalogue."));
            return;
        }
        m_replies.append(reply.arguments().first().toString());
        readList(index + 1);
    });
}

bool OfflineMapController::canChange() const
{
    return m_available && !m_busy && m_status.value("storageAvailable").toBool() &&
            m_status.value("ready").toBool() && !m_status.value("downloading").toBool() &&
            !m_status.value("deleting").toBool();
}

void OfflineMapController::action(const QString &method, const QVariantList &args, bool returnsBool)
{
    if (!canChange()) return;
    m_busy = true;
    m_error.clear();
    emit changed();
    call(Manager, method, args, [this, returnsBool](const QDBusMessage &reply) {
        m_busy = false;
        if (returnsBool && (reply.arguments().size() != 1 ||
                reply.arguments().first().type() != QVariant::Bool ||
                !reply.arguments().first().toBool())) {
            fail(tr("OSM Scout Server did not accept the operation. Refresh to check its status."));
            return;
        }
        // Never assume that an accepted subscription or download has completed.
        refresh();
    });
}

void OfflineMapController::subscribe(const QString &id)
{
    if (!OfflineMapCatalog::validId(id)) return;
    for (const auto &v : m_regions) {
        const auto row = v.toMap();
        if (row.value("id").toString() == id && row.value("provided").toBool() &&
                !row.value("subscribed").toBool() && !row.value("installed").toBool()) {
            action("addCountry", {id}, false);
            return;
        }
    }
}

void OfflineMapController::download()
{
    if (m_status.value("missing").toBool()) action("getCountries", {}, true);
}

void OfflineMapController::checkUpdates()
{
    action("updateProvided", {}, true);
}

void OfflineMapController::applyUpdates()
{
    for (const auto &v : m_regions) {
        if (v.toMap().value("update").toBool()) {
            action("getUpdates", {}, false);
            return;
        }
    }
}

void OfflineMapController::onProgress(const QString &info)
{
    m_progress = info.left(512);
    emit changed();
}

void OfflineMapController::onServerError(const QString &info)
{
    // A server error can also originate from its own GUI, not our call.
    if (!m_available && !m_busy) return;
    m_error = info.left(512);
    emit changed();
}
