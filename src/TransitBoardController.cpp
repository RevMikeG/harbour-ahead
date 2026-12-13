#include "TransitBoardController.h"
#include "ItineraryParser.h"
#include <QDateTime>
#include <QSettings>

TransitBoardController::TransitBoardController(QObject *parent) : QObject(parent)
{
    m_serviceRetry.setSingleShot(true);
    connect(&m_serviceRetry,&QTimer::timeout,this,&TransitBoardController::fetchService);
    m_boardRetry.setSingleShot(true);
    connect(&m_boardRetry,&QTimer::timeout,this,&TransitBoardController::fetchBoard);
    const auto saved = QSettings().value("transit/favouriteStops").toList();
    for (const auto &entry : saved) {
        const auto stop = entry.toMap();
        const QString id = stop.value("stopId").toString();
        if (id.isEmpty() || id.size()>1024 || stop.value("name").toString().isEmpty() || isFavourite(id)) continue;
        if (m_favourites.size() >= 100) break;
        m_favourites.append(stop);
    }
}

bool TransitBoardController::isFavourite(const QString &stopId) const
{
    if (stopId.isEmpty()) return false;
    for (const auto &entry : m_favourites)
        if (entry.toMap().value("stopId").toString() == stopId) return true;
    return false;
}

bool TransitBoardController::selectedFavourite() const
{
    return isFavourite(m_stop.value("stopId").toString());
}

void TransitBoardController::toggleFavourite(const QVariantMap &stop)
{
    const QString id = stop.value("stopId").toString();
    const QString name = stop.value("name").toString().trimmed();
    if (id.trimmed().isEmpty() || id.size()>1024 || name.isEmpty()) return;
    for (int i=0; i<m_favourites.size(); ++i) {
        if (m_favourites.at(i).toMap().value("stopId").toString() == id) {
            m_favourites.removeAt(i);
            QSettings().setValue("transit/favouriteStops",m_favourites);
            emit favouritesChanged();
            return;
        }
    }
    if (m_favourites.size()>=100) return;
    QVariantMap saved;
    for (const QString &key : {QString("stopId"),QString("name"),QString("modes"),QString("lat"),QString("lng"),QString("locality"),QString("provider"),QString("category")})
        if (stop.contains(key)) saved[key]=stop.value(key);
    m_favourites.append(saved);
    QSettings().setValue("transit/favouriteStops",m_favourites);
    emit favouritesChanged();
}

void TransitBoardController::openService(const QVariantMap &service)
{
    closeService();
    m_service = service;
    refreshService();
}

void TransitBoardController::refreshService()
{
    if (m_serviceBusy || m_service.isEmpty()) return;
    m_serviceBusy = true;
    m_serviceError.clear();
    emit serviceChanged();
    fetchService();
}

void TransitBoardController::fetchService()
{
    if (m_service.isEmpty()) return;
    const QString id = m_service.value("tripId").toString();
    const auto url = TransitousClient::tripUrl(id);
    if (url.isEmpty()) {
        m_serviceBusy = false;
        m_serviceError = tr("Service details are unavailable.");
        emit serviceChanged();
        return;
    }
    const int wait = m_serviceClient.requestWaitMs();
    if (wait > 0) {
        if (wait <= 5000) m_serviceRetry.start(wait+50);
        else {
            m_serviceBusy = false;
            m_serviceError = tr("Service updates temporarily limited. Please try again later.");
            emit serviceChanged();
        }
        return;
    }
    const auto generation = ++m_serviceGeneration;
    m_serviceReply = m_serviceClient.plan(url, [this,generation,id](bool ok, const QJsonObject &json, const QString &error) {
        if (generation != m_serviceGeneration) return;
        m_serviceBusy = false;
        const auto details = ok ? ItineraryParser::parseTransitousTrip(json,id) : QVariantMap();
        if (!details.isEmpty()) m_serviceDetails = details;
        m_serviceError = !ok ? error : details.isEmpty() ? tr("No calling points available for this service.") : QString();
        emit serviceChanged();
    });
}

void TransitBoardController::closeService()
{
    ++m_serviceGeneration;
    m_serviceRetry.stop();
    if (m_serviceReply) m_serviceReply->abort();
    m_serviceReply.clear();
    m_serviceBusy = false;
    m_service.clear();
    m_serviceDetails.clear();
    m_serviceError.clear();
    emit serviceChanged();
}

void TransitBoardController::searchStops(const QString &text)
{
    if (m_searchBusy) return;
    const auto url = TransitousClient::stopSearchUrl(text);
    m_searchResults.clear();
    if (url.isEmpty()) {
        m_searchError = tr("Enter at least two characters (maximum 120).");
        emit searchChanged();
        return;
    }
    m_searchBusy = true;
    m_searchError.clear();
    emit searchChanged();
    m_searchClient.plan(url, [this](bool ok, const QJsonObject &json, const QString &error) {
        m_searchBusy = false;
        m_searchResults = ok ? ItineraryParser::parseTransitousStops(json) : QVariantList();
        m_searchError = ok ? QString() : error;
        emit searchChanged();
    });
}

void TransitBoardController::loadStops(double south, double west, double north, double east)
{
    if (m_stopsBusy) return;
    const auto url = TransitousClient::stopsUrl(QGeoCoordinate(south,west), QGeoCoordinate(north,east));
    if (url.isEmpty()) {
        clearStops();
        m_stopsError = tr("Zoom in to see public transport stops.");
        emit stopsChanged();
        return;
    }
    const auto generation = ++m_stopGeneration;
    m_stopsBusy = true;
    m_stopsError.clear();
    emit stopsChanged();
    m_mapClient.plan(url, [this,generation](bool ok, const QJsonObject &json, const QString &error) {
        if (generation != m_stopGeneration) return;
        m_stopsBusy = false;
        m_stops = ok ? ItineraryParser::parseTransitousStops(json) : QVariantList();
        m_stopsError = ok ? QString() : error;
        emit stopsChanged();
    });
}

void TransitBoardController::clearStops()
{
    ++m_stopGeneration;
    m_stopsBusy = false;
    m_stops.clear();
    m_stopsError.clear();
    emit stopsChanged();
}

void TransitBoardController::openBoard(const QVariantMap &stop, bool arrivals)
{
    if (m_boardBusy) return;
    if (TransitousClient::boardUrl(stop.value("stopId").toString(), arrivals).isEmpty()) return;
    m_stop = stop;
    emit favouritesChanged();
    m_arrivals = arrivals;
    m_rows.clear();
    m_updatedText.clear();
    m_boardUpdatedMs = 0;
    m_pageCursor.clear(); m_requestedCursor.clear();
    m_previousCursor.clear(); m_nextCursor.clear();
    refreshBoard();
}

void TransitBoardController::refreshBoard()
{
    requestPage(m_pageCursor);
}

void TransitBoardController::earlierBoard()
{
    if (!m_previousCursor.isEmpty()) requestPage(m_previousCursor);
}

void TransitBoardController::laterBoard()
{
    if (!m_nextCursor.isEmpty()) requestPage(m_nextCursor);
}

void TransitBoardController::currentBoard()
{
    requestPage(QString());
}

void TransitBoardController::requestPage(const QString &cursor)
{
    if (m_boardBusy || m_stop.isEmpty()) return;
    m_requestedCursor = cursor;
    m_boardBusy = true;
    m_boardError.clear();
    emit boardChanged();
    fetchBoard();
}

void TransitBoardController::setBoardForeground(bool foreground)
{
    m_boardForeground = foreground;
    if (!foreground && m_boardRetry.isActive()) {
        m_boardRetry.stop();
        m_boardBusy = false;
        emit boardChanged();
    }
}

void TransitBoardController::refreshBoardIfStale()
{
    if (m_boardForeground && currentPage() && !m_boardBusy && !m_stop.isEmpty() &&
        (m_boardUpdatedMs == 0 || QDateTime::currentMSecsSinceEpoch()-m_boardUpdatedMs >= 60000))
        refreshBoard();
}

void TransitBoardController::fetchBoard()
{
    if (m_stop.isEmpty()) return;
    const auto url = TransitousClient::boardUrl(m_stop.value("stopId").toString(), m_arrivals,20,m_requestedCursor);
    if (url.isEmpty()) { m_boardBusy = false; emit boardChanged(); return; }
    const int wait = m_boardClient.requestWaitMs();
    if (wait > 0) {
        if (wait > 5000) {
            m_boardBusy = false;
            m_boardError = tr("Timetable updates temporarily limited. Please try again later.");
            emit boardChanged();
        } else {
            m_boardRetry.start(wait+50);
        }
        return;
    }
    const auto generation = ++m_boardGeneration;
    const bool arrivals = m_arrivals;
    const QString cursor = m_requestedCursor;
    m_boardReply = m_boardClient.plan(url, [this,generation,arrivals,cursor](bool ok, const QJsonObject &json, const QString &error) {
        if (generation != m_boardGeneration) return;
        m_boardBusy = false;
        if (ok) {
            m_rows = ItineraryParser::parseTransitousBoard(json, arrivals);
            m_pageCursor = cursor;
            m_previousCursor = json.value("previousPageCursor").toString();
            m_nextCursor = json.value("nextPageCursor").toString();
            m_updatedText = QDateTime::currentDateTime().toString("HH:mm");
            m_boardUpdatedMs = QDateTime::currentMSecsSinceEpoch();
        }
        m_boardError = ok ? QString() : error;
        emit boardChanged();
    });
}

void TransitBoardController::closeBoard()
{
    closeService();
    ++m_boardGeneration;
    m_boardRetry.stop();
    if (m_boardReply) m_boardReply->abort();
    m_boardReply.clear();
    m_boardForeground = false;
    m_boardUpdatedMs = 0;
    m_boardBusy = false;
    m_stop.clear();
    m_pageCursor.clear(); m_requestedCursor.clear();
    m_previousCursor.clear(); m_nextCursor.clear();
    emit favouritesChanged();
    m_rows.clear();
    m_boardError.clear();
    m_updatedText.clear();
    emit boardChanged();
}
