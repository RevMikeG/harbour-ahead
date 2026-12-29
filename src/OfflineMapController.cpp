#include "OfflineMapController.h"
#include "OfflineMapStatus.h"
#include "LocalHttpTransport.h"

#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSharedPointer>
#include <QTimer>

OfflineMapController::OfflineMapController(QObject *parent)
    : QObject(parent)
{
    m_network.setProxy(QNetworkProxy::NoProxy);
}

void OfflineMapController::refresh()
{
    if (m_busy) return;
    m_busy = true;
    m_available = false;
    m_error.clear();
    emit changed();

    QNetworkRequest request(OfflineMapStatus::activationUrl());
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
    LocalHttpTransport::configure(m_network);
    auto *reply = m_network.get(request);
    reply->setReadBufferSize(OfflineMapStatus::MaxBytes + 1);
    auto bytes = QSharedPointer<QByteArray>::create();
    auto *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    const auto consume = [reply, bytes]() {
        const qint64 remaining = OfflineMapStatus::MaxBytes + 1 - bytes->size();
        if (remaining > 0) bytes->append(reply->read(remaining));
        if (bytes->size() > OfflineMapStatus::MaxBytes && !reply->isFinished())
            reply->abort();
    };
    connect(reply, &QNetworkReply::readyRead, this, consume);
    connect(reply, &QNetworkReply::finished, this, [this, reply, bytes, timer, consume]() {
        timer->stop();
        consume();
        m_available = reply->error() == QNetworkReply::NoError &&
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200 &&
            OfflineMapStatus::active(*bytes);
        m_checked = true;
        m_busy = false;
        if (!m_available) m_error = tr("Start OSM Scout Server and check that its local HTTP service is enabled.");
        reply->deleteLater();
        emit changed();
    });
    timer->start(8000);
}
