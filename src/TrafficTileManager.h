#ifndef TRAFFICTILEMANAGER_H
#define TRAFFICTILEMANAGER_H

#include <QObject>
#include <QTcpServer>
#include <QNetworkAccessManager>
#include <QString>

class AppSettings;
class QTcpSocket;

// In-process, token-protected loopback gateway. No tile persistence.
class TrafficTileManager : public QObject
{
    Q_OBJECT
public:
    explicit TrafficTileManager(AppSettings *settings, bool enabled, QObject *parent = nullptr);
    QString tileUrl(bool night) const;
    QString provider() const { return m_provider; }

signals:
    void providerChanged();

private:
    void refreshProvider();
    void acceptConnections();
    void handleRequest(QTcpSocket *socket, const QByteArray &header);
    void respond(QTcpSocket *socket, int status, const QByteArray &body = {});
    AppSettings *m_settings;
    QTcpServer m_server;
    QNetworkAccessManager m_network;
    QString m_token;
    QString m_provider;
    int m_connections = 0;
    int m_inFlight = 0;
};

#endif
