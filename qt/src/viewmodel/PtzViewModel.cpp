#include "PtzViewModel.h"
#include "../CameraWorker.h"
#include "../service/CapabilityService.h"
#include "../service/EventBus.h"
#include "../service/StateReconciler.h"
#include <QMetaObject>

namespace Obsbot {

PtzViewModel::PtzViewModel(CameraWorker *worker,
                           StateReconciler *reconciler,
                           CapabilityService *caps,
                           QObject *parent)
    : QObject(parent),
      m_worker(worker),
      m_reconciler(reconciler),
      m_caps(caps) {
    auto &bus = EventBus::instance();
    connect(&bus, &EventBus::telemetryReceived, this, &PtzViewModel::onTelemetryReceived);
    connect(&bus, &EventBus::connectionStateChanged, this, [this](ConnectionState, const DeviceIdentity &) {
        emit capabilitiesChanged();
    });
    if (m_caps) {
        connect(m_caps, &CapabilityService::capabilityChanged, this, &PtzViewModel::capabilitiesChanged);
        connect(m_caps, &CapabilityService::profileChanged, this, &PtzViewModel::capabilitiesChanged);
    }
    if (m_reconciler) {
        connect(m_reconciler, &StateReconciler::stateChanged, this, [this](ControlKey key, const ReconcileSnapshot &snap) {
            if (key == ControlKey::Zoom) {
                const double z = (snap.status == IntentStatus::RolledBack)
                                     ? snap.confirmedValue.toDouble()
                                     : snap.displayValue.toDouble();
                if (std::abs(m_zoom - z) > 0.01) {
                    m_zoom = z;
                    emit zoomChanged();
                }
            }
        });
    }
}

bool PtzViewModel::supportsPanTilt() const {
    return m_caps ? m_caps->isSupported(ControlKey::Pan) : true;
}

bool PtzViewModel::supportsZoom() const {
    return m_caps ? m_caps->isSupported(ControlKey::Zoom) : true;
}

bool PtzViewModel::supportsFov() const {
    return m_caps ? m_caps->isSupported(ControlKey::FieldOfView) : true;
}

void PtzViewModel::onTelemetryReceived(const DeviceTelemetry &telemetry) {
    if (m_zoomValid != telemetry.zoomValid) {
        m_zoomValid = telemetry.zoomValid;
        emit zoomChanged();
    }
    if (telemetry.zoomValid && std::abs(m_zoom - telemetry.zoomRatio) > 0.01) {
        m_zoom = telemetry.zoomRatio;
        emit zoomChanged();
    }
}

void PtzViewModel::setMoveStepDeg(int deg) {
    if (m_moveStepDeg != deg) {
        m_moveStepDeg = deg;
        emit moveStepDegChanged();
    }
}

void PtzViewModel::setSpeedMode(int mode) {
    if (m_speedMode != mode) {
        m_speedMode = mode;
        emit speedModeChanged();
    }
}

double PtzViewModel::speedValue() const {
    return m_speedMode == 1 ? 30.0 : 20.0;
}

void PtzViewModel::center() {
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdCenter", Qt::QueuedConnection);
    }
}

void PtzViewModel::nudge(int dir) {
    nudge(dir, static_cast<double>(m_moveStepDeg), speedValue());
}

void PtzViewModel::nudge(int dir, double stepDeg, double speed) {
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdNudge", Qt::QueuedConnection,
                                  Q_ARG(int, dir),
                                  Q_ARG(double, stepDeg),
                                  Q_ARG(double, speed));
    }
}

void PtzViewModel::velocity(double pitchSpeed, double yawSpeed) {
    if (m_worker) {
        m_ptzMoving = (pitchSpeed != 0.0 || yawSpeed != 0.0);
        emit ptzMovingChanged();
        QMetaObject::invokeMethod(m_worker, "cmdGimbalVelocity", Qt::QueuedConnection,
                                  Q_ARG(double, pitchSpeed),
                                  Q_ARG(double, yawSpeed));
    }
}

void PtzViewModel::velocityFraction(double pitchFrac, double yawFrac) {
    pitchFrac = std::clamp(pitchFrac, -1.0, 1.0);
    yawFrac = std::clamp(yawFrac, -1.0, 1.0);
    const double maxSpeed = speedValue();
    velocity(pitchFrac * maxSpeed, yawFrac * maxSpeed);
}

void PtzViewModel::stop() {
    if (m_worker) {
        m_ptzMoving = false;
        emit ptzMovingChanged();
        QMetaObject::invokeMethod(m_worker, "cmdGimbalStop", Qt::QueuedConnection);
    }
}

void PtzViewModel::setZoom(double delta, bool absolute, double absVal) {
    if (m_reconciler) {
        const double targetZoom = absolute ? absVal : std::clamp(m_zoom + delta, 1.0, 2.0);
        m_reconciler->stageIntent(ControlKey::Zoom, targetZoom,
                                 std::chrono::milliseconds(300), std::chrono::milliseconds(2000));
    }
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdZoom", Qt::QueuedConnection,
                                  Q_ARG(double, delta),
                                  Q_ARG(bool, absolute),
                                  Q_ARG(double, absVal),
                                  Q_ARG(QString, QStringLiteral("zoom")));
    }
}

void PtzViewModel::zoomIn() {
    setZoom(0.1, false, 0.0);
}

void PtzViewModel::zoomOut() {
    setZoom(-0.1, false, 0.0);
}

void PtzViewModel::zoomReset() {
    setZoom(0.0, true, 1.0);
}

void PtzViewModel::setFovIndex(int idx) {
    if (m_fovIndex != idx) {
        m_fovIndex = idx;
        emit fovIndexChanged();
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdSetFov", Qt::QueuedConnection,
                                      Q_ARG(int, idx),
                                      Q_ARG(QString, QStringLiteral("fov")));
        }
    }
}

void PtzViewModel::syncFovIndex(int idx) {
    if (m_fovIndex != idx) {
        m_fovIndex = idx;
        emit fovIndexChanged();
    }
}

} // namespace Obsbot
