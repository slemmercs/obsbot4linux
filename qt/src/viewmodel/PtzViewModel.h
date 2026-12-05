#pragma once

#include "../domain/DeviceTypes.h"
#include <QObject>

class CameraWorker;

namespace Obsbot {

class CapabilityService;
class StateReconciler;

class PtzViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(double pan READ pan NOTIFY panChanged)
    Q_PROPERTY(double tilt READ tilt NOTIFY tiltChanged)
    Q_PROPERTY(double zoom READ zoom NOTIFY zoomChanged)
    Q_PROPERTY(bool zoomValid READ zoomValid NOTIFY zoomChanged)
    Q_PROPERTY(int fovIndex READ fovIndex WRITE setFovIndex NOTIFY fovIndexChanged)
    Q_PROPERTY(int moveStepDeg READ moveStepDeg WRITE setMoveStepDeg NOTIFY moveStepDegChanged)
    Q_PROPERTY(int speedMode READ speedMode WRITE setSpeedMode NOTIFY speedModeChanged)
    Q_PROPERTY(bool supportsPanTilt READ supportsPanTilt NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsZoom READ supportsZoom NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsFov READ supportsFov NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool ptzMoving READ ptzMoving NOTIFY ptzMovingChanged)

public:
    explicit PtzViewModel(CameraWorker *worker,
                          StateReconciler *reconciler,
                          CapabilityService *caps,
                          QObject *parent = nullptr);

    double pan() const { return m_pan; }
    double tilt() const { return m_tilt; }
    double zoom() const { return m_zoom; }
    bool zoomValid() const { return m_zoomValid; }
    int fovIndex() const { return m_fovIndex; }
    void setFovIndex(int idx);
    void syncFovIndex(int idx);

    int moveStepDeg() const { return m_moveStepDeg; }
    void setMoveStepDeg(int deg);

    int speedMode() const { return m_speedMode; }
    void setSpeedMode(int mode);
    double speedValue() const;

    bool supportsPanTilt() const;
    bool supportsZoom() const;
    bool supportsFov() const;
    bool ptzMoving() const { return m_ptzMoving; }

public slots:
    void center();
    void nudge(int dir);
    void nudge(int dir, double stepDeg, double speed);
    void velocity(double pitchSpeed, double yawSpeed);
    void velocityFraction(double pitchFrac, double yawFrac);
    void stop();
    void setZoom(double delta, bool absolute, double absVal);
    void zoomIn();
    void zoomOut();
    void zoomReset();

signals:
    void panChanged();
    void tiltChanged();
    void zoomChanged();
    void fovIndexChanged();
    void moveStepDegChanged();
    void speedModeChanged();
    void capabilitiesChanged();
    void ptzMovingChanged();

private slots:
    void onTelemetryReceived(const Obsbot::DeviceTelemetry &telemetry);

private:
    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    CapabilityService *m_caps = nullptr;

    double m_pan = 0.0;
    double m_tilt = 0.0;
    double m_zoom = 1.0;
    bool m_zoomValid = false;
    int m_fovIndex = 0;
    int m_moveStepDeg = 5;
    int m_speedMode = 1; // 0=Slow (20 deg/s), 1=Medium (30 deg/s)
    bool m_ptzMoving = false;
};

} // namespace Obsbot
