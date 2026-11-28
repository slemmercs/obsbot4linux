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
    Q_PROPERTY(bool aiTracking READ aiTracking WRITE setAiTracking NOTIFY aiModeChanged)
    Q_PROPERTY(int framingIndex READ framingIndex WRITE setFramingIndex NOTIFY framingIndexChanged)
    Q_PROPERTY(int trackSpeed READ trackSpeed WRITE setTrackSpeed NOTIFY trackSpeedChanged)
    Q_PROPERTY(bool faceFocus READ faceFocus WRITE setFaceFocus NOTIFY faceFocusChanged)
    Q_PROPERTY(bool gestureControl READ gestureControl WRITE setGestureControl NOTIFY gestureControlChanged)
    Q_PROPERTY(bool lowTraffic READ lowTraffic WRITE setLowTraffic NOTIFY gestureControlChanged)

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
    void setAiMode(int mode);

    bool aiTracking() const { return m_aiMode > 0; }
    void setAiTracking(bool on) { setAiMode(on ? 2 : 0); }

    int framingIndex() const { return m_framingIndex; }
    void setFramingIndex(int idx);

    int trackSpeed() const { return m_trackSpeed; }
    void setTrackSpeed(int speed);

    bool faceFocus() const { return m_faceFocus; }
    void setFaceFocus(bool on);

    bool gestureControl() const { return m_gestureControl; }
    void setGestureControl(bool on);

    bool lowTraffic() const { return m_lowTraffic; }
    void setLowTraffic(bool on);

    bool voiceControlMaster() const;
    void setVoiceControlMaster(bool on);

    int voiceLanguage() const;
    void setVoiceLanguage(int lang);

    bool voiceHiTiny() const;
    void setVoiceHiTiny(bool on);

    bool voiceSleepTiny() const;
    void setVoiceSleepTiny(bool on);

    bool voiceTrack() const;
    void setVoiceTrack(bool on);

    bool voiceUnlock() const;
    void setVoiceUnlock(bool on);

    bool voiceZoomIn() const;
    void setVoiceZoomIn(bool on);

    bool voiceZoomOut() const;
    void setVoiceZoomOut(bool on);

    bool voicePreset() const;
    void setVoicePreset(bool on);

    bool supportsAiTracking() const;
    bool supportsFraming() const;
    bool supportsTrackSpeed() const;
    bool supportsFaceFocus() const;
    bool supportsGesture() const;
    bool supportsVoiceControl() const;

public slots:
    void setVoiceCommand(int cmd, bool enabled);

signals:
    void aiModeChanged();
    void framingIndexChanged();
    void trackSpeedChanged();
    void faceFocusChanged();
    void gestureControlChanged();
    void voiceControlChanged();
    void capabilitiesChanged();

private slots:
    void onTelemetryReceived(const Obsbot::DeviceTelemetry &telemetry);

private:
    void applyVoiceControlStatus(int mask, int lang);
    void applyTrackSpeedStatus(int speed);

    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    CapabilityService *m_caps = nullptr;

    int m_aiMode = 0;
    int m_framingIndex = 1;
    int m_trackSpeed = 1; // 0=Slow, 1=Standard, 2=Fast
    bool m_faceFocus = true;
    bool m_gestureControl = false;
    bool m_lowTraffic = true;
    int m_voiceControlMask = 0x7F; // Default all enabled if active
    int m_voiceLanguage = 1;      // 0=Chinese, 1=English
};

} // namespace Obsbot
