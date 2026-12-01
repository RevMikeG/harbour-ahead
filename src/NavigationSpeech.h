#ifndef NAVIGATIONSPEECH_H
#define NAVIGATIONSPEECH_H
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTemporaryDir>
#include <QMediaPlayer>
class NavigationSpeech : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
public:
    explicit NavigationSpeech(QObject *parent = nullptr);
    ~NavigationSpeech() override;
    bool available() const { return !m_engine.isEmpty(); }
    Q_INVOKABLE void say(const QString &text, const QString &language);
    Q_INVOKABLE void stop();
private:
    void startPending();
    QProcess m_process;
    QString m_engine, m_text, m_language;
    QTemporaryDir m_temp;
    QMediaPlayer m_player;
    bool m_pico = false;
    bool m_discard = false;
    QString m_wave;
};
#endif
