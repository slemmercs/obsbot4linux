#include "SystemViewModel.h"
#include "../CameraWorker.h"
#include "../service/CapabilityService.h"
#include "../service/EventBus.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMetaObject>
#include <QTimer>

namespace Obsbot {

namespace {
const struct { int secs; const char *label; } kAutoSleep[] = {
    {0, "Device"}, {0, "Never"}, {120, "2 min"}, {300, "5 min"}, {600, "10 min"}, {1200, "20 min"},
};
constexpr int kPowerSettleDelayMs = 1200;
} // namespace

SystemViewModel::SystemViewModel(CameraWorker *worker, StateReconciler *reconciler, CapabilityService *caps, QObject *parent)
    : QObject(parent),
      m_worker(worker),
      m_reconciler(reconciler),
      m_caps(caps),
      m_settings(Settings::load()) {
    auto &bus = EventBus::instance();
    connect(&bus, &EventBus::connectionStateChanged, this, &SystemViewModel::onConnectionStateChanged);
    connect(&bus, &EventBus::telemetryReceived, this, &SystemViewModel::onTelemetryReceived);
    if (m_caps) {
        connect(m_caps, &CapabilityService::capabilityChanged, this, &SystemViewModel::capabilitiesChanged);
        connect(m_caps, &CapabilityService::profileChanged, this, &SystemViewModel::capabilitiesChanged);
    }
}

void SystemViewModel::loadSettings(const AppSettings &s) {
    m_settings = s;
    emit sleepOnExitChanged();
    emit autoSleepIndexChanged();
    emit micSleepIndexChanged();
    emit gestureLowTrafficChanged();
    emit fovZoomsChanged();
    emit ledChanged();
    emit audioModeChanged();
}

void SystemViewModel::persist() {
    AppSettings s = Settings::load();
    s.sleepOnExit = m_settings.sleepOnExit;
    s.autoSleepIdx = m_settings.autoSleepIdx;
    s.micSleepIdx = m_settings.micSleepIdx;
    s.gestureLowTraffic = m_settings.gestureLowTraffic;
    s.fovMedZoom = m_settings.fovMedZoom;
    s.fovNarrowZoom = m_settings.fovNarrowZoom;
    s.ledEnabled = m_settings.ledEnabled;
    s.ledBrightness = m_settings.ledBrightness;
    s.audioMode = m_settings.audioMode;
    Settings::save(s);
    m_settings = s;
    emit settingsSaved();
}

bool SystemViewModel::supportsLedControl() const {
    return m_caps ? m_caps->isSupported(ControlKey::LedControl) : true;
}

bool SystemViewModel::supportsLedBrightness() const {
    return m_caps ? m_caps->isSupported(ControlKey::LedBrightness) : false;
}

bool SystemViewModel::supportsAudioModes() const {
    return m_caps ? m_caps->isSupported(ControlKey::AudioMode) : false;
}

void SystemViewModel::setLedEnabled(bool on) {
    if (m_settings.ledEnabled != on) {
        m_settings.ledEnabled = on;
        persist();
        emit ledChanged();
        if (m_connState == ConnectionState::Connected && m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdSetLed", Qt::QueuedConnection,
                                      Q_ARG(bool, on),
                                      Q_ARG(int, m_settings.ledBrightness));
        }
    }
}

void SystemViewModel::setLedBrightness(int level) {
    if (m_settings.ledBrightness != level && level >= 0 && level <= 4) {
        m_settings.ledBrightness = level;
        persist();
        emit ledChanged();
        if (m_connState == ConnectionState::Connected && m_worker && m_settings.ledEnabled) {
            QMetaObject::invokeMethod(m_worker, "cmdSetLed", Qt::QueuedConnection,
                                      Q_ARG(bool, m_settings.ledEnabled),
                                      Q_ARG(int, level));
        }
    }
}

void SystemViewModel::setAudioMode(int mode) {
    if (m_settings.audioMode != mode && mode >= 0 && mode <= 2) {
        m_settings.audioMode = mode;
        persist();
        emit audioModeChanged();
        if (m_connState == ConnectionState::Connected && m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdSetAudioMode", Qt::QueuedConnection,
                                      Q_ARG(int, mode));
        }
    }
}

void SystemViewModel::setSleepOnExit(bool on) {
    if (m_settings.sleepOnExit != on) {
        m_settings.sleepOnExit = on;
        persist();
        emit sleepOnExitChanged();
    }
}

void SystemViewModel::setAutoSleepIndex(int idx) {
    if (idx < 0 || idx > 5 || idx == m_settings.autoSleepIdx) return;
    m_settings.autoSleepIdx = idx;
    persist();
    emit autoSleepIndexChanged();

    if (idx > 0 && m_connState == ConnectionState::Connected && m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetAutoSleep", Qt::QueuedConnection,
                                  Q_ARG(int, kAutoSleep[idx].secs),
                                  Q_ARG(QString, QString::fromLatin1(kAutoSleep[idx].label)));
    } else if (idx == 0) {
        emit logMessage(QStringLiteral("sys"), QStringLiteral("auto sleep: not managed by this app (camera keeps its current setting)"));
    }
}

void SystemViewModel::setMicSleepIndex(int idx) {
    if (idx < 0 || idx > 2 || idx == m_settings.micSleepIdx) return;
    m_settings.micSleepIdx = idx;
    persist();
    emit micSleepIndexChanged();

    if (idx > 0 && m_connState == ConnectionState::Connected && m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetMicSleep", Qt::QueuedConnection,
                                  Q_ARG(bool, idx == 2));
    } else if (idx == 0) {
        emit logMessage(QStringLiteral("sys"), QStringLiteral("mic during sleep: not managed by this app (camera keeps its current setting)"));
    }
}

void SystemViewModel::setGestureLowTraffic(bool on) {
    if (m_settings.gestureLowTraffic != on) {
        m_settings.gestureLowTraffic = on;
        persist();
        emit gestureLowTrafficChanged();

        if (m_connState == ConnectionState::Connected && m_worker) {
            QMetaObject::invokeMethod(m_worker, "setGestureFriendly", Qt::QueuedConnection,
                                      Q_ARG(bool, on));
        }
    }
}

void SystemViewModel::setFovMedZoom(double val) {
    val = std::clamp(val, 1.05, 1.50);
    if (std::abs(m_settings.fovMedZoom - val) > 0.001) {
        m_settings.fovMedZoom = val;
        persist();
        emit fovZoomsChanged();
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdConfigureFovZooms", Qt::QueuedConnection,
                                      Q_ARG(double, m_settings.fovMedZoom),
                                      Q_ARG(double, m_settings.fovNarrowZoom));
        }
    }
}

void SystemViewModel::setFovNarrowZoom(double val) {
    val = std::clamp(val, 1.10, 2.00);
    if (std::abs(m_settings.fovNarrowZoom - val) > 0.001) {
        m_settings.fovNarrowZoom = val;
        persist();
        emit fovZoomsChanged();
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "cmdConfigureFovZooms", Qt::QueuedConnection,
                                      Q_ARG(double, m_settings.fovMedZoom),
                                      Q_ARG(double, m_settings.fovNarrowZoom));
        }
    }
}

QString SystemViewModel::appVersion() const {
#ifdef APP_VERSION
    return QStringLiteral(APP_VERSION);
#else
    return QStringLiteral("dev");
#endif
}

void SystemViewModel::copyToClipboard(const QString &text) {
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        emit logMessage(QStringLiteral("sys"), QStringLiteral("log copied to clipboard (%1 chars)").arg(text.size()));
    }
}

void SystemViewModel::applyPowerSettings(const QString &why) {
    if (m_connState != ConnectionState::Connected || m_runStatus == RunStatus::Asleep || !m_worker) return;

    const int as = m_settings.autoSleepIdx;
    if (as > 0 && as <= 5) {
        QMetaObject::invokeMethod(m_worker, "cmdSetAutoSleep", Qt::QueuedConnection,
                                  Q_ARG(int, kAutoSleep[as].secs),
                                  Q_ARG(QString, QString::fromLatin1(kAutoSleep[as].label)));
    }
    if (m_settings.micSleepIdx > 0) {
        QMetaObject::invokeMethod(m_worker, "cmdSetMicSleep", Qt::QueuedConnection,
                                  Q_ARG(bool, m_settings.micSleepIdx == 2));
    }
    if (supportsLedControl()) {
        QMetaObject::invokeMethod(m_worker, "cmdSetLed", Qt::QueuedConnection,
                                  Q_ARG(bool, m_settings.ledEnabled),
                                  Q_ARG(int, m_settings.ledBrightness));
    }
    if (supportsAudioModes()) {
        QMetaObject::invokeMethod(m_worker, "cmdSetAudioMode", Qt::QueuedConnection,
                                  Q_ARG(int, m_settings.audioMode));
    }
    emit logMessage(QStringLiteral("sys"), QStringLiteral("device settings applied (%1)").arg(why));
}

void SystemViewModel::onConnectionStateChanged(ConnectionState state, const DeviceIdentity &identity) {
    Q_UNUSED(identity);
    const bool wasConnected = (m_connState == ConnectionState::Connected);
    m_connState = state;
    if (!wasConnected && m_connState == ConnectionState::Connected) {
        QTimer::singleShot(kPowerSettleDelayMs, this, [this]() {
            applyPowerSettings(QStringLiteral("connect"));
        });
    }
}

void SystemViewModel::onTelemetryReceived(const DeviceTelemetry &telem) {
    const RunStatus prevRun = m_runStatus;
    m_runStatus = telem.runState;

    if (prevRun == RunStatus::Asleep && m_runStatus == RunStatus::Awake) {
        QTimer::singleShot(kPowerSettleDelayMs, this, [this]() {
            applyPowerSettings(QStringLiteral("wake"));
        });
    }

    if (m_autoSleepDevice != telem.autoSleepSeconds) {
        m_autoSleepDevice = telem.autoSleepSeconds;
        emit autoSleepDeviceChanged();
    }
    if (m_micSleepDevice != telem.micDuringSleep) {
        m_micSleepDevice = telem.micDuringSleep;
        emit micSleepDeviceChanged();
    }
    if (m_streamFps != telem.streamFps) {
        m_streamFps = telem.streamFps;
        emit streamFpsChanged();
    }
}

void SystemViewModel::resetToDefaults() {
    m_settings = AppSettings{};
    Settings::save(m_settings);
    emit sleepOnExitChanged();
    emit autoSleepIndexChanged();
    emit micSleepIndexChanged();
    emit gestureLowTrafficChanged();
    emit fovZoomsChanged();
    emit defaultsReset();
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdConfigureFovZooms", Qt::QueuedConnection,
                                  Q_ARG(double, m_settings.fovMedZoom),
                                  Q_ARG(double, m_settings.fovNarrowZoom));
        QMetaObject::invokeMethod(m_worker, "cmdResetToDefaults", Qt::QueuedConnection);
    }
}

} // namespace Obsbot
