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
    if (m_caps) {
        connect(m_caps, &CapabilityService::capabilityChanged, this, &PtzViewModel::capabilitiesChanged);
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
    if (telemetry.zoomValid && std::abs(m_zoom - telemetry.zoomRatio) > 0.01) {
        m_zoom = telemetry.zoomRatio;
        emit zoomChanged();
    }
}

void PtzViewModel::center() {
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdCenter", Qt::QueuedConnection);
    }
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

void PtzViewModel::stop() {
    if (m_worker) {
        m_ptzMoving = false;
        emit ptzMovingChanged();
        QMetaObject::invokeMethod(m_worker, "cmdGimbalStop", Qt::QueuedConnection);
    }
}

void PtzViewModel::setZoom(double delta, bool absolute, double absVal) {
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdZoom", Qt::QueuedConnection,
                                  Q_ARG(double, delta),
                                  Q_ARG(bool, absolute),
                                  Q_ARG(double, absVal),
                                  Q_ARG(QString, QStringLiteral("zoom")));
    }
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

} // namespace Obsbot
