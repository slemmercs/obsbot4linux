#pragma once

#include <QObject>
#include <QString>
#include "../Settings.h"
#include "../domain/DeviceTypes.h"

class CameraWorker;

namespace Obsbot {

class StateReconciler;
class CapabilityService;

class SystemViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool sleepOnExit READ sleepOnExit WRITE setSleepOnExit NOTIFY sleepOnExitChanged)
    Q_PROPERTY(int autoSleepIndex READ autoSleepIndex WRITE setAutoSleepIndex NOTIFY autoSleepIndexChanged)
    Q_PROPERTY(int micSleepIndex READ micSleepIndex WRITE setMicSleepIndex NOTIFY micSleepIndexChanged)
    Q_PROPERTY(int autoSleepDevice READ autoSleepDevice NOTIFY autoSleepDeviceChanged)
    Q_PROPERTY(int micSleepDevice READ micSleepDevice NOTIFY micSleepDeviceChanged)
    Q_PROPERTY(bool gestureLowTraffic READ gestureLowTraffic WRITE setGestureLowTraffic NOTIFY gestureLowTrafficChanged)
    Q_PROPERTY(int streamFps READ streamFps NOTIFY streamFpsChanged)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)

    // FOV multipliers
    Q_PROPERTY(double fovMedZoom READ fovMedZoom WRITE setFovMedZoom NOTIFY fovZoomsChanged)
    Q_PROPERTY(double fovNarrowZoom READ fovNarrowZoom WRITE setFovNarrowZoom NOTIFY fovZoomsChanged)

    // Indicators & Audio
    Q_PROPERTY(bool ledEnabled READ ledEnabled WRITE setLedEnabled NOTIFY ledChanged)
    Q_PROPERTY(int ledBrightness READ ledBrightness WRITE setLedBrightness NOTIFY ledChanged)
    Q_PROPERTY(int audioMode READ audioMode WRITE setAudioMode NOTIFY audioModeChanged)
    Q_PROPERTY(bool supportsLedControl READ supportsLedControl NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsLedBrightness READ supportsLedBrightness NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsAudioModes READ supportsAudioModes NOTIFY capabilitiesChanged)

public:
    explicit SystemViewModel(CameraWorker *worker = nullptr,
                            StateReconciler *reconciler = nullptr,
                            CapabilityService *caps = nullptr,
                            QObject *parent = nullptr);

    bool sleepOnExit() const { return m_settings.sleepOnExit; }
    int autoSleepIndex() const { return m_settings.autoSleepIdx; }
    int micSleepIndex() const { return m_settings.micSleepIdx; }
    int autoSleepDevice() const { return m_autoSleepDevice; }
    int micSleepDevice() const { return m_micSleepDevice; }
    bool gestureLowTraffic() const { return m_settings.gestureLowTraffic; }
    double fovMedZoom() const { return m_settings.fovMedZoom; }
    double fovNarrowZoom() const { return m_settings.fovNarrowZoom; }
    bool ledEnabled() const { return m_settings.ledEnabled; }
    int ledBrightness() const { return m_settings.ledBrightness; }
    int audioMode() const { return m_settings.audioMode; }
    bool supportsLedControl() const;
    bool supportsLedBrightness() const;
    bool supportsAudioModes() const;
    int streamFps() const { return m_streamFps; }
    QString appVersion() const;

    const AppSettings &settings() const { return m_settings; }
    void loadSettings(const AppSettings &s);
    Q_INVOKABLE void resetToDefaults();

public slots:
    void setSleepOnExit(bool on);
    void setAutoSleepIndex(int idx);
    void setMicSleepIndex(int idx);
    void setGestureLowTraffic(bool on);
    void setFovMedZoom(double val);
    void setFovNarrowZoom(double val);
    void setLedEnabled(bool on);
    void setLedBrightness(int level);
    void setAudioMode(int mode);
    void copyToClipboard(const QString &text);
    void applyPowerSettings(const QString &why = QStringLiteral("manual"));
    void onConnectionStateChanged(Obsbot::ConnectionState state, const Obsbot::DeviceIdentity &identity);
    void onTelemetryReceived(const Obsbot::DeviceTelemetry &telemetry);

signals:
    void sleepOnExitChanged();
    void autoSleepIndexChanged();
    void micSleepIndexChanged();
    void autoSleepDeviceChanged();
    void micSleepDeviceChanged();
    void gestureLowTrafficChanged();
    void fovZoomsChanged();
    void ledChanged();
    void audioModeChanged();
    void capabilitiesChanged();
    void streamFpsChanged();
    void settingsSaved();
    void defaultsReset();
    void logMessage(const QString &kind, const QString &message);

private:
    void persist();

    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    CapabilityService *m_caps = nullptr;
    AppSettings m_settings;
    ConnectionState m_connState = ConnectionState::Disconnected;
    RunStatus m_runStatus = RunStatus::Unknown;
    int m_autoSleepDevice = -1;
    int m_micSleepDevice = -1;
    int m_streamFps = 0;
};

} // namespace Obsbot
