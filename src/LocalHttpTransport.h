#pragma once

#include <QNetworkAccessManager>
#include <QNetworkProxy>

namespace LocalHttpTransport {
// Only call with a dedicated localhost-only network manager. Never change
// the network availability of the online HERE/TomTom or transit managers.
inline void configure(QNetworkAccessManager &manager)
{
    manager.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
#ifndef QT_NO_BEARERMANAGEMENT
    // Qt 5.6 can reject HTTP requests before reaching the loopback interface
    // while no external network is available. Reapply before each request.
    manager.setNetworkAccessible(QNetworkAccessManager::Accessible);
#endif
}
}
