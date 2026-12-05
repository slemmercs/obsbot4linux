#include "TrackingViewModel.h"
#include "../CameraWorker.h"
#include "../service/CapabilityService.h"
#include "../service/EventBus.h"
#include "../service/StateReconciler.h"
#include <QMetaObject>
#include <QTimer>

namespace Obsbot {

TrackingViewModel::TrackingViewModel(CameraWorker *worker,
                                     StateReconciler *reconciler,
                                     CapabilityService *caps,
                                     QObject *parent)
    : QObject(parent),
      m_worker(worker),
      m_reconciler(reconciler),
      m_caps(caps) {
    m_pendingTimer = new QTimer(this);
    m_pendingTimer->setSingleShot(true);
    m_pendingTimer->setInterval(4000);
    connect(m_pendingTimer, &QTimer::timeout, this, [this]() {
        if (m_aiPending) {
            m_aiPending = false;
            emit aiPendingChanged();
        }
    });

    auto &bus = EventBus::instance();
    connect(&bus, &EventBus::telemetryReceived, this, &TrackingViewModel::onTelemetryReceived);
    connect(&bus, &EventBus::connectionStateChanged, this, [this](ConnectionState state, const DeviceIdentity &) {
        emit capabilitiesChanged();
        if (state == ConnectionState::Connected) {
            if (m_gestureControl) {
                syncGestureToWorker();
            }
        } else {
            if (m_gestureTestActive) {
                m_gestureTestActive = false;
                m_gestureTestRemaining = 0;
                if (m_gestureTestTimer) m_gestureTestTimer->stop();
                emit gestureTestChanged();
            }
        }
    });
    if (m_caps) {
        connect(m_caps, &CapabilityService::capabilityChanged, this, &TrackingViewModel::capabilitiesChanged);
        connect(m_caps, &CapabilityService::profileChanged, this, &TrackingViewModel::capabilitiesChanged);
    }
    if (m_reconciler) {
        connect(m_reconciler, &StateReconciler::stateChanged, this, [this](ControlKey key, const ReconcileSnapshot &snap) {
            if (key == ControlKey::AiTrackingMode) {
                const bool pending = (snap.status == IntentStatus::Pending || snap.status == IntentStatus::Slow);
                if (m_aiPending != pending) {
                    m_aiPending = pending;
                    emit aiPendingChanged();
                }
                const int mode = (snap.status == IntentStatus::RolledBack)
                                     ? snap.confirmedValue.toInt()
                                     : snap.displayValue.toInt();
                if (m_aiMode != mode) {
                    m_aiMode = mode;
                    emit aiModeChanged();
                }
            }
        });
    }
}

QString TrackingViewModel::aiModeName() const {
    switch (m_aiMode) {
    case 0:  return QStringLiteral("Off");
    case 1:  return QStringLiteral("Group framing");
    case 2:  return QStringLiteral("Human tracking");
    case 6:  return QStringLiteral("Switching…");
    case 7:  return QStringLiteral("Presentation / Speech");
    case 14: return QStringLiteral("Portrait tracking");
    default: return QStringLiteral("Mode %1").arg(m_aiMode);
    }
}

bool TrackingViewModel::supportsAiTracking() const {
    return m_caps ? m_caps->isSupported(ControlKey::AiTrackingMode) : true;
}

bool TrackingViewModel::supportsGroupTracking() const {
    return m_caps ? m_caps->isSupported(ControlKey::GroupTracking) : false;
}

bool TrackingViewModel::supportsFraming() const {
    return m_caps ? m_caps->isSupported(ControlKey::TrackingFraming) : true;
}

bool TrackingViewModel::supportsTrackSpeed() const {
    return m_caps ? m_caps->isSupported(ControlKey::TrackingSpeed) : true;
}

bool TrackingViewModel::supportsFaceFocus() const {
    return m_caps ? m_caps->isSupported(ControlKey::FaceAutofocus) : true;
}

bool TrackingViewModel::supportsGesture() const {
    return m_caps ? m_caps->isSupported(ControlKey::GestureControl) : true;
}

bool TrackingViewModel::supportsVoiceControl() const {
    return m_caps ? m_caps->isSupported(ControlKey::VoiceControl) : true;
}

void TrackingViewModel::onTelemetryReceived(const DeviceTelemetry &telemetry) {
    if (telemetry.rawAiMode >= 0) {
        if (!m_reconciler) {
            if (m_aiPending && (m_aiMode == telemetry.rawAiMode || telemetry.rawAiMode == 0 || telemetry.rawAiMode == 2 || telemetry.rawAiMode == 11)) {
                m_aiPending = false;
                if (m_pendingTimer) m_pendingTimer->stop();
                emit aiPendingChanged();
            }
            if (m_aiMode != telemetry.rawAiMode) {
                m_aiMode = telemetry.rawAiMode;
                emit aiModeChanged();
            }
        }
    }
    if (telemetry.rawAiMode > 0 && telemetry.rawAiSubMode >= 0 && telemetry.rawAiSubMode <= 2) {
        if (m_framingIndex != telemetry.rawAiSubMode) {
            m_framingIndex = telemetry.rawAiSubMode;
            emit framingIndexChanged();
        }
    }
    if (m_faceFocus != telemetry.faceAutofocus) {
        m_faceFocus = telemetry.faceAutofocus;
        emit faceFocusChanged();
    }
    if (telemetry.voiceCtrlMask != 0 || telemetry.voiceCtrlLang != 0) {
        applyVoiceControlStatus(telemetry.voiceCtrlMask, telemetry.voiceCtrlLang);
    }
    if (telemetry.aiTrackerSpeed > 0) {
        applyTrackSpeedStatus(telemetry.aiTrackerSpeed);
    }
}

void TrackingViewModel::applyVoiceControlStatus(int mask, int lang) {
    bool changed = false;
    if (m_voiceControlMask != mask) {
        m_voiceControlMask = mask;
        changed = true;
    }
    if (m_voiceLanguage != lang) {
        m_voiceLanguage = lang;
        changed = true;
    }
    if (changed) {
        emit voiceControlChanged();
    }
}

void TrackingViewModel::applyTrackSpeedStatus(int speed) {
    int uiSpeed = 1;
    if (speed == 1) uiSpeed = 0;
    else if (speed == 2) uiSpeed = 1;
    else if (speed >= 3) uiSpeed = 2;

    if (m_trackSpeed != uiSpeed) {
        m_trackSpeed = uiSpeed;
        emit trackSpeedChanged();
    }
}

void TrackingViewModel::setAiMode(int mode) {
    if (m_aiMode == 6) {
        return;
    }
    if (m_aiMode != mode) {
        if (m_reconciler) {
            m_reconciler->stageIntent(ControlKey::AiTrackingMode, mode, std::chrono::milliseconds(500), std::chrono::milliseconds(4000));
        } else {
            m_aiMode = mode;
            m_aiPending = true;
            emit aiPendingChanged();
            if (m_pendingTimer) m_pendingTimer->start(4000);
            emit aiModeChanged();
        }
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdSetAi", Qt::QueuedConnection,
                                      Q_ARG(int, mode),
                                      Q_ARG(int, m_framingIndex),
                                      Q_ARG(QString, QStringLiteral("ai mode")));
        }
    }
}

void TrackingViewModel::setFramingIndex(int idx) {
    if (m_aiMode == 6) {
        return;
    }
    bool indexChanged = (m_framingIndex != idx);
    m_framingIndex = idx;
    if (indexChanged) {
        emit framingIndexChanged();
    }
    if (m_worker) {
        if (m_aiMode <= 0) {
            if (m_reconciler) {
                m_reconciler->stageIntent(ControlKey::AiTrackingMode, 2, std::chrono::milliseconds(500), std::chrono::milliseconds(4000));
            } else {
                m_aiMode = 2;
                m_aiPending = true;
                emit aiPendingChanged();
                emit aiModeChanged();
            }
        }
        QMetaObject::invokeMethod(m_worker, "cmdSetAi", Qt::QueuedConnection,
                                  Q_ARG(int, 2),
                                  Q_ARG(int, idx),
                                  Q_ARG(QString, QStringLiteral("framing")));
    }
}

void TrackingViewModel::setTrackSpeed(int speed) {
    if (m_trackSpeed != speed) {
        m_trackSpeed = speed;
        emit trackSpeedChanged();
        if (m_worker) {
            int sdkSpeed = (speed == 0) ? 1 : ((speed == 2) ? 3 : 2);
            QMetaObject::invokeMethod(m_worker, "cmdSetTrackSpeed", Qt::QueuedConnection,
                                      Q_ARG(int, sdkSpeed));
        }
    }
}

void TrackingViewModel::setFaceFocus(bool on) {
    if (m_faceFocus != on) {
        m_faceFocus = on;
        emit faceFocusChanged();
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdSetFace", Qt::QueuedConnection,
                                      Q_ARG(bool, on));
        }
    }
}

double TrackingViewModel::maxZoom() const {
    if (m_caps && m_caps->profile().zoomRange.max > 1.0) {
        return m_caps->profile().zoomRange.max;
    }
    return 2.0;
}

void TrackingViewModel::syncGestureToWorker() {
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetGestureGranular", Qt::QueuedConnection,
                                  Q_ARG(bool, m_gestureControl),
                                  Q_ARG(bool, m_gestureTarget),
                                  Q_ARG(bool, m_gestureZoom),
                                  Q_ARG(bool, m_gestureDynamicZoom),
                                  Q_ARG(double, m_gestureZoomFactor),
                                  Q_ARG(bool, m_lowTraffic));
    }
}

void TrackingViewModel::setGestureControl(bool on) {
    if (m_gestureControl != on) {
        m_gestureControl = on;
        emit gestureControlChanged();
        syncGestureToWorker();
    }
}

void TrackingViewModel::setGestureTarget(bool on) {
    if (m_gestureTarget != on) {
        m_gestureTarget = on;
        emit gestureConfigChanged();
        if (m_gestureControl) {
            syncGestureToWorker();
        }
    }
}

void TrackingViewModel::setGestureZoom(bool on) {
    if (m_gestureZoom != on) {
        m_gestureZoom = on;
        emit gestureConfigChanged();
        if (m_gestureControl) {
            syncGestureToWorker();
        }
    }
}

void TrackingViewModel::setGestureDynamicZoom(bool on) {
    if (m_gestureDynamicZoom != on) {
        m_gestureDynamicZoom = on;
        emit gestureConfigChanged();
        if (m_gestureControl) {
            syncGestureToWorker();
        }
    }
}

void TrackingViewModel::setGestureZoomFactor(double factor) {
    const double clamped = std::clamp(factor, 1.1, maxZoom());
    if (std::abs(m_gestureZoomFactor - clamped) > 0.05) {
        m_gestureZoomFactor = clamped;
        emit gestureConfigChanged();
        if (m_gestureControl) {
            syncGestureToWorker();
        }
    }
}

void TrackingViewModel::setLowTraffic(bool on) {
    if (m_lowTraffic != on) {
        m_lowTraffic = on;
        emit gestureControlChanged();
        if (m_gestureControl && m_worker) {
            QMetaObject::invokeMethod(m_worker, "setGestureFriendly", Qt::QueuedConnection,
                                      Q_ARG(bool, on));
        }
    }
}

namespace {
int cmdToBit(int cmd) {
    switch (cmd) {
    case 0: return 0; // AudioCtrlHiTiny -> bit 0
    case 1: return 1; // AudioCtrlSleepTiny -> bit 1
    case 2: return 4; // AudioCtrlTrack -> bit 4
    case 3: return 5; // AudioCtrlUnlock -> bit 5
    case 4: return 2; // AudioCtrlZoomIn -> bit 2
    case 5: return 3; // AudioCtrlZoomOut -> bit 3
    case 6: return 6; // AudioCtrlPreset -> bit 6
    default: return -1;
    }
}
}

bool TrackingViewModel::voiceControlMaster() const {
    return (m_voiceControlMask & 0x7F) != 0;
}

void TrackingViewModel::setVoiceControlMaster(bool on) {
    for (int cmd = 0; cmd <= 6; ++cmd) {
        setVoiceCommand(cmd, on);
    }
}

int TrackingViewModel::voiceLanguage() const {
    return m_voiceLanguage;
}

void TrackingViewModel::setVoiceLanguage(int lang) {
    if (m_voiceLanguage != lang) {
        m_voiceLanguage = lang;
        emit voiceControlChanged();
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdSetVoiceControlLanguage", Qt::QueuedConnection,
                                      Q_ARG(int, lang));
        }
    }
}

bool TrackingViewModel::voiceHiTiny() const { return (m_voiceControlMask & (1 << 0)) != 0; }
bool TrackingViewModel::voiceSleepTiny() const { return (m_voiceControlMask & (1 << 1)) != 0; }
bool TrackingViewModel::voiceZoomIn() const { return (m_voiceControlMask & (1 << 2)) != 0; }
bool TrackingViewModel::voiceZoomOut() const { return (m_voiceControlMask & (1 << 3)) != 0; }
bool TrackingViewModel::voiceTrack() const { return (m_voiceControlMask & (1 << 4)) != 0; }
bool TrackingViewModel::voiceUnlock() const { return (m_voiceControlMask & (1 << 5)) != 0; }
bool TrackingViewModel::voicePreset() const { return (m_voiceControlMask & (1 << 6)) != 0; }

void TrackingViewModel::setVoiceCommand(int cmd, bool enabled) {
    const int bit = cmdToBit(cmd);
    if (bit >= 0) {
        if (enabled) {
            m_voiceControlMask |= (1 << bit);
        } else {
            m_voiceControlMask &= ~(1 << bit);
        }
    }
    emit voiceControlChanged();
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetVoiceControlState", Qt::QueuedConnection,
                                  Q_ARG(int, cmd),
                                  Q_ARG(int, enabled ? 1 : 0));
    }
}

void TrackingViewModel::setVoiceHiTiny(bool on) { setVoiceCommand(0, on); }
void TrackingViewModel::setVoiceSleepTiny(bool on) { setVoiceCommand(1, on); }
void TrackingViewModel::setVoiceTrack(bool on) { setVoiceCommand(2, on); }
void TrackingViewModel::setVoiceUnlock(bool on) { setVoiceCommand(3, on); }
void TrackingViewModel::setVoiceZoomIn(bool on) { setVoiceCommand(4, on); }
void TrackingViewModel::setVoiceZoomOut(bool on) { setVoiceCommand(5, on); }
void TrackingViewModel::setVoicePreset(bool on) { setVoiceCommand(6, on); }

void TrackingViewModel::gestureQuietTest() {
    if (m_gestureTestActive) return;
    m_gestureTestActive = true;
    m_gestureTestRemaining = 60;
    emit gestureTestChanged();

    if (!m_gestureTestTimer) {
        m_gestureTestTimer = new QTimer(this);
        m_gestureTestTimer->setInterval(1000);
        connect(m_gestureTestTimer, &QTimer::timeout, this, [this]() {
            if (m_gestureTestRemaining > 0) {
                m_gestureTestRemaining--;
                emit gestureTestChanged();
            }
            if (m_gestureTestRemaining <= 0) {
                m_gestureTestActive = false;
                m_gestureTestTimer->stop();
                emit gestureTestChanged();
            }
        });
    }
    m_gestureTestTimer->start();

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdQuietMode", Qt::QueuedConnection, Q_ARG(int, 60));
    }
}

} // namespace Obsbot
