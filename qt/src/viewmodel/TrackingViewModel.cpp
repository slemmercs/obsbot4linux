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
}

bool TrackingViewModel::supportsAiTracking() const {
    return m_caps ? m_caps->isSupported(ControlKey::AiTrackingMode) : true;
}

bool TrackingViewModel::supportsFraming() const {
    return m_caps ? m_caps->isSupported(ControlKey::TrackingFraming) : true;
}

bool TrackingViewModel::supportsFaceFocus() const {
    return m_caps ? m_caps->isSupported(ControlKey::FaceAutofocus) : true;
}

bool TrackingViewModel::supportsGesture() const {
    return m_caps ? m_caps->isSupported(ControlKey::GestureControl) : true;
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
                                      Q_ARG(bool, true));
        }
    }
}

} // namespace Obsbot
