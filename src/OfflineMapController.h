#pragma once

#include <QObject>
#include <QNetworkAccessManager>

class OfflineMapController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool checked READ checked NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit OfflineMapController(QObject *parent = nullptr);
    bool busy() const { return m_busy; }
    bool available() const { return m_available; }
    bool checked() const { return m_checked; }
    QString error() const { return m_error; }
    Q_INVOKABLE void refresh();

signals:
    void changed();

private:
    QNetworkAccessManager m_network;
    QString m_error;
    bool m_available = false, m_busy = false, m_checked = false;
};
