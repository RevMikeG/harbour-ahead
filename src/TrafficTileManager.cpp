#include "TrafficTileManager.h"
#include "AppSettings.h"
#include "HereUrls.h"

#include <QHostAddress>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QNetworkProxy>
#include <QPointer>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QTimer>
#include <QUuid>
#include <QVariant>
#include <QUrl>

namespace {
constexpr int maxHeader = 8192;
constexpr int maxTile = 2 * 1024 * 1024;
constexpr int maxConnections = 64;
constexpr int maxInFlight = 24;
}

TrafficTileManager::TrafficTileManager(AppSettings *settings, bool enabled, QObject *parent)
    : QObject(parent), m_settings(settings),
      m_token(QUuid::createUuid().toString().remove(QLatin1Char('{')).remove(QLatin1Char('}')))
{
    if (!enabled) return;
    m_server.setProxy(QNetworkProxy::NoProxy);
    m_server.setMaxPendingConnections(maxConnections);
    connect(&m_server, &QTcpServer::newConnection, this, &TrafficTileManager::acceptConnections);
    if (!m_server.listen(QHostAddress::LocalHost, 0)) {
        qWarning("Ahead traffic gateway: loopback listen failed; overlay disabled");
        return;
    }
    connect(settings, &AppSettings::apiUsageChanged, this, &TrafficTileManager::refreshProvider);
    connect(settings, &AppSettings::hereApiKeyChanged, this, &TrafficTileManager::refreshProvider);
    connect(settings, &AppSettings::tomtomApiKeyChanged, this, &TrafficTileManager::refreshProvider);
    connect(settings, &AppSettings::drivingProviderChanged, this, &TrafficTileManager::refreshProvider);
    refreshProvider();
}

void TrafficTileManager::refreshProvider()
{
    const QString next = m_server.isListening() ? m_settings->trafficOverlayProvider() : QString();
    if (next == m_provider) return;
    m_provider = next;
    emit providerChanged();
}

QString TrafficTileManager::tileUrl(bool night) const
{
    if (m_provider.isEmpty() || !m_server.isListening()) return {};
    return QStringLiteral("http://127.0.0.1:%1/%2/%3/%4/{z}/{x}/{y}.png")
        .arg(m_server.serverPort()).arg(m_token, m_provider, night ? QStringLiteral("night") : QStringLiteral("day"));
}

void TrafficTileManager::respond(QTcpSocket *socket, int status, const QByteArray &body)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState) return;
    const QByteArray reason = status == 200 ? "OK" : status == 400 ? "Bad Request" :
        status == 404 ? "Not Found" : status == 502 ? "Bad Gateway" : "Service Unavailable";
    QByteArray response = "HTTP/1.1 " + QByteArray::number(status) + " " + reason +
        "\r\nConnection: close\r\nCache-Control: no-store, no-cache, max-age=0\r\n"
        "Content-Type: image/png\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n";
    socket->write(response);
    if (!body.isEmpty()) socket->write(body);
    socket->disconnectFromHost();
}

void TrafficTileManager::acceptConnections()
{
    while (m_server.hasPendingConnections()) {
        auto *socket = m_server.nextPendingConnection();
        if (!socket) continue;
        if (m_connections >= maxConnections) {
            socket->abort();
            socket->deleteLater();
            continue;
        }
        ++m_connections;
        socket->setReadBufferSize(maxHeader + 1);
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QObject::destroyed, this, [this]() { --m_connections; });
        QTimer::singleShot(20000, socket, [socket]() { socket->abort(); });
        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            if (socket->property("handled").toBool()) {
                socket->readAll();
                return;
            }
            const QByteArray header = socket->peek(maxHeader + 1);
            if (header.size() > maxHeader) {
                socket->setProperty("handled", true);
                respond(socket, 400);
                return;
            }
            const int end = header.indexOf("\r\n\r\n");
            if (end < 0) return;
            socket->setProperty("handled", true);
            socket->readAll();
            handleRequest(socket, header.left(end));
        });
    }
}

void TrafficTileManager::handleRequest(QTcpSocket *socket, const QByteArray &header)
{
    const auto first = header.left(header.indexOf("\r\n")).split(' ');
    if (first.size() != 3 || first[0] != "GET" ||
        (first[2] != "HTTP/1.1" && first[2] != "HTTP/1.0")) {
        respond(socket, 400); return;
    }
    const QString target = QString::fromLatin1(first[1]);
    const QString prefix = QLatin1Char('/') + m_token + QLatin1Char('/');
    if (!target.startsWith(prefix)) { respond(socket, 404); return; }
    static const QRegularExpression pattern(QStringLiteral("^(tomtom|here)/(day|night)/([0-9]{1,2})/([0-9]{1,8})/([0-9]{1,8})\\.png$"));
    const auto match = pattern.match(target.mid(prefix.size()));
    if (!match.hasMatch()) { respond(socket, 400); return; }
    const QString provider = match.captured(1);
    const int z = match.captured(3).toInt(), x = match.captured(4).toInt(), y = match.captured(5).toInt();
    if (z < 8 || z > 14 || x >= (1 << z) || y >= (1 << z)) {
        respond(socket, 400); return;
    }
    if (!m_settings->traffic() || provider != m_provider || m_inFlight >= maxInFlight) {
        respond(socket, 503); return;
    }
    const bool night = match.captured(2) == QLatin1String("night");
    QString upstream = HereUrls::selectedTrafficTiles(provider, m_settings->hereApiKey(), m_settings->tomtomApiKey(), night);
    if (upstream.isEmpty()) { respond(socket, 503); return; }
    upstream.replace(QStringLiteral("{z}"), QString::number(z));
    upstream.replace(QStringLiteral("{x}"), QString::number(x));
    upstream.replace(QStringLiteral("{y}"), QString::number(y));
    const QUrl url(upstream);
    if (!url.isValid() || url.scheme() != QLatin1String("https") ||
        (url.host() != QLatin1String("api.tomtom.com") && url.host() != QLatin1String("traffic.maps.hereapi.com"))) {
        respond(socket, 502); return;
    }
    // Persist before issuing the request, including failures/retries. A provider
    // change may occur here; this reserved final request still belongs to the old provider.
    if (!m_settings->reserveTrafficTile(provider)) { respond(socket, 503); return; }
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "harbour-ahead traffic");
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    auto *reply = m_network.get(request);
    ++m_inFlight;
    reply->setReadBufferSize(maxTile + 1);
    const QPointer<QTcpSocket> client(socket);
    connect(socket, &QTcpSocket::disconnected, reply, &QNetworkReply::abort);
    QTimer::singleShot(15000, reply, [reply]() { if (reply->isRunning()) reply->abort(); });
    connect(reply, &QNetworkReply::readyRead, this, [reply]() {
        if (reply->bytesAvailable() > maxTile) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, client]() {
        --m_inFlight;
        const QByteArray body = reply->readAll();
        const bool ok = reply->error() == QNetworkReply::NoError &&
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200 &&
            body.size() <= maxTile && body.startsWith(QByteArray::fromHex("89504e470d0a1a0a"));
        if (client) respond(client.data(), ok ? 200 : 502, ok ? body : QByteArray());
        reply->deleteLater();
    });
}
