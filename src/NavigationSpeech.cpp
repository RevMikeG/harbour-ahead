#include "NavigationSpeech.h"
#include <QStandardPaths>
#include <QStringList>
#include <QRegularExpression>
#include <QFile>
#include <QUrl>
#include <QMediaContent>

NavigationSpeech::NavigationSpeech(QObject *parent) : QObject(parent)
{
    m_engine = QStandardPaths::findExecutable(QStringLiteral("pico2wave"));
    m_pico = !m_engine.isEmpty() && m_temp.isValid();
    if (!m_pico) m_engine = QStandardPaths::findExecutable(QStringLiteral("espeak-ng"));
    m_wave = m_temp.path() + QStringLiteral("/navigation.wav");
    if (m_engine.isEmpty()) m_engine = QStandardPaths::findExecutable(QStringLiteral("espeak"));
    connect(&m_process, static_cast<void(QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
            this, [this](int code, QProcess::ExitStatus status) {
        if (m_pico && !m_discard && m_text.isEmpty() && code == 0 &&
                status == QProcess::NormalExit && QFile::exists(m_wave)) {
            m_player.setMedia(QMediaContent(QUrl::fromLocalFile(m_wave)));
            m_player.play();
        }
        startPending();
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) m_text.clear();
    });
}
NavigationSpeech::~NavigationSpeech()
{
    stop();
    if (m_process.state() != QProcess::NotRunning) m_process.waitForFinished(500);
}
void NavigationSpeech::say(const QString &text, const QString &language)
{
    if (!available() || text.trimmed().isEmpty()) return;
    m_player.stop();
    m_player.setMedia(QMediaContent());
    m_discard = true;
    m_text = text.simplified().left(500);
    m_language = language.toLower().replace(QLatin1Char('_'), QLatin1Char('-')).section(QLatin1Char('-'), 0, 0);
    if (m_language == QLatin1String("en")) m_language = QStringLiteral("en-gb");
    if (!QRegularExpression(QStringLiteral("^[a-z]{2,3}(-[a-z]{2})?$")).match(m_language).hasMatch())
        m_language = QStringLiteral("en-gb");
    if (m_process.state() != QProcess::NotRunning) m_process.kill();
    else startPending();
}
void NavigationSpeech::stop()
{
    m_discard = true;
    m_player.stop();
    m_player.setMedia(QMediaContent());
    m_text.clear();
    if (m_process.state() != QProcess::NotRunning) m_process.kill();
}
void NavigationSpeech::startPending()
{
    if (m_text.isEmpty() || m_process.state() != QProcess::NotRunning) return;
    const QString text = m_text;
    m_text.clear();
    m_discard = false;
    if (m_pico) {
        QFile::remove(m_wave);
        QString voice = QStringLiteral("en-GB");
        if (m_language == QLatin1String("de")) voice = QStringLiteral("de-DE");
        else if (m_language == QLatin1String("fr")) voice = QStringLiteral("fr-FR");
        else if (m_language == QLatin1String("it")) voice = QStringLiteral("it-IT");
        else if (m_language == QLatin1String("es")) voice = QStringLiteral("es-ES");
        m_process.start(m_engine, QStringList{QStringLiteral("-l"), voice,
                        QStringLiteral("-w"), m_wave, QStringLiteral("--"), text});
        return;
    }
    m_process.start(m_engine, QStringList{QStringLiteral("-v"), m_language,
                   QStringLiteral("-s"), QStringLiteral("155"), QStringLiteral("--"), text});
}
