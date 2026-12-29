#pragma once

#include "RoutePoiSearch.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QTimer>

class RoutePoiController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QVariantList results READ results NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(double sectionStart READ sectionStart NOTIFY changed)
    Q_PROPERTY(double sectionEnd READ sectionEnd NOTIFY changed)
    Q_PROPERTY(double routeLength READ routeLength NOTIFY changed)
public:
    explicit RoutePoiController(QObject *parent = nullptr);
    bool busy() const { return m_busy; }
    QVariantList results() const { return m_results; }
    QString message() const { return m_message; }
    double sectionStart() const { return m_section.start; }
    double sectionEnd() const { return m_section.end; }
    double routeLength() const { return m_section.length; }
    Q_INVOKABLE void search(const QVariantList &coordinates, const QString &category, double start);
    Q_INVOKABLE void cancel();
signals:
    void changed();
private:
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    int m_generation = 0;
    bool m_busy = false;
    RoutePoiSearch::Section m_section;
    QString m_message;
    QVariantList m_results;
};
