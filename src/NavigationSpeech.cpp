#include "NavigationSpeech.h"
#include <sailfishapp.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDataStream>
#include <QUrl>
#include <QDebug>
#include <QtConcurrent/QtConcurrentRun>
#ifdef AHEAD_BUNDLED_PICO
#include "picoapi.h"
#include <vector>
#endif

namespace {
struct Voice { const char *locale; const char *signal; };
const Voice voices[] = {
    {"en-GB", "en-GB_kh0_sg.bin"}, {"en-US", "en-US_lh0_sg.bin"},
    {"de-DE", "de-DE_gl0_sg.bin"}, {"fr-FR", "fr-FR_nk0_sg.bin"},
    {"es-ES", "es-ES_zl0_sg.bin"}, {"it-IT", "it-IT_cm0_sg.bin"}
};
Voice chooseVoice(QString lang)
{
    lang = lang.toLower().replace(QLatin1Char('_'), QLatin1Char('-'));
    if (lang == QLatin1String("en-us")) return voices[1];
    const QString base = lang.section(QLatin1Char('-'), 0, 0);
    for (const Voice &v : voices)
        if (QString::fromLatin1(v.locale).left(2) == base) return v;
    return voices[0];
}

#ifdef AHEAD_BUNDLED_PICO
// Each request owns its memory and handles. Only the single synthesis worker
// calls the Pico API; audio and all QML interactions stay on the GUI thread.
struct PicoSession {
    std::vector<unsigned char> memory = std::vector<unsigned char>(2500000);
    pico_System system = nullptr;
    pico_Engine engine = nullptr;
    pico_Resource ta = nullptr, sg = nullptr;
    bool defined = false;
    static const pico_Char *name() { return reinterpret_cast<const pico_Char *>("AheadVoice"); }
    ~PicoSession() {
        if (engine) pico_disposeEngine(system, &engine);
        if (defined) pico_releaseVoiceDefinition(system, name());
        if (sg) pico_unloadResource(system, &sg);
        if (ta) pico_unloadResource(system, &ta);
        if (system) pico_terminate(&system);
    }
};
#endif

QByteArray synthesize(const QString &directory, const QString &text, const QString &language)
{
#ifdef AHEAD_BUNDLED_PICO
    const Voice v = chooseVoice(language);
    const QDir dir(directory);
    const QByteArray taPath = QFile::encodeName(dir.filePath(QString::fromLatin1(v.locale) + QStringLiteral("_ta.bin")));
    const QByteArray sgPath = QFile::encodeName(dir.filePath(QString::fromLatin1(v.signal)));
    PicoSession p;
    pico_Retstring taName = {}, sgName = {};
    if (pico_initialize(p.memory.data(), pico_Uint32(p.memory.size()), &p.system) != 0 ||
        pico_loadResource(p.system, reinterpret_cast<const pico_Char *>(taPath.constData()), &p.ta) != 0 ||
        pico_loadResource(p.system, reinterpret_cast<const pico_Char *>(sgPath.constData()), &p.sg) != 0 ||
        pico_getResourceName(p.system, p.ta, taName) != 0 ||
        pico_getResourceName(p.system, p.sg, sgName) != 0 ||
        pico_createVoiceDefinition(p.system, PicoSession::name()) != 0) {
        qWarning("Ahead speech: Pico voice initialization failed");
        return {};
    }
    p.defined = true;
    if (pico_addResourceToVoiceDefinition(p.system, PicoSession::name(), reinterpret_cast<const pico_Char *>(taName)) != 0 ||
        pico_addResourceToVoiceDefinition(p.system, PicoSession::name(), reinterpret_cast<const pico_Char *>(sgName)) != 0 ||
        pico_newEngine(p.system, PicoSession::name(), &p.engine) != 0) {
        qWarning("Ahead speech: Pico engine initialization failed");
        return {};
    }
    QByteArray input = text.toUtf8();
    input.append('\0');
    QByteArray pcm;
    int offset = 0;
    int iterations = 0;
    while (offset < input.size()) {
        pico_Int16 sent = 0;
        if (pico_putTextUtf8(p.engine, reinterpret_cast<const pico_Char *>(input.constData() + offset),
                            pico_Int16(input.size() - offset), &sent) != 0 || sent < 0 ||
                            sent > input.size() - offset) return {};
        offset += sent;
        pico_Status status;
        do {
            short buffer[128];
            pico_Int16 received = 0, type = 0;
            status = pico_getData(p.engine, buffer, sizeof(buffer), &received, &type);
            if (status != PICO_STEP_BUSY && status != PICO_STEP_IDLE) return {};
            if (received < 0 || received > int(sizeof(buffer)) || (received % 2)) return {};
            if (received) {
                // Sailfish ARM targets are little endian; Pico emits signed 16-bit PCM.
                pcm.append(reinterpret_cast<const char *>(buffer), received);
            }
            // Bound resource consumption even if the synthesizer fails to make progress.
            if (++iterations > 200000 || pcm.size() > 16000 * 2 * 120) return {};
        } while (status == PICO_STEP_BUSY);
        if (!sent) return {};
    }
    return pcm;
#else
    Q_UNUSED(directory)
    Q_UNUSED(text)
    Q_UNUSED(language)
    return {};
#endif
}

bool writeWave(const QString &path, const QByteArray &pcm)
{
    if (pcm.isEmpty()) return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + pcm.size());
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << quint32(16000)
        << quint32(32000) << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << quint32(pcm.size());
    return out.writeRawData(pcm.constData(), pcm.size()) == pcm.size() && out.status() == QDataStream::Ok;
}
}

NavigationSpeech::NavigationSpeech(QObject *parent) : QObject(parent)
{
    m_voices = SailfishApp::pathTo(QStringLiteral("assets/picotts/voices")).toLocalFile();
#ifdef AHEAD_BUNDLED_PICO
    const QDir dir(m_voices);
    m_available = m_temp.isValid() &&
        QFileInfo(dir.filePath(QStringLiteral("en-GB_ta.bin"))).isReadable() &&
        QFileInfo(dir.filePath(QStringLiteral("en-GB_kh0_sg.bin"))).isReadable();
#endif
    m_player.setVolume(1.0);
    connect(&m_worker, &QFutureWatcher<QByteArray>::finished, this, &NavigationSpeech::completed);
    connect(&m_player, &QSoundEffect::statusChanged, this, [this]() {
        if (m_player.status() == QSoundEffect::Error) qWarning("Ahead speech playback failed");
    });
    if (!m_available) qWarning("Ahead speech: bundled voice resources unavailable");
}

NavigationSpeech::~NavigationSpeech()
{
    stop();
    disconnect(&m_worker, nullptr, this, nullptr);
    m_worker.waitForFinished();
}

void NavigationSpeech::say(const QString &text, const QString &language)
{
    if (!available() || text.trimmed().isEmpty()) return;
    stop();
    m_text = text.simplified().left(500);
    m_language = language;
    startPending();
}

void NavigationSpeech::stop()
{
    ++m_generation;
    m_text.clear();
    m_player.stop();
    m_player.setSource(QUrl());
    if (!m_wavePath.isEmpty()) { QFile::remove(m_wavePath); m_wavePath.clear(); }
}

void NavigationSpeech::startPending()
{
    if (m_busy || m_text.isEmpty()) return;
    const QString directory = m_voices, text = m_text, language = m_language;
    m_text.clear();
    m_runningGeneration = m_generation;
    m_busy = true;
    m_worker.setFuture(QtConcurrent::run([directory, text, language]() {
        return synthesize(directory, text, language);
    }));
}

void NavigationSpeech::completed()
{
    const QByteArray pcm = m_worker.result();
    m_busy = false;
    if (m_runningGeneration == m_generation && !pcm.isEmpty()) {
        const QString path = m_temp.path() + QStringLiteral("/navigation-") + QString::number(m_generation) + QStringLiteral(".wav");
        if (writeWave(path, pcm)) {
            // Unique filename prevents a previous media stream from reusing stale audio.
            m_wavePath = path;
            m_player.setSource(QUrl::fromLocalFile(path));
            m_player.play();
        } else qWarning("Ahead speech: could not write generated audio");
    } else if (m_runningGeneration == m_generation) {
        qWarning("Ahead speech: no audio generated");
    }
    // Only the newest instruction survives if another arrives during synthesis.
    startPending();
}

bool NavigationSpeech::sayIfIdle(const QString &text,const QString &language)
{
    if (!available() || m_busy || !m_text.isEmpty() || m_player.isPlaying() ||
        m_player.status()==QSoundEffect::Loading || text.trimmed().isEmpty()) return false;
    say(text,language);
    return true;
}
