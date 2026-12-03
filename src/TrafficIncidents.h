#pragma once
#include <QObject>
#include <QVariantList>
#include <QPair>
#include <QVector>
#include <QUrl>
#include <QPointer>
#include <QNetworkReply>
#include <QElapsedTimer>
#include <QTimer>
#include <QJsonObject>
class AppSettings;
class HereClient;
class TrafficIncidents : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList incidents READ incidents NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    using Coordinates = QVector<QPair<double,double>>;
    TrafficIncidents(AppSettings *settings, HereClient *client, QObject *parent = nullptr);
    QVariantList incidents() const { return m_items; }
    QString status() const { return m_status; }
    void update(const Coordinates &coords, const QVector<qreal> &distances, qreal progress);
    void clear();
    static QVariantList matchRoute(const QVariantList &items, const Coordinates &coords, const QVector<qreal> &distances, qreal progress);
    static QUrl requestUrl(const QString &key, const Coordinates &coords, const QVector<qreal> &distances, qreal progress);
    static QVariantList parse(const QJsonObject &json);
signals:
    void changed();
private:
    AppSettings *m_settings;
    HereClient *m_client;
    QVariantList m_items;
    QString m_status;
    QElapsedTimer m_lastRequest;
    QTimer m_expiry;
    QPointer<QNetworkReply> m_reply;
    bool m_pending = false;
    quint64 m_generation = 0;
};
