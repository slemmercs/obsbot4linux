#pragma once

#include <QObject>
#include <QString>
#include "../Settings.h"
#include "../domain/DeviceTypes.h"

class CameraWorker;

namespace Obsbot {

class StateReconciler;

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

public:
    explicit SystemViewModel(CameraWorker *worker = nullptr, StateReconciler *reconciler = nullptr, QObject *parent = nullptr);

    bool sleepOnExit() const { return m_settings.sleepOnExit; }
    void setSleepOnExit(bool on);

    int autoSleepIndex() const { return m_settings.autoSleepIdx; }
    void setAutoSleepIndex(int idx);

    int micSleepIndex() const { return m_settings.micSleepIdx; }
    void setMicSleepIndex(int idx);

    int autoSleepDevice() const { return m_autoSleepDevice; }
    int micSleepDevice() const { return m_micSleepDevice; }

    bool gestureLowTraffic() const { return m_settings.gestureLowTraffic; }
    void setGestureLowTraffic(bool on);

    int streamFps() const { return m_streamFps; }
    QString appVersion() const;

    const AppSettings &settings() const { return m_settings; }
    void loadSettings(const AppSettings &s);
    Q_INVOKABLE void resetToDefaults();

public slots:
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
    void streamFpsChanged();
    void settingsSaved();
    void logMessage(const QString &kind, const QString &message);

private:
    void persist();

    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    AppSettings m_settings;
    ConnectionState m_connState = ConnectionState::Disconnected;
    RunStatus m_runStatus = RunStatus::Unknown;
    int m_autoSleepDevice = -1;
    int m_micSleepDevice = -1;
    int m_streamFps = 0;
};

} // namespace Obsbot
