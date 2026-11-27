#pragma once

#include "../domain/DeviceTypes.h"
#include "../domain/ReconciliationTypes.h"
#include <QObject>

namespace Obsbot {

class EventBus : public QObject {
    Q_OBJECT
public:
    static EventBus &instance();

    explicit EventBus(QObject *parent = nullptr);

signals:
    // Device & Lifecycle
    void connectionStateChanged(Obsbot::ConnectionState state, const Obsbot::DeviceIdentity &identity);
    void deviceLost(const QString &reason);

    // Telemetry & Control
    void telemetryReceived(const Obsbot::DeviceTelemetry &telemetry);
    void controlStateChanged(Obsbot::ControlKey key, const Obsbot::ReconcileSnapshot &snapshot);
    void capabilityDowngraded(Obsbot::ControlKey key, const QString &reason);

    // Diagnostics & Audit
    void commandExecuted(const Obsbot::CommandResultEvent &event);
    void logMessage(const Obsbot::LogEvent &event);

    // Preset events
    void presetModified(int index, const QString &deviceKey);
};

} // namespace Obsbot
