#include "PreviewViewModel.h"
#include "../PreviewEngine.h"
#include "../hal/V4l2DeviceResolver.h"

#include <QStandardPaths>

namespace Obsbot {

PreviewViewModel::PreviewViewModel(PreviewEngine *engine, QObject *parent)
    : QObject(parent),
      m_engine(engine) {
    AppSettings s = Settings::load();
    m_previewResIndex = s.previewResIndex;
    m_previewAutoStart = s.previewAutoStart;

    if (m_engine) {
        connect(m_engine, &PreviewEngine::availabilityChanged, this, &PreviewViewModel::availableChanged);
        connect(m_engine, &PreviewEngine::availabilityChanged, this, &PreviewViewModel::devicePathChanged);
        connect(m_engine, &PreviewEngine::activeChanged, this, &PreviewViewModel::activeChanged);
        connect(m_engine, &PreviewEngine::videoSinkChanged, this, &PreviewViewModel::videoSinkChanged);
        connect(m_engine, &PreviewEngine::logLine, this, &PreviewViewModel::logLine);
        m_engine->setResIndex(m_previewResIndex);
    }
}

PreviewViewModel::~PreviewViewModel() {
    stopFallback();
}

void PreviewViewModel::attachEngine(PreviewEngine *engine) {
    if (m_engine == engine) return;
    if (m_engine) {
        disconnect(m_engine, nullptr, this, nullptr);
    }
    m_engine = engine;
    if (m_engine) {
        connect(m_engine, &PreviewEngine::availabilityChanged, this, &PreviewViewModel::availableChanged);
        connect(m_engine, &PreviewEngine::availabilityChanged, this, &PreviewViewModel::devicePathChanged);
        connect(m_engine, &PreviewEngine::activeChanged, this, &PreviewViewModel::activeChanged);
        connect(m_engine, &PreviewEngine::videoSinkChanged, this, &PreviewViewModel::videoSinkChanged);
        connect(m_engine, &PreviewEngine::logLine, this, &PreviewViewModel::logLine);
        m_engine->setResIndex(m_previewResIndex);
    }
    emit availableChanged();
    emit devicePathChanged();
    emit activeChanged();
    emit videoSinkChanged();
}

bool PreviewViewModel::available() const {
    return m_engine ? m_engine->available() : false;
}

bool PreviewViewModel::active() const {
    return m_engine ? m_engine->active() : false;
}

bool PreviewViewModel::previewAvailable() const {
    return !QStandardPaths::findExecutable(QStringLiteral("ffplay")).isEmpty()
        && !Obsbot::V4l2DeviceResolver::findObsbotVideoDevice().isEmpty();
}

QVideoSink *PreviewViewModel::videoSink() const {
    return m_engine ? m_engine->videoSink() : nullptr;
}

void PreviewViewModel::setVideoSink(QVideoSink *sink) {
    if (m_engine) {
        m_engine->setVideoSink(sink);
        emit videoSinkChanged();
    }
}

QString PreviewViewModel::devicePath() const {
    return m_engine ? m_engine->devPath() : QString();
}

QString PreviewViewModel::unavailableReason() const {
    return m_engine ? m_engine->unavailableReason() : QStringLiteral("No video device found");
}

QString PreviewViewModel::previewRes() const {
    const int i = m_previewResIndex;
    return (i >= 0 && i < kPreviewResCount) ? QString::fromLatin1(kPreviewRes[i].label)
                                            : QStringLiteral("—");
}

void PreviewViewModel::persist() {
    AppSettings s = Settings::load();
    s.previewResIndex = m_previewResIndex;
    s.previewAutoStart = m_previewAutoStart;
    Settings::save(s);
}

void PreviewViewModel::setPreviewResIndex(int idx) {
    if (idx < 0 || idx >= kPreviewResCount || idx == m_previewResIndex) return;
    m_previewResIndex = idx;
    persist();
    if (m_engine) {
        m_engine->setResIndex(idx);
    }
    emit previewResIndexChanged();
    if (m_previewProc) {
        launchFallback();
    }
}

void PreviewViewModel::setPreviewAutoStart(bool on) {
    if (m_previewAutoStart != on) {
        m_previewAutoStart = on;
        persist();
        emit previewAutoStartChanged();
    }
}

void PreviewViewModel::start() {
    if (externalActive()) {
        stopFallback();
    }
    if (m_engine && !m_engine->active()) {
        m_engine->start();
    }
}

void PreviewViewModel::stop() {
    if (m_engine && m_engine->active()) {
        m_engine->stop();
    }
}

void PreviewViewModel::toggle() {
    if (active()) {
        stop();
    } else {
        start();
    }
}

void PreviewViewModel::launchFallback() {
    const QString obsbotNode = Obsbot::V4l2DeviceResolver::findObsbotVideoDevice();
    if (obsbotNode.isEmpty() || QStandardPaths::findExecutable(QStringLiteral("ffplay")).isEmpty()) {
        emit logLine(QStringLiteral("warn"), QStringLiteral("preview: ffplay or OBSBOT video device not available"));
        return;
    }
    stopFallback();
    if (active()) {
        stop();
    }

    const int ri = (m_previewResIndex >= 0 && m_previewResIndex < kPreviewResCount) ? m_previewResIndex : 0;
    const PreviewRes &pr = kPreviewRes[ri];

    m_previewProc = new QProcess(this);
    connect(m_previewProc, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        if (m_previewProc) {
            m_previewProc->deleteLater();
            m_previewProc = nullptr;
            emit externalActiveChanged();
        }
        emit logLine(QStringLiteral("sys"), QStringLiteral("preview: ffplay closed"));
    });

    const QStringList args = {
        QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-fflags"), QStringLiteral("nobuffer"),
        QStringLiteral("-f"), QStringLiteral("v4l2"),
        QStringLiteral("-input_format"), QStringLiteral("mjpeg"),
        QStringLiteral("-video_size"), QStringLiteral("%1x%2").arg(pr.w).arg(pr.h),
        QStringLiteral("-framerate"), QString::number(pr.fps),
        QStringLiteral("-window_title"), QStringLiteral("OBSBOT preview (%1)").arg(QString::fromLatin1(pr.label)),
        obsbotNode
    };
    m_previewProc->start(QStringLiteral("ffplay"), args);
    emit externalActiveChanged();
    emit logLine(QStringLiteral("cmd"), QStringLiteral("preview: launched ffplay at %1 (external window, fallback)").arg(QString::fromLatin1(pr.label)));
}

void PreviewViewModel::stopFallback() {
    if (!m_previewProc) return;
    QProcess *p = m_previewProc;
    m_previewProc = nullptr;
    disconnect(p, nullptr, this, nullptr);
    p->terminate();
    if (!p->waitForFinished(800)) {
        p->kill();
        p->waitForFinished(500);
    }
    p->deleteLater();
    emit externalActiveChanged();
}

} // namespace Obsbot

