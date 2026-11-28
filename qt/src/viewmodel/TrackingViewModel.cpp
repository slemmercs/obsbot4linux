#include "TrackingViewModel.h"
#include "../CameraWorker.h"
#include "../service/CapabilityService.h"
#include "../service/EventBus.h"
#include "../service/StateReconciler.h"
#include <QMetaObject>

namespace Obsbot {

TrackingViewModel::TrackingViewModel(CameraWorker *worker,
                                     StateReconciler *reconciler,
                                     CapabilityService *caps,
                                     QObject *parent)
    : QObject(parent),
      m_worker(worker),
      m_reconciler(reconciler),
      m_caps(caps) {
    auto &bus = EventBus::instance();
    connect(&bus, &EventBus::telemetryReceived, this, &TrackingViewModel::onTelemetryReceived);
    if (m_caps) {
        connect(m_caps, &CapabilityService::capabilityChanged, this, &TrackingViewModel::capabilitiesChanged);
    }
    if (m_worker) {
        connect(m_worker, &CameraWorker::voiceControlStatus, this, &TrackingViewModel::onVoiceControlStatus);
        connect(m_worker, &CameraWorker::trackSpeedStatus, this, &TrackingViewModel::onTrackSpeedStatus);
    }
}

bool TrackingViewModel::supportsAiTracking() const {
    return m_caps ? m_caps->isSupported(ControlKey::AiTrackingMode) : true;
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
    if (m_aiMode != telemetry.rawAiMode) {
        m_aiMode = telemetry.rawAiMode;
        emit aiModeChanged();
    }
    if (m_faceFocus != telemetry.faceAutofocus) {
        m_faceFocus = telemetry.faceAutofocus;
        emit faceFocusChanged();
    }
    if (telemetry.voiceCtrlMask != 0 || telemetry.voiceCtrlLang != 0) {
        onVoiceControlStatus(telemetry.voiceCtrlMask, telemetry.voiceCtrlLang);
    }
    if (telemetry.aiTrackerSpeed > 0) {
        onTrackSpeedStatus(telemetry.aiTrackerSpeed);
    }
}

void TrackingViewModel::onVoiceControlStatus(int mask, int lang) {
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

void TrackingViewModel::onTrackSpeedStatus(int speed) {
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
    if (m_aiMode != mode) {
        m_aiMode = mode;
        emit aiModeChanged();
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdSetAi", Qt::QueuedConnection,
                                      Q_ARG(int, mode),
                                      Q_ARG(int, m_framingIndex),
                                      Q_ARG(QString, QStringLiteral("ai mode")));
        }
    }
}

void TrackingViewModel::setFramingIndex(int idx) {
    if (m_framingIndex != idx) {
        m_framingIndex = idx;
        emit framingIndexChanged();
        if (m_worker && m_aiMode == 2) {
            QMetaObject::invokeMethod(m_worker, "cmdSetAi", Qt::QueuedConnection,
                                      Q_ARG(int, 2),
                                      Q_ARG(int, idx),
                                      Q_ARG(QString, QStringLiteral("framing")));
        }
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

void TrackingViewModel::setGestureControl(bool on) {
    if (m_gestureControl != on) {
        m_gestureControl = on;
        emit gestureControlChanged();
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdSetGesture", Qt::QueuedConnection,
                                      Q_ARG(bool, on),
                                      Q_ARG(bool, m_lowTraffic));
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
bool TrackingViewModel::voiceTrack() const { return (m_voiceControlMask & (1 << 2)) != 0; }
bool TrackingViewModel::voiceUnlock() const { return (m_voiceControlMask & (1 << 3)) != 0; }
bool TrackingViewModel::voiceZoomIn() const { return (m_voiceControlMask & (1 << 4)) != 0; }
bool TrackingViewModel::voiceZoomOut() const { return (m_voiceControlMask & (1 << 5)) != 0; }
bool TrackingViewModel::voicePreset() const { return (m_voiceControlMask & (1 << 6)) != 0; }

void TrackingViewModel::setVoiceCommand(int cmd, bool enabled) {
    if (enabled) {
        m_voiceControlMask |= (1 << cmd);
    } else {
        m_voiceControlMask &= ~(1 << cmd);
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

} // namespace Obsbot
