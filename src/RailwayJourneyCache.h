#ifndef RAILWAYJOURNEYCACHE_H
#define RAILWAYJOURNEYCACHE_H

#include <QString>
#include <QVariantMap>
#include <QVariantList>

class RailwayJourneyCache
{
public:

    explicit RailwayJourneyCache(
        const QString &directory = QString());

    QVariantMap load(
        const QString &trainId,
        const QString &operatingDate) const;

    bool store(const QVariantMap &journey);

    QVariantList recentJourneys() const;

    void prune();
    void clear();

private:

    QString filePath(
        const QString &trainId,
        const QString &operatingDate) const;

    QVariantMap readFile(
        const QString &path) const;

    QString m_directory;

    enum {
        MaximumJourneys = 50,
        MaximumFileBytes = 4 * 1024 * 1024,
        RetentionDays = 7
    };
};

#endif
