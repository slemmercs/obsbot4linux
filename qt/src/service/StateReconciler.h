#pragma once

#include "../domain/ReconciliationTypes.h"
#include <QObject>
#include <QMap>
#include <functional>

namespace Obsbot {

class StateReconciler : public QObject {
    Q_OBJECT
public:
    using ClockFn = std::function<std::chrono::steady_clock::time_point()>;

    explicit StateReconciler(QObject *parent = nullptr);
    explicit StateReconciler(ClockFn clock, QObject *parent = nullptr);

    // Override clock for deterministic unit testing
    void setClock(ClockFn clock);
    std::chrono::steady_clock::time_point now() const;

    // User dispatches a new desired value for a control
    uint64_t stageIntent(ControlKey key, const ControlValue &desiredValue,
                         std::chrono::milliseconds graceWindow = std::chrono::milliseconds(500),
                         std::chrono::milliseconds hardTimeout = std::chrono::milliseconds(3000));

    // Telemetry received from camera status push or getter
    void onTelemetry(ControlKey key, const ControlValue &value,
                     std::chrono::steady_clock::time_point timestamp = {});

    // SDK command finished execution
    void onCommandCompleted(uint64_t seq, bool success,
                            FailureKind failure = FailureKind::None,
                            const QString &reason = QString());

    // Watchdog evaluation (transitions Pending -> Slow -> RolledBack on timeout)
    void onTick(std::chrono::steady_clock::time_point currentTime = {});

    // Current state snapshot for UI bindings
    ReconcileSnapshot snapshot(ControlKey key) const;

    // Force confirm a value and clear any pending intent (e.g. on auto-disengaging AI)
    void forceConfirmedValue(ControlKey key, const ControlValue &value);

    // Reset all pending intents (e.g. on disconnect)
    void reset();

signals:
    void stateChanged(ControlKey key, const Obsbot::ReconcileSnapshot &snapshot);
    void capabilityDowngraded(ControlKey key, const QString &reason);

private:
    ClockFn m_clock;
    uint64_t m_nextSeq = 1;
    QMap<ControlKey, PendingIntent> m_intents;
    QMap<ControlKey, ControlValue> m_confirmedValues;
    QMap<ControlKey, bool> m_supportedMap;

    bool valuesEqual(const ControlValue &a, const ControlValue &b) const;
};

} // namespace Obsbot
