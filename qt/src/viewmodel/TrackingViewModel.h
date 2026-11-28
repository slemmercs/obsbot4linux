#pragma once

#include "../domain/DeviceTypes.h"
#include <QObject>

class CameraWorker;

namespace Obsbot {

class CapabilityService;
class StateReconciler;

class TrackingViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(int aiMode READ aiMode WRITE setAiMode NOTIFY aiModeChanged)
    Q_PROPERTY(int framingIndex READ framingIndex WRITE setFramingIndex NOTIFY framingIndexChanged)
    Q_PROPERTY(bool faceFocus READ faceFocus WRITE setFaceFocus NOTIFY faceFocusChanged)
    Q_PROPERTY(bool gestureControl READ gestureControl WRITE setGestureControl NOTIFY gestureControlChanged)
    Q_PROPERTY(bool supportsAiTracking READ supportsAiTracking NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsFraming READ supportsFraming NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsFaceFocus READ supportsFaceFocus NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsGesture READ supportsGesture NOTIFY capabilitiesChanged)

public:
    explicit TrackingViewModel(CameraWorker *worker,
                               StateReconciler *reconciler,
                               CapabilityService *caps,
                               QObject *parent = nullptr);

    int aiMode() const { return m_aiMode; }
    void setAiMode(int mode);

    int framingIndex() const { return m_framingIndex; }
    void setFramingIndex(int idx);

    bool faceFocus() const { return m_faceFocus; }
    void setFaceFocus(bool on);

    bool gestureControl() const { return m_gestureControl; }
    void setGestureControl(bool on);

    bool supportsAiTracking() const;
    bool supportsFraming() const;
    bool supportsFaceFocus() const;
    bool supportsGesture() const;

signals:
    void aiModeChanged();
    void framingIndexChanged();
    void faceFocusChanged();
    void gestureControlChanged();
    void capabilitiesChanged();

private slots:
    void onTelemetryReceived(const Obsbot::DeviceTelemetry &telemetry);

private:
    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    CapabilityService *m_caps = nullptr;

    int m_aiMode = 0;
    int m_framingIndex = 1;
    bool m_faceFocus = true;
    bool m_gestureControl = false;
};

} // namespace Obsbot
