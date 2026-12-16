#include "RailwayJourneyController.h"

RailwayJourneyController::RailwayJourneyController(
    QObject *parent)
    : QObject(parent)
{
}

RailwayJourneyController::~RailwayJourneyController()
{
    cancelSearch();
    cancelJourney();
}

void RailwayJourneyController::setPrivateTransitConfiguration(
    std::function<QUrl()> originProvider,
    OpenTransitClient::CredentialsProvider credentialsProvider)
{
    clearSearch();
    closeJourney();

    m_originProvider = originProvider;

    m_client.setCredentialsProvider(
        credentialsProvider);
}

void RailwayJourneyController::cancelSearch()
{
    ++m_searchGeneration;

    QPointer<QNetworkReply> reply = m_searchReply;

    m_searchReply.clear();

    if (reply)
        reply->abort();
}

void RailwayJourneyController::cancelJourney()
{
    ++m_journeyGeneration;

    QPointer<QNetworkReply> reply = m_journeyReply;

    m_journeyReply.clear();

    if (reply)
        reply->abort();
}

void RailwayJourneyController::clearSearch()
{
    cancelSearch();

    m_results.clear();
    m_searchError.clear();

    m_searchBusy = false;
    m_searchCompleted = false;
    m_truncated = false;

    emit searchChanged();
}

void RailwayJourneyController::search(
    const QString &query,
    const QString &operatingDate)
{
    cancelSearch();

    m_results.clear();
    m_searchError.clear();

    m_searchCompleted = false;
    m_truncated = false;
    m_searchBusy = true;

    const quint64 generation = m_searchGeneration;

    emit searchChanged();

    if (generation != m_searchGeneration)
        return;

    const QUrl origin = m_originProvider
        ? m_originProvider()
        : QUrl();

    if (origin.isEmpty()) {

        m_searchBusy = false;
        m_searchError = tr(
            "Railway information is unavailable");

        emit searchChanged();
        return;
    }

    QPointer<RailwayJourneyController> guard(this);

    const auto reply = m_client.searchRailwayTrains(
        origin,
        query,
        operatingDate,

        [guard, generation](
            bool ok,
            const QVariantMap &result,
            const QString &error)
        {
            if (!guard
                || generation != guard->m_searchGeneration)
                return;

            guard->m_searchReply.clear();
            guard->m_searchBusy = false;

            if (ok) {

                guard->m_results =
                    result.value("results").toList();

                guard->m_truncated =
                    result.value("truncated").toBool();

                guard->m_searchCompleted = true;

            } else {

                guard->m_searchError = error.isEmpty()
                    ? tr("Unable to search for trains")
                    : error;
            }

            emit guard->searchChanged();
        });

    if (generation == m_searchGeneration
        && m_searchBusy) {

        m_searchReply = reply;
    }
}

void RailwayJourneyController::openJourney(
    const QString &trainId,
    const QString &operatingDate)
{
    cancelJourney();

    m_journey.clear();
    m_journeyError.clear();

    m_trainId = trainId.trimmed().toUpper();
    m_operatingDate = operatingDate;

    m_journey = m_cache.load(
        m_trainId, m_operatingDate);

    m_cachedJourney = !m_journey.isEmpty();

    requestJourney();
}

void RailwayJourneyController::refreshJourney()
{
    if (m_trainId.isEmpty() || m_journeyBusy)
        return;

    cancelJourney();

    requestJourney();
}

void RailwayJourneyController::requestJourney()
{
    m_journeyError.clear();
    m_journeyBusy = true;

    const quint64 generation = m_journeyGeneration;

    emit journeyChanged();

    if (generation != m_journeyGeneration)
        return;

    const QUrl origin = m_originProvider
        ? m_originProvider()
        : QUrl();

    if (origin.isEmpty()) {

        m_journeyBusy = false;
        m_journeyError = tr(
            "Railway information is unavailable");

        emit journeyChanged();
        return;
    }

    QPointer<RailwayJourneyController> guard(this);

    const auto reply = m_client.fetchRailwayJourney(
        origin,
        m_trainId,
        m_operatingDate,

        [guard, generation](
            bool ok,
            const QVariantMap &result,
            const QString &error)
        {
            if (!guard
                || generation != guard->m_journeyGeneration)
                return;

            guard->m_journeyReply.clear();
            guard->m_journeyBusy = false;

            if (ok) {

                guard->m_journey = result;

                guard->m_cachedJourney = false;

                const bool saved =
                    guard->m_cache.store(result);

                if (saved)
                    emit guard->cacheChanged();


            } else {

                guard->m_journeyError = error.isEmpty()
                    ? tr("Unable to retrieve train journey")
                    : error;
            }

            emit guard->journeyChanged();
        });

    if (generation == m_journeyGeneration
        && m_journeyBusy) {

        m_journeyReply = reply;
    }
}

void RailwayJourneyController::closeJourney()
{
    cancelJourney();

    m_journey.clear();
    m_cachedJourney = false;
    m_journeyError.clear();

    m_trainId.clear();
    m_operatingDate.clear();

    m_journeyBusy = false;

    emit journeyChanged();
}


void RailwayJourneyController::clearJourneyCache()
{
    m_cache.clear();
    emit cacheChanged();
}
