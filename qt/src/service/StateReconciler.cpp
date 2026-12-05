#include "StateReconciler.h"
#include "EventBus.h"
#include <QTimer>
#include <cmath>

namespace Obsbot {

StateReconciler::StateReconciler(QObject *parent)
    : QObject(parent),
      m_clock([]() { return std::chrono::steady_clock::now(); }) {
    auto &bus = EventBus::instance();
    connect(&bus, &EventBus::telemetryReceived, this, [this](const DeviceTelemetry &telem) {
        if (telem.runState != RunStatus::Unknown) {
            onTelemetry(ControlKey::RunStatus, static_cast<int>(telem.runState), telem.timestamp);
        }
        if (telem.rawAiMode >= 0) {
            onTelemetry(ControlKey::AiTrackingMode, telem.rawAiMode, telem.timestamp);
        }
        if (telem.zoomValid) {
            onTelemetry(ControlKey::Zoom, telem.zoomRatio, telem.timestamp);
        }
        onTelemetry(ControlKey::FaceAutofocus, telem.faceAutofocus, telem.timestamp);
        onTelemetry(ControlKey::HdrMode, telem.hdrActive, telem.timestamp);
        if (telem.autoSleepSeconds >= 0) {
            onTelemetry(ControlKey::AutoSleepTimer, telem.autoSleepSeconds, telem.timestamp);
        }
        if (telem.micDuringSleep >= 0) {
            onTelemetry(ControlKey::MicDuringSleep, telem.micDuringSleep, telem.timestamp);
        }
        if (telem.aiTrackerSpeed > 0) {
            onTelemetry(ControlKey::TrackingSpeed, telem.aiTrackerSpeed, telem.timestamp);
        }
    });

    connect(&bus, &EventBus::commandExecuted, this, [this](const CommandResultEvent &event) {
        if (event.action.contains(QStringLiteral("ai"), Qt::CaseInsensitive) &&
            event.message.contains(QStringLiteral("disengaged"), Qt::CaseInsensitive)) {
            forceConfirmedValue(ControlKey::AiTrackingMode, 0);
            return;
        }

        FailureKind fail = event.success ? FailureKind::None : FailureKind::StateRejected;
        for (auto it = m_intents.begin(); it != m_intents.end(); ++it) {
            if (it.value().status == IntentStatus::Pending || it.value().status == IntentStatus::Slow) {
                bool matches = false;
                if (event.action.contains(QStringLiteral("ai"), Qt::CaseInsensitive) && it.key() == ControlKey::AiTrackingMode) matches = true;
                else if ((event.action == QStringLiteral("wake") || event.action == QStringLiteral("sleep")) && it.key() == ControlKey::RunStatus) matches = true;
                else if (event.action.contains(QStringLiteral("preset"), Qt::CaseInsensitive) && it.key() == ControlKey::PresetRecall) matches = true;
                else if (event.action.contains(QStringLiteral("zoom"), Qt::CaseInsensitive) && it.key() == ControlKey::Zoom) matches = true;
                else if (event.action.contains(QStringLiteral("hdr"), Qt::CaseInsensitive) && it.key() == ControlKey::HdrMode) matches = true;
                else if (event.action.contains(QStringLiteral("antiflick"), Qt::CaseInsensitive) && it.key() == ControlKey::AntiFlicker) matches = true;
                else if (event.action.contains(QStringLiteral("led"), Qt::CaseInsensitive) && (it.key() == ControlKey::LedControl || it.key() == ControlKey::LedBrightness)) matches = true;
                else if (event.action.contains(QStringLiteral("audio"), Qt::CaseInsensitive) && it.key() == ControlKey::AudioMode) matches = true;

                if (matches) {
                    onCommandCompleted(it.value().seq, event.success, fail, event.message);
                    break;
                }
            }
        }
    });

    auto *timer = new QTimer(this);
    timer->setInterval(100);
    connect(timer, &QTimer::timeout, this, [this]() { onTick(); });
    timer->start();
}

StateReconciler::StateReconciler(ClockFn clock, QObject *parent)
    : QObject(parent),
      m_clock(std::move(clock)) {
}

void StateReconciler::setClock(ClockFn clock) {
    m_clock = std::move(clock);
}

std::chrono::steady_clock::time_point StateReconciler::now() const {
    return m_clock ? m_clock() : std::chrono::steady_clock::now();
}

bool StateReconciler::valuesEqual(const ControlValue &a, const ControlValue &b) const {
    if (!a.isValid() || !b.isValid()) return a == b;
    if (a.typeId() == QMetaType::Double || b.typeId() == QMetaType::Double) {
        return std::abs(a.toDouble() - b.toDouble()) < 0.05;
    }
    return a == b;
}

uint64_t StateReconciler::stageIntent(ControlKey key, const ControlValue &desiredValue,
                                     std::chrono::milliseconds graceWindow,
                                     std::chrono::milliseconds hardTimeout) {
    const uint64_t seq = m_nextSeq++;
    const auto currentTime = now();

    PendingIntent intent;
    intent.seq = seq;
    intent.key = key;
    intent.desiredValue = desiredValue;
    intent.confirmedValue = m_confirmedValues.value(key, desiredValue);
    intent.issuedAt = currentTime;
    intent.graceDeadline = currentTime + graceWindow;
    intent.hardDeadline = currentTime + hardTimeout;
    intent.status = IntentStatus::Pending;

    m_intents[key] = intent;

    emit stateChanged(key, snapshot(key));
    return seq;
}

void StateReconciler::onTelemetry(ControlKey key, const ControlValue &value,
                                 std::chrono::steady_clock::time_point timestamp) {
    if (timestamp == std::chrono::steady_clock::time_point{}) {
        timestamp = now();
    }

    if (!m_intents.contains(key) || m_intents[key].status == IntentStatus::Idle) {
        m_confirmedValues[key] = value;
        ReconcileSnapshot snap;
        snap.key = key;
        snap.displayValue = value;
        snap.confirmedValue = value;
        snap.status = IntentStatus::Idle;
        snap.isSupported = m_supportedMap.value(key, true);
        emit stateChanged(key, snap);
        return;
    }

    auto &intent = m_intents[key];

    // Stale telemetry filtering: ignore status reports that predate intent dispatch
    if (timestamp < intent.issuedAt && !valuesEqual(value, intent.desiredValue)) {
        return;
    }

    if (valuesEqual(value, intent.desiredValue)) {
        intent.confirmedValue = value;
        intent.status = IntentStatus::Idle;
        m_confirmedValues[key] = value;
        emit stateChanged(key, snapshot(key));
    } else if (timestamp >= intent.issuedAt) {
        intent.confirmedValue = value;
        if (intent.status != IntentStatus::Pending) {
            intent.status = IntentStatus::Idle;
            m_confirmedValues[key] = value;
            emit stateChanged(key, snapshot(key));
        }
    }
}

void StateReconciler::onCommandCompleted(uint64_t seq, bool success,
                                        FailureKind failure,
                                        const QString &reason) {
    for (auto it = m_intents.begin(); it != m_intents.end(); ++it) {
        auto &intent = it.value();
        if (intent.seq != seq) continue;

        if (success) {
            if (intent.status == IntentStatus::Pending) {
                intent.status = IntentStatus::Idle;
                intent.confirmedValue = intent.desiredValue;
                m_confirmedValues[intent.key] = intent.desiredValue;
            }
        } else {
            intent.status = IntentStatus::RolledBack;
            intent.failureKind = failure;
            intent.failureReason = reason;

            if (failure == FailureKind::Unsupported) {
                m_supportedMap[intent.key] = false;
                emit capabilityDowngraded(intent.key, reason);
            }
        }

        emit stateChanged(intent.key, snapshot(intent.key));
        break;
    }
}

void StateReconciler::onTick(std::chrono::steady_clock::time_point currentTime) {
    if (currentTime == std::chrono::steady_clock::time_point{}) {
        currentTime = now();
    }

    for (auto it = m_intents.begin(); it != m_intents.end(); ++it) {
        auto &intent = it.value();
        if (intent.status == IntentStatus::Idle || intent.status == IntentStatus::RolledBack) {
            continue;
        }

        if (intent.status == IntentStatus::Pending && currentTime >= intent.graceDeadline) {
            intent.status = IntentStatus::Slow;
            emit stateChanged(intent.key, snapshot(intent.key));
        } else if (currentTime >= intent.hardDeadline) {
            intent.status = IntentStatus::RolledBack;
            intent.failureKind = FailureKind::TimedOut;
            intent.failureReason = QStringLiteral("Command confirmation timed out");
            emit stateChanged(intent.key, snapshot(intent.key));
        }
    }
}

ReconcileSnapshot StateReconciler::snapshot(ControlKey key) const {
    ReconcileSnapshot snap;
    snap.key = key;
    snap.isSupported = m_supportedMap.value(key, true);

    const auto confirmed = m_confirmedValues.value(key, ControlValue());
    snap.confirmedValue = confirmed;

    if (m_intents.contains(key)) {
        const auto &intent = m_intents[key];
        snap.status = intent.status;
        snap.lastFailure = intent.failureKind;
        snap.lastErrorMsg = intent.failureReason;

        if (intent.status == IntentStatus::Pending || intent.status == IntentStatus::Slow) {
            snap.displayValue = intent.desiredValue;
        } else {
            snap.displayValue = intent.confirmedValue;
        }
    } else {
        snap.status = IntentStatus::Idle;
        snap.displayValue = confirmed;
    }

    return snap;
}

void StateReconciler::forceConfirmedValue(ControlKey key, const ControlValue &value) {
    m_intents.remove(key);
    m_confirmedValues[key] = value;
    ReconcileSnapshot snap;
    snap.key = key;
    snap.displayValue = value;
    snap.confirmedValue = value;
    snap.status = IntentStatus::Idle;
    snap.isSupported = m_supportedMap.value(key, true);
    emit stateChanged(key, snap);
}

void StateReconciler::reset() {
    m_intents.clear();
}

} // namespace Obsbot
