#include "TransitBoardController.h"
#include "ItineraryParser.h"
#include <QDateTime>

TransitBoardController::TransitBoardController(QObject *parent) : QObject(parent)
{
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
    const QString id = m_service.value("tripId").toString();
    const auto url = TransitousClient::tripUrl(id);
    if (url.isEmpty()) {
        m_serviceError = tr("Service details are unavailable.");
        emit serviceChanged();
        return;
    }
    const auto generation = ++m_serviceGeneration;
    m_serviceBusy = true;
    m_serviceError.clear();
    emit serviceChanged();
    m_serviceClient.plan(url, [this,generation,id](bool ok, const QJsonObject &json, const QString &error) {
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
    m_arrivals = arrivals;
    m_rows.clear();
    m_updatedText.clear();
    refreshBoard();
}

void TransitBoardController::refreshBoard()
{
    if (m_boardBusy || m_stop.isEmpty()) return;
    const auto url = TransitousClient::boardUrl(m_stop.value("stopId").toString(), m_arrivals);
    if (url.isEmpty()) return;
    const auto generation = ++m_boardGeneration;
    m_boardBusy = true;
    m_boardError.clear();
    emit boardChanged();
    const bool arrivals = m_arrivals;
    m_boardClient.plan(url, [this,generation,arrivals](bool ok, const QJsonObject &json, const QString &error) {
        if (generation != m_boardGeneration) return;
        m_boardBusy = false;
        if (ok) {
            m_rows = ItineraryParser::parseTransitousBoard(json, arrivals);
            m_updatedText = QDateTime::currentDateTime().toString("HH:mm");
        }
        m_boardError = ok ? QString() : error;
        emit boardChanged();
    });
}

void TransitBoardController::closeBoard()
{
    closeService();
    ++m_boardGeneration;
    m_boardBusy = false;
    m_stop.clear();
    m_rows.clear();
    m_boardError.clear();
    m_updatedText.clear();
    emit boardChanged();
}
