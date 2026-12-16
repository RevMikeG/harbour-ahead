#include "RailwayJourneyCache.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

RailwayJourneyCache::RailwayJourneyCache(
    const QString &directory)
    : m_directory(directory)
{
    if (m_directory.isEmpty()) {

        const QString base =
            QStandardPaths::writableLocation(
                QStandardPaths::CacheLocation);

        if (!base.isEmpty())
            m_directory = QDir(base).filePath(
                "railway-journeys");
    }
}

QString RailwayJourneyCache::filePath(
    const QString &trainId,
    const QString &operatingDate) const
{
    if (m_directory.isEmpty())
        return QString();

    static const QRegularExpression identity(
        "^[A-Z0-9]{10}$");

    const QDate date = QDate::fromString(
        operatingDate, Qt::ISODate);

    if (!identity.match(trainId).hasMatch()
        || !date.isValid()
        || date.toString(Qt::ISODate) != operatingDate)
        return QString();

    return QDir(m_directory).filePath(
        operatingDate + "_" + trainId + ".json");
}

QVariantMap RailwayJourneyCache::readFile(
    const QString &path) const
{
    if (path.isEmpty())
        return {};

    QFileInfo info(path);

    if (!info.isFile()
        || info.isSymLink()
        || info.size() > MaximumFileBytes)
        return {};

    if (info.lastModified().toUTC()
        < QDateTime::currentDateTimeUtc()
            .addDays(-RetentionDays))
        return {};

    QFile file(path);

    if (!file.open(QIODevice::ReadOnly))
        return {};

    QJsonParseError error;

    const auto document = QJsonDocument::fromJson(
        file.read(MaximumFileBytes + 1), &error);

    if (error.error != QJsonParseError::NoError
        || !document.isObject())
        return {};

    const QVariantMap result =
        document.toVariant().toMap();

    if (result.value("schema_version").toInt() != 1
        || !result.value("experimental").toBool()
        || result.value("status").toString()
            != "journey_candidate"
        || result.value("timing_points").toList().isEmpty()
        || result.value("timing_points").toList().size() > 2000)
        return {};

    const QString expected = filePath(
        result.value("train_id").toString(),
        result.value("operating_date").toString());

    if (expected != path)
        return {};

    return result;
}

QVariantMap RailwayJourneyCache::load(
    const QString &trainId,
    const QString &operatingDate) const
{
    return readFile(
        filePath(trainId, operatingDate));
}

bool RailwayJourneyCache::store(
    const QVariantMap &journey)
{
    const QString path = filePath(
        journey.value("train_id").toString(),
        journey.value("operating_date").toString());

    if (path.isEmpty()
        || journey.value("schema_version").toInt() != 1
        || !journey.value("experimental").toBool()
        || journey.value("status").toString()
            != "journey_candidate"
        || journey.value("timing_points").toList().isEmpty()
        || journey.value("timing_points").toList().size() > 2000)
        return false;

    const QByteArray data =
        QJsonDocument::fromVariant(journey)
            .toJson(QJsonDocument::Compact);

    if (data.isEmpty()
        || data.size() > MaximumFileBytes)
        return false;

    if (!QDir().mkpath(m_directory))
        return false;

    QSaveFile file(path);

    if (!file.open(QIODevice::WriteOnly))
        return false;

    file.setPermissions(
        QFileDevice::ReadOwner
        | QFileDevice::WriteOwner);

    if (file.write(data) != data.size()) {

        file.cancelWriting();
        return false;
    }

    if (!file.commit())
        return false;

    prune();

    return true;
}

QVariantList RailwayJourneyCache::recentJourneys() const
{
    QVariantList results;

    if (m_directory.isEmpty())
        return results;

    const auto files = QDir(m_directory).entryInfoList(
        QStringList() << "*.json",
        QDir::Files | QDir::NoSymLinks,
        QDir::Time);

    for (const QFileInfo &file : files) {

        const QVariantMap journey =
            readFile(file.absoluteFilePath());

        if (journey.isEmpty())
            continue;

        QVariantMap item;

        item["train_id"] = journey.value("train_id");
        item["train_uid"] = journey.value("train_uid");
        item["reporting_number"] =
            journey.value("reporting_id").toString().left(4);

        item["operating_date"] =
            journey.value("operating_date");

        QVariantMap origin =
            journey.value("origin").toMap();

        QVariantMap destination =
            journey.value("destination").toMap();

        if (origin.isEmpty())
            origin["name"] = journey.value("origin_tiploc");

        if (destination.isEmpty())
            destination["name"] =
                journey.value("destination_tiploc");

        item["origin"] = origin;
        item["destination"] = destination;
        item["cached"] = true;

        const QVariantList points =
            journey.value("timing_points").toList();

        if (!points.isEmpty()) {

            const QVariantMap first =
                points.first().toMap();

            const QVariantMap last =
                points.last().toMap();

            item["scheduled_departure"] =
                first.value("public_departure").toString().isEmpty()
                    ? first.value("departure")
                    : first.value("public_departure");

            item["scheduled_arrival"] =
                last.value("public_arrival").toString().isEmpty()
                    ? last.value("arrival")
                    : last.value("public_arrival");
        }

        results.append(item);

        if (results.size() >= MaximumJourneys)
            break;
    }

    return results;
}

void RailwayJourneyCache::prune()
{
    if (m_directory.isEmpty())
        return;

    const auto files = QDir(m_directory).entryInfoList(
        QStringList() << "*.json",
        QDir::Files | QDir::NoSymLinks,
        QDir::Time);

    int retained = 0;

    for (const QFileInfo &file : files) {

        if (retained >= MaximumJourneys
            || readFile(file.absoluteFilePath()).isEmpty()) {

            QFile::remove(file.absoluteFilePath());

        } else {
            ++retained;
        }
    }
}

void RailwayJourneyCache::clear()
{
    if (m_directory.isEmpty())
        return;

    const auto files = QDir(m_directory).entryInfoList(
        QStringList() << "*.json",
        QDir::Files | QDir::NoSymLinks);

    for (const QFileInfo &file : files)
        QFile::remove(file.absoluteFilePath());
}
