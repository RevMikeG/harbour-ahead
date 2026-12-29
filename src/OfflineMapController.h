#pragma once

#include <QObject>
#include <QVariantMap>
#include <QVariantList>
#include <QStringList>
#include <QDBusMessage>
#include <functional>

class OfflineMapController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList regions READ regions NOTIFY changed)
    Q_PROPERTY(QVariantMap status READ status NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString progress READ progress NOTIFY changed)
public:
    explicit OfflineMapController(QObject *parent = nullptr);
    QVariantList regions() const { return m_regions; }
    QVariantMap status() const { return m_status; }
    bool busy() const { return m_busy; }
    bool available() const { return m_available; }
    QString error() const { return m_error; }
    QString progress() const { return m_progress; }
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void subscribe(const QString &id);
    Q_INVOKABLE void download();
    Q_INVOKABLE void checkUpdates();
    Q_INVOKABLE void applyUpdates();

signals:
    void changed();

private slots:
    void onProgress(const QString &info);
    void onServerError(const QString &info);

private:
    using Handler = std::function<void(const QDBusMessage &)>;
    void call(const QString &iface, const QString &method,
              const QVariantList &args, Handler handler);
    void readList(int index);
    void fail(const QString &message);
    void action(const QString &method, const QVariantList &args, bool returnsBool);
    bool canChange() const;

    QVariantList m_regions;
    QVariantMap m_status, m_pendingStatus;
    QStringList m_replies;
    QString m_error, m_progress;
    bool m_available = false, m_busy = false;
};
