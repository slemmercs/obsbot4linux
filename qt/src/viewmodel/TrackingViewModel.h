#pragma once

#include "../domain/DeviceTypes.h"
#include <QObject>

class CameraWorker;
class QTimer;

namespace Obsbot {

class CapabilityService;
class StateReconciler;

class TrackingViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(int aiMode READ aiMode WRITE setAiMode NOTIFY aiModeChanged)
    Q_PROPERTY(QString aiModeName READ aiModeName NOTIFY aiModeChanged)
    Q_PROPERTY(bool aiTracking READ aiTracking WRITE setAiTracking NOTIFY aiModeChanged)
    Q_PROPERTY(bool groupTracking READ groupTracking WRITE setGroupTracking NOTIFY aiModeChanged)
    Q_PROPERTY(bool aiPending READ aiPending NOTIFY aiPendingChanged)
    Q_PROPERTY(int framingIndex READ framingIndex WRITE setFramingIndex NOTIFY framingIndexChanged)
    Q_PROPERTY(int trackSpeed READ trackSpeed WRITE setTrackSpeed NOTIFY trackSpeedChanged)
    Q_PROPERTY(bool faceFocus READ faceFocus WRITE setFaceFocus NOTIFY faceFocusChanged)
    Q_PROPERTY(bool gestureControl READ gestureControl WRITE setGestureControl NOTIFY gestureControlChanged)
    Q_PROPERTY(bool gestureTarget READ gestureTarget WRITE setGestureTarget NOTIFY gestureConfigChanged)
    Q_PROPERTY(bool gestureZoom READ gestureZoom WRITE setGestureZoom NOTIFY gestureConfigChanged)
    Q_PROPERTY(bool gestureDynamicZoom READ gestureDynamicZoom WRITE setGestureDynamicZoom NOTIFY gestureConfigChanged)
    Q_PROPERTY(double gestureZoomFactor READ gestureZoomFactor WRITE setGestureZoomFactor NOTIFY gestureConfigChanged)
    Q_PROPERTY(double maxZoom READ maxZoom NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool lowTraffic READ lowTraffic WRITE setLowTraffic NOTIFY gestureControlChanged)
    Q_PROPERTY(bool gestureTestActive READ gestureTestActive NOTIFY gestureTestChanged)
    Q_PROPERTY(int gestureTestRemaining READ gestureTestRemaining NOTIFY gestureTestChanged)

    // Voice Control
    Q_PROPERTY(bool voiceControlMaster READ voiceControlMaster WRITE setVoiceControlMaster NOTIFY voiceControlChanged)
    Q_PROPERTY(int voiceLanguage READ voiceLanguage WRITE setVoiceLanguage NOTIFY voiceControlChanged)
    Q_PROPERTY(bool voiceHiTiny READ voiceHiTiny WRITE setVoiceHiTiny NOTIFY voiceControlChanged)
    Q_PROPERTY(bool voiceSleepTiny READ voiceSleepTiny WRITE setVoiceSleepTiny NOTIFY voiceControlChanged)
    Q_PROPERTY(bool voiceTrack READ voiceTrack WRITE setVoiceTrack NOTIFY voiceControlChanged)
    Q_PROPERTY(bool voiceUnlock READ voiceUnlock WRITE setVoiceUnlock NOTIFY voiceControlChanged)
    Q_PROPERTY(bool voiceZoomIn READ voiceZoomIn WRITE setVoiceZoomIn NOTIFY voiceControlChanged)
    Q_PROPERTY(bool voiceZoomOut READ voiceZoomOut WRITE setVoiceZoomOut NOTIFY voiceControlChanged)
    Q_PROPERTY(bool voicePreset READ voicePreset WRITE setVoicePreset NOTIFY voiceControlChanged)

    // Capabilities
    Q_PROPERTY(bool supportsAiTracking READ supportsAiTracking NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsGroupTracking READ supportsGroupTracking NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsFraming READ supportsFraming NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsTrackSpeed READ supportsTrackSpeed NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsFaceFocus READ supportsFaceFocus NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsGesture READ supportsGesture NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsVoiceControl READ supportsVoiceControl NOTIFY capabilitiesChanged)

public:
    explicit TrackingViewModel(CameraWorker *worker,
                               StateReconciler *reconciler,
                               CapabilityService *caps,
                               QObject *parent = nullptr);

    int aiMode() const { return m_aiMode; }
    QString aiModeName() const;

    bool aiTracking() const { return m_aiMode > 0; }
    bool groupTracking() const { return m_aiMode == 1; }
    bool aiPending() const { return m_aiPending; }

    int framingIndex() const { return m_framingIndex; }
    int trackSpeed() const { return m_trackSpeed; }
    bool faceFocus() const { return m_faceFocus; }
    bool gestureControl() const { return m_gestureControl; }
    bool gestureTarget() const { return m_gestureTarget; }
    bool gestureZoom() const { return m_gestureZoom; }
    bool gestureDynamicZoom() const { return m_gestureDynamicZoom; }
    double gestureZoomFactor() const { return m_gestureZoomFactor; }
    double maxZoom() const;
    bool lowTraffic() const { return m_lowTraffic; }

    bool supportsAiTracking() const;
    bool supportsGroupTracking() const;
    bool supportsFraming() const;
    bool supportsTrackSpeed() const;
    bool supportsFaceFocus() const;
    bool supportsGesture() const;
    bool supportsVoiceControl() const;

    bool gestureTestActive() const { return m_gestureTestActive; }
    int gestureTestRemaining() const { return m_gestureTestRemaining; }

    bool voiceControlMaster() const;
    void setVoiceControlMaster(bool on);

    int voiceLanguage() const;
    void setVoiceLanguage(int lang);

    bool voiceHiTiny() const;
    bool voiceSleepTiny() const;
    bool voiceTrack() const;
    bool voiceUnlock() const;
    bool voiceZoomIn() const;
    bool voiceZoomOut() const;
    bool voicePreset() const;

public slots:
    void setVoiceHiTiny(bool on);
    void setVoiceSleepTiny(bool on);
    void setVoiceTrack(bool on);
    void setVoiceUnlock(bool on);
    void setVoiceZoomIn(bool on);
    void setVoiceZoomOut(bool on);
    void setVoicePreset(bool on);

    void setAiMode(int mode);
    void setAiTracking(bool on) { setAiMode(on ? 2 : 0); }
    void setGroupTracking(bool on) { setAiMode(on ? 1 : 0); }
    void setFramingIndex(int idx);
    void setTrackSpeed(int speed);
    void setFaceFocus(bool on);
    void setGestureControl(bool on);
    void setGestureTarget(bool on);
    void setGestureZoom(bool on);
    void setGestureDynamicZoom(bool on);
    void setGestureZoomFactor(double factor);
    void setLowTraffic(bool on);
    void setVoiceCommand(int cmd, bool enabled);
    void gestureQuietTest();

signals:
    void aiModeChanged();
    void aiPendingChanged();
    void framingIndexChanged();
    void trackSpeedChanged();
    void faceFocusChanged();
    void gestureControlChanged();
    void gestureConfigChanged();
    void gestureTestChanged();
    void voiceControlChanged();
    void capabilitiesChanged();

private slots:
    void onTelemetryReceived(const Obsbot::DeviceTelemetry &telemetry);

private:
    void applyVoiceControlStatus(int mask, int lang);
    void applyTrackSpeedStatus(int speed);
    void syncGestureToWorker();

    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    CapabilityService *m_caps = nullptr;
    QTimer *m_pendingTimer = nullptr;

    int m_aiMode = 0;
    bool m_aiPending = false;
    int m_framingIndex = 1;
    int m_trackSpeed = 1; // 0=Slow, 1=Standard, 2=Fast
    bool m_faceFocus = true;
    bool m_gestureControl = false;
    bool m_gestureTarget = true;
    bool m_gestureZoom = true;
    bool m_gestureDynamicZoom = false;
    double m_gestureZoomFactor = 2.0;
    bool m_lowTraffic = false;
    bool m_gestureTestActive = false;
    int m_gestureTestRemaining = 0;
    QTimer *m_gestureTestTimer = nullptr;
    int m_voiceControlMask = 0x7F; // Default all enabled if active
    int m_voiceLanguage = 1;      // 0=Chinese, 1=English
};

} // namespace Obsbot
