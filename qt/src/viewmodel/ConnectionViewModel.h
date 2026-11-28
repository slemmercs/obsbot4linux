#pragma once

#include "../domain/DeviceTypes.h"
#include <QObject>

class CameraWorker;

namespace Obsbot {

class CapabilityService;
class StateReconciler;

class ConnectionViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(int connectionState READ connectionState NOTIFY connectionStateChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectionStateChanged)
    Q_PROPERTY(bool discovering READ discovering NOTIFY connectionStateChanged)
    Q_PROPERTY(bool sleeping READ sleeping NOTIFY sleepingChanged)
    Q_PROPERTY(int runState READ runState NOTIFY sleepingChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString modelName READ modelName NOTIFY identityChanged)
    Q_PROPERTY(int enumId READ enumId NOTIFY identityChanged)
    Q_PROPERTY(QString serialNumber READ serialNumber NOTIFY identityChanged)
    Q_PROPERTY(QString firmwareVersion READ firmwareVersion NOTIFY identityChanged)
    Q_PROPERTY(QString connectionMode READ connectionMode NOTIFY identityChanged)
    Q_PROPERTY(int autoSleepIndex READ autoSleepIndex WRITE setAutoSleepIndex NOTIFY autoSleepChanged)
    Q_PROPERTY(int micSleepIndex READ micSleepIndex WRITE setMicSleepIndex NOTIFY micSleepChanged)

public:
    explicit ConnectionViewModel(CameraWorker *worker,
                                 StateReconciler *reconciler,
                                 CapabilityService *caps,
                                 QObject *parent = nullptr);

    int connectionState() const { return static_cast<int>(m_state); }
    bool connected() const { return m_state == ConnectionState::Connected; }
    bool discovering() const { return m_state == ConnectionState::Discovering; }
    bool sleeping() const { return m_runStatus == RunStatus::Asleep; }
    int runState() const { return static_cast<int>(m_runStatus); }
    QString statusText() const { return m_statusText; }

    QString modelName() const { return m_identity.modelName; }
    int enumId() const { return m_identity.rawEnumId; }
    QString serialNumber() const { return m_identity.serialNumber; }
    QString firmwareVersion() const { return m_identity.firmwareVersion; }
    QString connectionMode() const { return m_identity.connectionMode; }

    int autoSleepIndex() const { return m_autoSleepIndex; }
    void setAutoSleepIndex(int idx);

    int micSleepIndex() const { return m_micSleepIndex; }
    void setMicSleepIndex(int idx);

public slots:
    void wake();
    void sleep();
    void rescan();

signals:
    void connectionStateChanged();
    void sleepingChanged();
    void statusTextChanged();
    void identityChanged();
    void autoSleepChanged();
    void micSleepChanged();

private slots:
    void onConnectionStateChanged(Obsbot::ConnectionState state, const Obsbot::DeviceIdentity &identity);
    void onDeviceLost(const QString &reason);
    void onTelemetryReceived(const Obsbot::DeviceTelemetry &telemetry);

private:
    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    CapabilityService *m_caps = nullptr;

    ConnectionState m_state = ConnectionState::Disconnected;
    RunStatus m_runStatus = RunStatus::Unknown;
    DeviceIdentity m_identity;
    QString m_statusText;
    int m_autoSleepIndex = 0;
    int m_micSleepIndex = 0;
};

} // namespace Obsbot
