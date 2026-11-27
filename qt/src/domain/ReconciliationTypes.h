#pragma once

#include "DeviceProfile.h"
#include <QVariant>
#include <QString>
#include <chrono>

namespace Obsbot {

enum class IntentStatus {
    Idle,       // Confirmed state matches camera
    Pending,    // Dispatched, waiting for initial ACK / grace window
    Slow,       // In-flight physical move or convergence (gimbal motion, preset travel)
    RolledBack  // Command rejected, state reverted to last confirmed
};

enum class FailureKind {
    None,
    Unsupported,    // Permanent SDK/firmware rejection; triggers capability downgrade
    StateRejected,  // Transient rejection (e.g. command issued while camera is asleep)
    TimedOut,       // Hard deadline exceeded without convergence
    TransportError  // USB/SDK communication drop
};

using ControlValue = QVariant;

struct PendingIntent {
    uint64_t seq = 0;
    ControlKey key = ControlKey::RunStatus;
    ControlValue desiredValue;
    ControlValue confirmedValue;
    std::chrono::steady_clock::time_point issuedAt{};
    std::chrono::steady_clock::time_point graceDeadline{}; // Transition from Pending -> Slow
    std::chrono::steady_clock::time_point hardDeadline{};  // Hard timeout rollback
    IntentStatus status = IntentStatus::Idle;
    FailureKind failureKind = FailureKind::None;
    QString failureReason;
};

struct ReconcileSnapshot {
    ControlKey key = ControlKey::RunStatus;
    ControlValue displayValue;
    ControlValue confirmedValue;
    IntentStatus status = IntentStatus::Idle;
    bool isSupported = true;
    FailureKind lastFailure = FailureKind::None;
    QString lastErrorMsg;
};

} // namespace Obsbot
