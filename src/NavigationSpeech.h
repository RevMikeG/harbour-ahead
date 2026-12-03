#ifndef NAVIGATIONSPEECH_H
#define NAVIGATIONSPEECH_H
#include <QObject>
#include <QString>
#include <QByteArray>
#include <QFutureWatcher>
#include <QTemporaryDir>
#include <QSoundEffect>

class NavigationSpeech : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
public:
    explicit NavigationSpeech(QObject *parent = nullptr);
    ~NavigationSpeech() override;
    bool available() const { return m_available; }
    Q_INVOKABLE void say(const QString &text, const QString &language);
    Q_INVOKABLE void stop();
    Q_INVOKABLE bool sayIfIdle(const QString &text, const QString &language);
private:
    void startPending();
    void completed();
    QTemporaryDir m_temp;
    QSoundEffect m_player;
    QFutureWatcher<QByteArray> m_worker;
    QString m_voices, m_text, m_language, m_wavePath;
    bool m_available = false;
    bool m_busy = false;
    quint64 m_generation = 0, m_runningGeneration = 0;
};
#endif
