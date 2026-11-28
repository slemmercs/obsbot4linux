#include "ConnectionViewModel.h"
#include "../CameraWorker.h"
#include "../service/CapabilityService.h"
#include "../service/EventBus.h"
#include "../service/StateReconciler.h"
#include <QMetaObject>

namespace Obsbot {

ConnectionViewModel::ConnectionViewModel(CameraWorker *worker,
                                         StateReconciler *reconciler,
                                         CapabilityService *caps,
                                         QObject *parent)
    : QObject(parent),
      m_worker(worker),
      m_reconciler(reconciler),
      m_caps(caps) {
    auto &bus = EventBus::instance();
    connect(&bus, &EventBus::connectionStateChanged, this, &ConnectionViewModel::onConnectionStateChanged);
    connect(&bus, &EventBus::deviceLost, this, &ConnectionViewModel::onDeviceLost);
    connect(&bus, &EventBus::telemetryReceived, this, &ConnectionViewModel::onTelemetryReceived);
}

void ConnectionViewModel::onConnectionStateChanged(ConnectionState state, const DeviceIdentity &identity) {
    m_state = state;
    m_identity = identity;
    if (m_state == ConnectionState::Connected) {
        m_statusText = QStringLiteral("Connected · %1").arg(m_identity.modelName);
    } else if (m_state == ConnectionState::Discovering) {
        m_statusText = QStringLiteral("Discovering…");
    } else {
        m_statusText = QStringLiteral("Disconnected");
    }
    emit connectionStateChanged();
    emit identityChanged();
    emit statusTextChanged();
}

void ConnectionViewModel::onDeviceLost(const QString &reason) {
    Q_UNUSED(reason);
    m_state = ConnectionState::Disconnected;
    m_statusText = QStringLiteral("Disconnected");
    emit connectionStateChanged();
    emit statusTextChanged();
}

void ConnectionViewModel::onTelemetryReceived(const DeviceTelemetry &telem) {
    if (m_runStatus != telem.runState) {
        m_runStatus = telem.runState;
        emit sleepingChanged();
    }
}

void ConnectionViewModel::wake() {
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdWake", Qt::QueuedConnection);
    }
}

void ConnectionViewModel::sleep() {
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSleep", Qt::QueuedConnection);
    }
}

void ConnectionViewModel::rescan() {
    if (m_worker) {
        m_state = ConnectionState::Discovering;
        m_statusText = QStringLiteral("Discovering…");
        emit connectionStateChanged();
        emit statusTextChanged();
        QMetaObject::invokeMethod(m_worker, "rescan", Qt::QueuedConnection, Q_ARG(int, 6000));
    }
}

void ConnectionViewModel::setAutoSleepIndex(int idx) {
    if (m_autoSleepIndex != idx) {
        m_autoSleepIndex = idx;
        emit autoSleepChanged();
    }
}

void ConnectionViewModel::setMicSleepIndex(int idx) {
    if (m_micSleepIndex != idx) {
        m_micSleepIndex = idx;
        emit micSleepChanged();
    }
}

} // namespace Obsbot
