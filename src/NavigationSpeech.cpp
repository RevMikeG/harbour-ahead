#include "NavigationSpeech.h"
#include <QStandardPaths>
#include <QStringList>
#include <QRegularExpression>

NavigationSpeech::NavigationSpeech(QObject *parent) : QObject(parent)
{
    m_engine = QStandardPaths::findExecutable(QStringLiteral("espeak-ng"));
    if (m_engine.isEmpty()) m_engine = QStandardPaths::findExecutable(QStringLiteral("espeak"));
    connect(&m_process, static_cast<void(QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
            this, [this](int, QProcess::ExitStatus) { startPending(); });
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
    m_text.clear();
    if (m_process.state() != QProcess::NotRunning) m_process.kill();
}
void NavigationSpeech::startPending()
{
    if (m_text.isEmpty() || m_process.state() != QProcess::NotRunning) return;
    const QString text = m_text;
    m_text.clear();
    m_process.start(m_engine, QStringList{QStringLiteral("-v"), m_language,
                   QStringLiteral("-s"), QStringLiteral("155"), QStringLiteral("--"), text});
}
