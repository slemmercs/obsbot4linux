#include "CameraWorker.h"

#include <QDateTime>
#include <QMetaObject>
#include <QTimer>

#include <cmath>
#include <string>
#include <thread>

#include "hal/ObsbotSdkBridge.h"
#include "service/EventBus.h"
#include <dev/devs.hpp>

namespace {

// Gimbal safety clamps (degrees) — identical bounds to the validated GTK PoC.
constexpr float kPitchMin = -90.0f, kPitchMax = 90.0f;
constexpr float kYawMin = -120.0f, kYawMax = 120.0f;
// Stale-AI-status grace after a confirmed AI-off (device pushes lag 2–3 s).
constexpr qint64 kAiOffGraceMs = 5000;
// Gesture-friendly status cadence: one status refresh per this interval while
// gesture control is on. The camera's gesture recognizer is suppressed by the
// SDK's ~2–3 s status polling (hardware-confirmed via the quiet-test), so the
// refresh becomes a short enable→one push→disable duty cycle, leaving the USB
// control channel quiet ~90+% of the time.
constexpr int kStatusDutyMs = 15000;

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// RunState enum mirrored by CameraController: 0=Unknown, 1=Awake, 2=Asleep.
int runStateFromDev(int devStatus) {
    switch (devStatus) {
    case Device::DevStatusRun:   return 1;   // Awake
    case Device::DevStatusSleep: return 2;   // Asleep
    default:                     return 0;   // Unknown / Privacy
    }
}

const char *productName(ObsbotProductType t) {
    switch (t) {
    case ObsbotProdTiny:      return "Tiny";
    case ObsbotProdTiny4k:    return "Tiny4K";
    case ObsbotProdTiny2:     return "Tiny2";
    case ObsbotProdTiny2Lite: return "Tiny2Lite";
    case ObsbotProdTinySE:    return "TinySE";
    case ObsbotProdTiny3:     return "Tiny3";
    case ObsbotProdTiny3Lite: return "Tiny3Lite";
    case ObsbotProdMeet:      return "Meet";
    case ObsbotProdMeet4k:    return "Meet4K";
    case ObsbotProdTailAir:   return "TailAir";
    default:                  return "Unknown";
    }
}

const char *devModeName(Device::DevMode m) {
    switch (m) {
    case Device::DevModeUvc: return "UVC";
    case Device::DevModeNet: return "Net";
    case Device::DevModeMtp: return "MTP";
    case Device::DevModeBle: return "BLE";
    default:                 return "Unknown";
    }
}

} // namespace

CameraWorker::CameraWorker(QObject *parent) : QObject(parent) {}

CameraWorker::~CameraWorker() = default;

void CameraWorker::setCameraDevice(std::unique_ptr<Obsbot::ICameraDevice> dev) {
    m_cameraDevice = std::move(dev);
}

void CameraWorker::init() {
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(200);
    connect(m_pollTimer, &QTimer::timeout, this, &CameraWorker::pollTick);

    connect(this, &CameraWorker::commandResult, this, [](const QString &action, bool ok, int rc, const QString &message) {
        Obsbot::EventBus::instance().commandExecuted(Obsbot::CommandResultEvent{action, ok, rc, message});
    });

    // Deadman stop: if no fresh velocity command arrives within this window
    // (e.g. the UI thread stalls, or the drag handler fails to deliver a stop),
    // halt the gimbal automatically. Restarted on every cmdGimbalVelocity call.
    m_velocityWatchdog = new QTimer(this);
    m_velocityWatchdog->setSingleShot(true);
    m_velocityWatchdog->setInterval(400);
    connect(m_velocityWatchdog, &QTimer::timeout, this, [this]() {
        if (m_velocityActive) {
            emit logLine("warn", QStringLiteral("ptz velocity: deadman timeout — auto-stopped"));
            cmdGimbalStop();
        }
    });

    // Gesture-friendly duty cycle: periodically open a one-push status window
    // (see setGestureFriendly / onSdkStatus for the close).
    m_statusDutyTimer = new QTimer(this);
    m_statusDutyTimer->setInterval(kStatusDutyMs);
    connect(m_statusDutyTimer, &QTimer::timeout, this, [this]() {
        if (m_shuttingDown || !m_cameraDevice || m_quiet) return;
        m_awaitingDutyPush = true;
        m_cameraDevice->enableStatusCallback(true);
    });
}

// ---------------------------------------------------------------------------
// Discovery (non-blocking poll on the worker's own event loop)
// ---------------------------------------------------------------------------
void CameraWorker::startDiscovery(int waitMs) {
    if (m_shuttingDown) return;
    m_pollTimeoutMs = waitMs > 0 ? waitMs : 6000;
    m_pollElapsedMs = 0;

    Devices &devs = Devices::get();
    devs.setEnableMdnsScan(false);   // USB only for this app

    // One-time device plug/unplug callback (hot-unplug handling, CODE_REVIEW #6).
    if (!m_devChangedRegistered) {
        devs.setDevChangedCallback(
            [this](std::string sn, bool plugged, void *) {
                const QString qsn = QString::fromStdString(sn);
                QMetaObject::invokeMethod(
                    this, [this, qsn, plugged]() { onDevChanged(qsn, plugged); },
                    Qt::QueuedConnection);
            },
            this);
        m_devChangedRegistered = true;
    }

    emit logLine("net", QStringLiteral("discovery: started (USB, timeout %1 ms)").arg(m_pollTimeoutMs));
    m_pollTimer->start();
}

void CameraWorker::rescan(int waitMs) {
    if (m_shuttingDown) return;
    emit logLine("net", QStringLiteral("rescan requested"));
    startDiscovery(waitMs);
}

void CameraWorker::pollTick() {
    if (m_shuttingDown) { m_pollTimer->stop(); return; }

    std::shared_ptr<Device> found;
    for (const auto &d : Devices::get().getDevList()) {
        if (d && !d->devSn().empty()) { found = d; break; }
    }
    if (found) {
        m_pollTimer->stop();
        bindDevice(found);
        return;
    }

    m_pollElapsedMs += m_pollTimer->interval();
    if (m_pollElapsedMs % 1000 == 0) {
        emit logLine("net", QStringLiteral("discovery: polling for device … (%1/%2 ms)")
                                .arg(m_pollElapsedMs).arg(m_pollTimeoutMs));
    }
    if (m_pollElapsedMs >= m_pollTimeoutMs) {
        m_pollTimer->stop();
        emit logLine("warn", QStringLiteral("discovery: timeout after %1 ms — no device").arg(m_pollTimeoutMs));
        emit connectionResolved(false, {}, {}, {}, {}, -1);
        Obsbot::EventBus::instance().connectionStateChanged(Obsbot::ConnectionState::Disconnected, {});
    }
}

void CameraWorker::bindDevice(const std::shared_ptr<Device> &d) {
    m_cameraDevice = std::make_unique<Obsbot::ObsbotSdkBridge>(d);
    m_sn = QString::fromStdString(d->devSn());

    const QString product = productName(d->productType());
    const QString fw = QString::fromStdString(d->devVersion());
    const QString mode = devModeName(d->devMode());
    const int enumId = static_cast<int>(d->productType());

    // Subscribe to the periodic status push (~2–3 s) for run/AI/zoom state.
    d->setDevStatusCallbackFunc(&CameraWorker::sdkStatusTrampoline, this);
    m_cameraDevice->setEventNotifyCallback([this](int type, const void *res, int len) {
        CameraWorker::sdkDevEventTrampoline(this, type, res, len);
    });
    m_cameraDevice->enableStatusCallback(true);

    emit logLine("ok", QStringLiteral("connected: %1  (SN %2, fw %3, %4)")
                           .arg(product, m_sn, fw, mode));
    emit connectionResolved(true, product, m_sn, fw, mode, enumId);

    Obsbot::EventBus::instance().connectionStateChanged(
        Obsbot::ConnectionState::Connected, m_cameraDevice->identity());

    // Initialize lifecycle based on device run state
    Device::CameraStatus st = d->cameraStatus();
    if (st.tiny.dev_status == Device::DevStatusSleep) {
        transitionLifecycle(Obsbot::DeviceLifecycle::Sleeping);
    } else {
        transitionLifecycle(Obsbot::DeviceLifecycle::LoadingState);
        refreshZoom();
        cmdReadImageParams();
        transitionLifecycle(Obsbot::DeviceLifecycle::Ready);
    }

    // Query on-device presets to align hardware and local storage
    std::array<Obsbot::CameraPreset, 3> hwPresets{};
    if (m_cameraDevice->getHardwarePresets(hwPresets) == 0) {
        emit hardwarePresetsRead(hwPresets);
    }
}

// ---------------------------------------------------------------------------
// Status push: SDK thread -> hop to worker thread -> emit to GUI thread
// ---------------------------------------------------------------------------
void CameraWorker::sdkStatusTrampoline(void *param, const void *data) {
    if (!param || !data) return;
    auto *self = static_cast<CameraWorker *>(param);
    const auto *st = static_cast<const Device::CameraStatus *>(data);
    const int run = st->tiny.dev_status;
    const int ai = st->tiny.ai_mode;
    const int aiSub = st->tiny.ai_sub_mode;       // framing sub-mode (0=normal/full, 1=upper, 2=closeup)
    const int face = st->tiny.face_auto_focus;   // face autofocus 0/1
    const int hdr = st->tiny.hdr;                // hdr 0/1
    const int hdrSup = st->tiny.hdr_support;     // hdr supported in current mode 0/1
    const int fps = st->tiny.fps;                // current video stream fps
    const int sleepMicro = st->tiny.sleep_micro; // mic during sleep 0/1 (readback for cmdSetMicSleep)
    const int autoSleep = st->tiny.auto_sleep_time; // seconds, 0=never (readback for cmdSetAutoSleep)
    const int voiceCtrl = st->tiny.voice_ctrl;
    const int voiceLang = st->tiny.voice_ctrl_language;
    const int trackerSpeed = st->tiny.ai_tracker_speed;
    // Do NOT touch SDK/Qt state here — just marshal onto the worker thread.
    QMetaObject::invokeMethod(
        self, [self, run, ai, aiSub, face, hdr, hdrSup, fps, sleepMicro, autoSleep, voiceCtrl, voiceLang, trackerSpeed]() {
            self->onSdkStatus(run, ai, aiSub, face, hdr, hdrSup, fps, sleepMicro, autoSleep, voiceCtrl, voiceLang, trackerSpeed);
        },
        Qt::QueuedConnection);
}

void CameraWorker::sdkDevEventTrampoline(void *param, int32_t event_type, const void *result, int32_t len) {
    if (!param) return;
    auto *self = static_cast<CameraWorker *>(param);
    uint32_t val = 0;
    if (result && len >= 1) {
        if (len >= 4) {
            val = *reinterpret_cast<const uint32_t *>(result);
        } else {
            val = *reinterpret_cast<const uint8_t *>(result);
        }
    }
    QMetaObject::invokeMethod(
        self, [self, event_type, val, len]() {
            self->onDevEventNotify(event_type, val, len);
        },
        Qt::QueuedConnection);
}

void CameraWorker::onDevEventNotify(int eventType, uint32_t val, int len) {
    if (m_shuttingDown || !m_cameraDevice) return;
    emit logLine("info", QStringLiteral("device push event: type=%1 val=%2 len=%3").arg(eventType).arg(val).arg(len));
    // Target tracking state change events:
    // 2007 (0x7d7, kEvtInfoTargetLoss): target loss or target state changed
    // 1017 (0x3f9): target selection toggled
    // 20 (0x14) / 45 (0x2d): raw Remo event codes
    if (eventType == 2007 || eventType == 1017 || eventType == 20 || eventType == 45) {
        int mode = 0, sub = 0;
        m_cameraDevice->getAiMode(mode, sub);
        bool active = (mode > 0);
        if (val == 1) active = true;
        else if (val == 0 || val == 2) active = false;

        m_aiTracking = active;
        m_latestTelemetry.rawAiMode = active ? (mode > 0 ? mode : m_lastAiOnMode) : Device::AiWorkModeNone;
        if (sub > 0) m_latestTelemetry.rawAiSubMode = sub;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
        emit statusUpdate(
            static_cast<int>(m_latestTelemetry.runState),
            m_latestTelemetry.rawAiMode,
            m_latestTelemetry.rawAiSubMode,
            m_latestTelemetry.zoomRatio,
            true
        );
        emit logLine("ok", QStringLiteral("gesture tracking target: %1 (event %2, val %3)").arg(active ? "active (locked)" : "inactive (unlocked)").arg(eventType).arg(val));
    }
}

void CameraWorker::onSdkStatus(int runStatus, int aiMode, int aiSubMode, int faceFocus, int hdr, int hdrSupport, int fps, int sleepMicro, int autoSleepSec, int voiceCtrl, int voiceLang, int trackerSpeed) {
    if (m_shuttingDown || !m_cameraDevice) return;
    // In low-traffic mode, keep the SDK status callback active so active_flag_=1 in libdev
    // and device push events are always received.
    if (m_gestureFriendly) {
        m_awaitingDutyPush = false;
    }
    if (m_quiet) return;   // gesture diagnostic: no reads, no signals, no traffic
    // aiMode>0 means some AI mode is engaged (includes AiWorkModeSwitching=6).
    // Treating "switching" as tracking is the safe choice for the gimbal guard.
    //
    const bool isTiny3 = (m_cameraDevice && (m_cameraDevice->identity().rawEnumId == 18 || m_cameraDevice->identity().rawEnumId == 19));

    if (isTiny3) {
        int mode = 0, sub = 0;
        if (m_cameraDevice->getAiMode(mode, sub) == 0) {
            aiMode = mode;
            if (sub > 0) aiSubMode = sub;
            else aiSubMode = m_latestTelemetry.rawAiSubMode;
            m_aiTracking = (mode > 0);
        } else {
            aiMode = m_aiTracking ? m_lastAiOnMode : Device::AiWorkModeNone;
            aiSubMode = m_latestTelemetry.rawAiSubMode;
        }
    } else {
        // Stale-push suppression during grace windows for legacy Tiny devices.
        if (aiMode > Device::AiWorkModeNone
            && m_aiOffGrace.isValid() && m_aiOffGrace.elapsed() < kAiOffGraceMs) {
            aiMode = Device::AiWorkModeNone;   // stale on-push during grace window
        } else if (aiMode <= Device::AiWorkModeNone
                   && m_aiOnGrace.isValid() && m_aiOnGrace.elapsed() < kAiOffGraceMs) {
            aiMode = m_lastAiOnMode;           // stale off-push during grace window
        } else if (aiMode <= Device::AiWorkModeNone) {
            m_aiOffGrace.invalidate();         // device caught up; graces settled
        } else {
            m_aiOnGrace.invalidate();
        }
        m_aiTracking = (aiMode > Device::AiWorkModeNone);
    }

    // Refresh real zoom from the getter (1.0–2.0). Runs on the worker thread,
    // serialized with commands — never on the SDK callback thread.
    double z = 0.0;
    const bool zok = (m_cameraDevice->getZoom(z) == 0);
    const int normRun = runStateFromDev(runStatus);
    const int effectiveAiSub = isTiny3 ? m_latestTelemetry.rawAiSubMode : aiSubMode;
    emit statusUpdate(normRun, aiMode, effectiveAiSub, z, zok);
    emit auxStatus(faceFocus != 0, hdr != 0, hdrSupport != 0, fps, sleepMicro, autoSleepSec);
    emit voiceControlStatus(voiceCtrl, voiceLang);
    emit trackSpeedStatus(trackerSpeed);

    Obsbot::DeviceTelemetry telem = m_latestTelemetry;
    switch (normRun) {
    case 1: telem.runState = Obsbot::RunStatus::Awake; break;
    case 2: telem.runState = Obsbot::RunStatus::Asleep; break;
    default: telem.runState = Obsbot::RunStatus::Unknown; break;
    }
    telem.rawAiMode = aiMode;
    if (!isTiny3) {
        telem.rawAiSubMode = aiSubMode;
    }
    telem.zoomRatio = z;
    telem.zoomValid = zok;
    telem.faceAutofocus = (faceFocus != 0);
    telem.hdrActive = (hdr != 0);
    telem.hdrSupported = (hdrSupport != 0);
    telem.streamFps = fps;
    telem.micDuringSleep = sleepMicro;
    telem.autoSleepSeconds = autoSleepSec;
    telem.voiceCtrlMask = static_cast<uint8_t>(voiceCtrl);
    telem.voiceCtrlLang = static_cast<uint8_t>(voiceLang);
    telem.aiTrackerSpeed = static_cast<uint8_t>(trackerSpeed);
    telem.timestamp = std::chrono::steady_clock::now();
    m_latestTelemetry = telem;
    Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);

    // Keep lifecycle aligned with device run state (ignore sleep reports while actively waking)
    if (normRun == 2) {
        if (m_lifecycle != Obsbot::DeviceLifecycle::Sleeping 
            && m_lifecycle != Obsbot::DeviceLifecycle::Waking 
            && m_lifecycle != Obsbot::DeviceLifecycle::Disconnected) {
            transitionLifecycle(Obsbot::DeviceLifecycle::Sleeping);
        }
    } else if (normRun == 1) {
        if (m_lifecycle == Obsbot::DeviceLifecycle::Sleeping) {
            transitionLifecycle(Obsbot::DeviceLifecycle::LoadingState);
            transitionLifecycle(Obsbot::DeviceLifecycle::Ready);
        }
    }
}

void CameraWorker::onDevChanged(const QString &sn, bool plugged) {
    if (m_shuttingDown) return;
    if (!plugged) {
        // Unplug. If it's our device (or we can no longer see any), drop it.
        if (m_cameraDevice && (sn == m_sn || sn.isEmpty())) {
            transitionLifecycle(Obsbot::DeviceLifecycle::Disconnected);
            if (m_wakePollTimer) {
                m_wakePollTimer->stop();
            }
            emit logLine("warn", QStringLiteral("device unplugged (SN %1)").arg(m_sn));
            m_cameraDevice->enableStatusCallback(false);
            m_cameraDevice.reset();
            m_aiTracking = false;
            emit deviceLost(QStringLiteral("USB unplug"));
            Obsbot::EventBus::instance().deviceLost(QStringLiteral("USB unplug"));
            Obsbot::EventBus::instance().connectionStateChanged(Obsbot::ConnectionState::Disconnected, {});
        }
    } else if (!m_cameraDevice) {
        emit logLine("net", QStringLiteral("device plugged in (SN %1) — reconnecting").arg(sn));
        startDiscovery(m_pollTimeoutMs);
    }
}

// ---------------------------------------------------------------------------
// Command helpers
// ---------------------------------------------------------------------------
void CameraWorker::transitionLifecycle(Obsbot::DeviceLifecycle newState) {
    if (m_lifecycle == newState) return;
    const char *stateNames[] = {"Disconnected", "Sleeping", "Waking", "LoadingState", "Ready", "Fault"};
    const char *oldName = stateNames[static_cast<int>(m_lifecycle)];
    const char *newName = stateNames[static_cast<int>(newState)];
    m_lifecycle = newState;
    ++m_lifecycleGen;
    emit logLine("lifecycle", QStringLiteral("lifecycle: %1 → %2 (gen %3)")
                                  .arg(QString::fromLatin1(oldName), QString::fromLatin1(newName))
                                  .arg(m_lifecycleGen));
    qDebug("[worker] lifecycle: %s -> %s (gen %llu)", oldName, newName, static_cast<unsigned long long>(m_lifecycleGen));
}


bool CameraWorker::requireDevice(const QString &action) {
    if (m_cameraDevice && m_cameraDevice->isConnected()) return true;
    emit commandResult(action, false, -1, QStringLiteral("no device connected"));
    emit logLine("warn", action + QStringLiteral(": no device connected"));
    return false;
}

bool CameraWorker::aiOwnsGimbal(const QString &action) {
    if (!m_aiTracking) return false;
    // When manual gimbal movement or preset recall is requested while AI tracking
    // is active, automatically disengage AI tracking first per SDK requirements.
    const bool disengaged = ensureAiDisengagedForManualMove(action);
    if (!disengaged) {
        const QString msg = QStringLiteral("blocked: AI tracking owns the gimbal and could not be disengaged");
        emit commandResult(action, false, -1, msg);
        emit logLine("warn", action + QStringLiteral(": ") + msg);
        return true;
    }
    return false;
}

bool CameraWorker::ensureAiDisengagedForManualMove(const QString &action) {
    if (!m_aiTracking && m_latestTelemetry.rawAiMode <= Device::AiWorkModeNone) return true;
    emit logLine("cmd", QStringLiteral("%1: disengaging AI tracking for manual gimbal move").arg(action));
    const int rc = m_cameraDevice->setAiMode(Obsbot::AiTrackingMode::None, 0);
    const bool ok = (rc == 0);
    if (ok) {
        m_cameraDevice->gimbalStop();
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        m_aiTracking = false;
        m_aiOffGrace.start();
        m_aiOnGrace.invalidate();
        m_latestTelemetry.rawAiMode = 0;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
        emit commandResult(QStringLiteral("manual ai mode"), true, rc, QStringLiteral("disengaged for manual gimbal move"));
        emit logLine("ok", QStringLiteral("AI tracking disengaged for manual gimbal move"));
    } else {
        emit logLine("warn", QStringLiteral("failed to disengage AI tracking rc=%1").arg(rc));
    }
    return ok;
}

void CameraWorker::refreshZoom() {
    if (!m_cameraDevice) return;
    double z = 0.0;
    const bool ok = (m_cameraDevice->getZoom(z) == 0);
    emit zoomUpdate(z, ok);
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------
void CameraWorker::cmdWake() {
    const QString a = QStringLiteral("wake");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ wake"));

    if (m_wakePollTimer) {
        m_wakePollTimer->stop();
    }

    transitionLifecycle(Obsbot::DeviceLifecycle::Waking);
    const uint64_t thisGen = m_lifecycleGen;

    const int rc = m_cameraDevice->wake();
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, ok ? QStringLiteral("waking") : QStringLiteral("failed"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("wake  rc=%1").arg(rc));

    if (!ok) {
        transitionLifecycle(Obsbot::DeviceLifecycle::Fault);
        return;
    }

    if (!m_wakePollTimer) {
        m_wakePollTimer = new QTimer(this);
    }
    m_wakePollTicks = 0;
    m_wakePollTimer->disconnect();
    connect(m_wakePollTimer, &QTimer::timeout, this, [this, thisGen]() {
        if (m_lifecycleGen != thisGen || m_lifecycle != Obsbot::DeviceLifecycle::Waking) {
            m_wakePollTimer->stop();
            return;
        }

        m_wakePollTicks++;

        Obsbot::GimbalAttitude att{};
        const int attRc = m_cameraDevice ? m_cameraDevice->getGimbalAttitude(att) : -1;
        // Pitch < 60° means camera head has raised from downward park (~84°)
        if (attRc == 0 && att.pitchDeg < 60.0) {
            m_wakePollTimer->stop();
            transitionLifecycle(Obsbot::DeviceLifecycle::LoadingState);
            refreshZoom();
            cmdReadImageParams();
            transitionLifecycle(Obsbot::DeviceLifecycle::Ready);
            emit commandResult(QStringLiteral("wake"), true, 0, QStringLiteral("awake and leveled"));
            emit logLine("ok", QStringLiteral("camera awake and leveled (pitch %1°)").arg(att.pitchDeg, 0, 'f', 1));
            statusPulse();
            return;
        }

        // Timeout after 25 ticks * 100ms = 2.5 seconds
        if (m_wakePollTicks >= 25) {
            m_wakePollTimer->stop();
            emit logLine("warn", QStringLiteral("wake unpark check timed out — proceeding to Ready"));
            transitionLifecycle(Obsbot::DeviceLifecycle::Ready);
            statusPulse();
        }
    });
    m_wakePollTimer->start(100);
}

void CameraWorker::cmdSleep() {
    const QString a = QStringLiteral("sleep");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ sleep"));

    if (m_wakePollTimer) {
        m_wakePollTimer->stop();
    }

    transitionLifecycle(Obsbot::DeviceLifecycle::Sleeping);
    m_cameraDevice->gimbalStop();
    const int rc = m_cameraDevice->sleep();
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, ok ? QStringLiteral("asleep") : QStringLiteral("failed"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("sleep  rc=%1").arg(rc));
    statusPulse();
}

void CameraWorker::cmdCenter() {
    const QString a = QStringLiteral("center");
    if (!requireDevice(a)) return;
    if (m_lifecycle != Obsbot::DeviceLifecycle::Ready) {
        const QString msg = (m_lifecycle == Obsbot::DeviceLifecycle::Sleeping)
                                ? QStringLiteral("Camera is asleep — wake camera first")
                                : QStringLiteral("Camera is busy or not ready");
        emit commandResult(a, false, -1, msg);
        emit logLine("warn", QStringLiteral("%1: rejected (%2)").arg(a, msg));
        return;
    }
    if (aiOwnsGimbal(a)) return;                 // CODE_REVIEW #4
    emit logLine("cmd", QStringLiteral("→ center"));
    const int rc = m_cameraDevice->gimbalReset();       // bounded reset to home
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, ok ? QStringLiteral("centered") : QStringLiteral("failed"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("center  rc=%1").arg(rc));
    statusPulse();   // refresh guard/UI state promptly in low-traffic mode
}

void CameraWorker::slewGimbal(float targetPitch, float targetYaw, float speed,
                              const QString &action,
                              std::function<void()> onSettled) {
    if (!m_cameraDevice) return;

    Obsbot::GimbalAttitude att{};
    int settleMs = 800;
    if (m_cameraDevice->getGimbalAttitude(att) == 0) {
        const float dPitch = std::abs(targetPitch - static_cast<float>(att.pitchDeg));
        const float dYaw = std::abs(targetYaw - static_cast<float>(att.yawDeg));
        const float maxDelta = std::max(dPitch, dYaw);
        const float spd = (speed > 0.0f) ? speed : 30.0f;
        settleMs = std::clamp(static_cast<int>((maxDelta / spd) * 1000.0f + 250.0f), 300, 3000);
    }

    const float np = clampf(targetPitch, kPitchMin, kPitchMax);
    const float ny = clampf(targetYaw, kYawMin, kYawMax);
    const int rc = m_cameraDevice->gimbalPtzCtrl(0.0, np, ny, 0.0, speed, speed);
    if (rc != 0) {
        emit logLine("warn", QStringLiteral("%1: gimbalPtzCtrl failed rc=%2").arg(action).arg(rc));
        return;
    }

    const uint64_t currentGen = m_lifecycleGen;
    QTimer::singleShot(settleMs, this, [this, currentGen, action, onSettled]() {
        if (m_lifecycleGen != currentGen || m_lifecycle != Obsbot::DeviceLifecycle::Ready) {
            return;
        }
        if (onSettled) {
            onSettled();
        } else if (!m_velocityActive && !m_aiTracking) {
            // Mandatory holding brake: Tiny 3 gimbal MCU loses position-hold torque
            // after a speed-position slew unless actively commanded to 0 speed.
            const int rcStop = m_cameraDevice->gimbalStop();
            emit logLine(rcStop == 0 ? "ok" : "warn",
                         QStringLiteral("%1: slew settled, gimbal locked rc=%2").arg(action).arg(rcStop));
        }
    });
}

void CameraWorker::cmdNudge(int dir, double stepDeg, double speed) {
    const char *names[] = {"ptz up", "ptz down", "ptz left", "ptz right"};
    const QString a = QString::fromLatin1(dir >= 0 && dir < 4 ? names[dir] : "ptz");
    if (!requireDevice(a)) return;
    if (m_lifecycle != Obsbot::DeviceLifecycle::Ready) {
        const QString msg = (m_lifecycle == Obsbot::DeviceLifecycle::Sleeping)
                                ? QStringLiteral("Camera is asleep — wake camera first")
                                : QStringLiteral("Camera is busy or not ready");
        emit commandResult(a, false, -1, msg);
        emit logLine("warn", QStringLiteral("%1: rejected (%2)").arg(a, msg));
        return;
    }
    if (aiOwnsGimbal(a)) return;                 // CODE_REVIEW #4

    // Direction → axis sign. INVERTED vs the GTK PoC per Rex's hardware test
    // (Rex finding #1): up = -pitch, down = +pitch, left = -yaw, right = +yaw.
    float pitchSign = 0.0f, yawSign = 0.0f;
    switch (dir) {
    case 0: pitchSign = -1.0f; break;  // up
    case 1: pitchSign = +1.0f; break;  // down
    case 2: yawSign = -1.0f; break;    // left
    case 3: yawSign = +1.0f; break;    // right
    }

    const float step = static_cast<float>(stepDeg);
    const float spd = static_cast<float>(speed);
    emit logLine("cmd", QStringLiteral("→ %1 (%2°, spd %3)").arg(a).arg(step, 0, 'f', 0).arg(spd, 0, 'f', 0));

    Obsbot::GimbalAttitude att{};
    const int rc = m_cameraDevice->getGimbalAttitude(att);
    if (rc != 0) {
        emit commandResult(a, false, rc, QStringLiteral("read attitude failed"));
        emit logLine("warn", a + QStringLiteral(": read attitude failed rc=%1").arg(rc));
        return;
    }
    const float pitch = static_cast<float>(att.pitchDeg), yaw = static_cast<float>(att.yawDeg);
    const float np = clampf(pitch + pitchSign * step, kPitchMin, kPitchMax);
    const float ny = clampf(yaw + yawSign * step, kYawMin, kYawMax);

    slewGimbal(np, ny, spd, a);
    emit commandResult(a, true, 0,
                       QStringLiteral("pitch %1→%2, yaw %3→%4")
                           .arg(pitch, 0, 'f', 1).arg(np, 0, 'f', 1)
                           .arg(yaw, 0, 'f', 1).arg(ny, 0, 'f', 1));
    emit logLine("ok",
                 QStringLiteral("%1: pitch %2→%3, yaw %4→%5  rc=0")
                     .arg(a).arg(pitch, 0, 'f', 1).arg(np, 0, 'f', 1)
                     .arg(yaw, 0, 'f', 1).arg(ny, 0, 'f', 1));
    statusPulse();
}

void CameraWorker::cmdZoom(double delta, bool absolute, double absVal, const QString &action) {
    if (!requireDevice(action)) return;
    emit logLine("cmd", QStringLiteral("→ %1").arg(action));

    double cur = 1.0;
    const bool haveCur = (m_cameraDevice->getZoom(cur) == 0);

    double target;
    if (absolute) {
        // CODE_REVIEW #10: the 1x reset must set 1.0 even if the getter fails —
        // the target is a constant and does not depend on the current reading.
        target = absVal;
    } else {
        if (!haveCur) {
            emit commandResult(action, false, -1, QStringLiteral("read zoom failed"));
            emit logLine("warn", action + QStringLiteral(": read zoom failed"));
            return;
        }
        target = cur + delta;
    }
    target = clampf(static_cast<float>(target), 1.0f, 2.0f);

    const int rc = m_cameraDevice->setZoom(target);
    const bool ok = (rc == 0);

    // Re-read the ACTUAL zoom after the command so the UI never sticks (Rex #6).
    refreshZoom();

    emit commandResult(action, ok, rc,
                       QStringLiteral("%1x → %2x")
                           .arg(haveCur ? cur : target, 0, 'f', 2).arg(target, 0, 'f', 2));
    emit logLine(ok ? "ok" : "warn",
                 QStringLiteral("%1: → %2x  rc=%3").arg(action).arg(target, 0, 'f', 2).arg(rc));
}

void CameraWorker::cmdSetFov(int fovType, const QString &label) {
    const QString a = QStringLiteral("fov");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ fov %1 (%2)").arg(label).arg(fovType));
    const int rc = m_cameraDevice->setFov(fovType);
    const bool ok = (rc == 0);
    if (ok && fovType >= 0 && fovType <= 2) {
        m_latestTelemetry.fov = fovType;
        double z = 1.0;
        if (m_cameraDevice->getZoom(z) == 0) {
            m_latestTelemetry.zoomRatio = z;
            m_latestTelemetry.zoomValid = true;
            emit zoomUpdate(z, true);
        }
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
    emit commandResult(a, ok, rc, label);
    emit logLine(ok ? "ok" : "warn", QStringLiteral("fov %1  rc=%2").arg(label).arg(rc));
    statusPulse();
}

void CameraWorker::cmdConfigureFovZooms(double med, double narrow) {
    m_fovMedZoom = clampf(static_cast<float>(med), 1.05f, 1.50f);
    m_fovNarrowZoom = clampf(static_cast<float>(narrow), 1.10f, 2.00f);
    if (m_cameraDevice) {
        m_cameraDevice->setFovZoomRatios(m_fovMedZoom, m_fovNarrowZoom);
    }
    // If camera is currently in Medium (1) or Narrow (2) FOV, re-apply the crop live
    if (m_latestTelemetry.fov == 1 || m_latestTelemetry.fov == 2) {
        cmdSetFov(m_latestTelemetry.fov, m_latestTelemetry.fov == 1 ? QStringLiteral("Med") : QStringLiteral("Narrow"));
    }
}

void CameraWorker::cmdSetAi(int mode, int subMode, const QString &action) {
    if (!requireDevice(action)) return;
    if (m_lifecycle != Obsbot::DeviceLifecycle::Ready) {
        const QString msg = (m_lifecycle == Obsbot::DeviceLifecycle::Sleeping)
                                ? QStringLiteral("Camera is asleep — wake camera first")
                                : QStringLiteral("Camera is busy or not ready");
        emit commandResult(action, false, -1, msg);
        emit logLine("warn", QStringLiteral("%1: rejected (%2)").arg(action, msg));
        return;
    }
    if (m_latestTelemetry.rawAiMode == 6 && mode != 0) {
        emit logLine("warn", QStringLiteral("camera is switching AI modes — command deferred"));
        emit commandResult(action, false, -1, QStringLiteral("switching"));
        return;
    }
    emit logLine("cmd", QStringLiteral("→ %1").arg(action));
    const int rc = m_cameraDevice->setAiMode(static_cast<Obsbot::AiTrackingMode>(mode), subMode);
    const bool ok = (rc == 0);
    if (ok) {
        if (mode == 0) {
            m_cameraDevice->gimbalStop();
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        }
        m_aiTracking = (mode != 0);   // optimistic; status push confirms
        // Open the matching one-shot stale-push grace window (see onSdkStatus).
        if (mode == 0) {
            m_aiOffGrace.start();
            m_aiOnGrace.invalidate();
        } else {
            m_aiOnGrace.start();
            m_lastAiOnMode = mode;
            m_aiOffGrace.invalidate();
        }
        m_latestTelemetry.rawAiMode = mode;
        m_latestTelemetry.rawAiSubMode = subMode;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
    emit commandResult(action, ok, rc, ok ? QStringLiteral("applied") : QStringLiteral("rejected"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("%1  rc=%2").arg(action).arg(rc));
    statusPulse();   // AI mode change should reach the UI promptly in low-traffic mode
}

void CameraWorker::cmdSetFace(bool on) {
    const QString a = QStringLiteral("face focus");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ face focus %1").arg(on ? "on" : "off"));
    const int rc = m_cameraDevice->setFaceFocus(on);
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, on ? QStringLiteral("on") : QStringLiteral("off"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("face focus %1  rc=%2").arg(on ? "on" : "off").arg(rc));
    if (ok) {
        m_latestTelemetry.faceAutofocus = on;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetGesture(bool on, bool lowTraffic) {
    cmdSetGestureGranular(on, on, on, false, 2.0, lowTraffic);
}

void CameraWorker::cmdSetGestureGranular(bool masterOn, bool targetSelect, bool zoomToggle, bool dynamicZoom, double zoomFactor, bool lowTraffic) {
    const QString a = QStringLiteral("gesture");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ gesture: master=%1 target=%2 zoom=%3 dynZoom=%4 factor=%5x")
                            .arg(masterOn ? "on" : "off")
                            .arg(targetSelect ? "on" : "off")
                            .arg(zoomToggle ? "on" : "off")
                            .arg(dynamicZoom ? "on" : "off")
                            .arg(zoomFactor, 0, 'f', 1));
    const int rc = m_cameraDevice->setGestureGranular(masterOn, targetSelect, zoomToggle, dynamicZoom, zoomFactor);
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, ok ? QStringLiteral("applied") : QStringLiteral("rejected"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("gesture %1  rc=%2").arg(masterOn ? "on" : "off").arg(rc));
    if (ok)
        setGestureFriendly(masterOn && lowTraffic);
}

void CameraWorker::cmdSetHdr(bool on) {
    const QString a = QStringLiteral("hdr");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ hdr %1").arg(on ? "on" : "off"));
    const int rc = m_cameraDevice->setHdr(on);
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, on ? QStringLiteral("on") : QStringLiteral("off"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("hdr %1  rc=%2").arg(on ? "on" : "off").arg(rc));
    if (ok) {
        m_latestTelemetry.hdrActive = on;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetAutoSleep(int seconds, const QString &label) {
    const QString a = QStringLiteral("auto sleep");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ auto sleep: %1").arg(label));
    const int rc = m_cameraDevice->setAutoSleepTimer(seconds);
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, label);
    emit logLine(ok ? "ok" : "warn", QStringLiteral("auto sleep %1  rc=%2%3")
                                         .arg(label).arg(rc)
                                         .arg(ok ? QString()
                                                 : QStringLiteral(" — device may not support this (SDK docs omit the Tiny 3)")));
    if (ok) {
        m_latestTelemetry.autoSleepSeconds = seconds;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
    statusPulse();   // fetch the auto_sleep_time readback promptly in low-traffic mode
}

void CameraWorker::cmdSetMicSleep(bool on) {
    const QString a = QStringLiteral("mic in sleep");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ mic during sleep: %1").arg(on ? "on" : "muted"));
    const int rc = m_cameraDevice->setMicDuringSleep(on);
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, on ? QStringLiteral("on") : QStringLiteral("muted"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("mic during sleep %1  rc=%2%3")
                                         .arg(on ? "on" : "muted").arg(rc)
                                         .arg(ok ? QString()
                                                 : QStringLiteral(" — device may not support this (SDK docs omit the Tiny 3)")));
    if (ok) {
        m_latestTelemetry.micDuringSleep = on ? 1 : 0;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
    statusPulse();   // fetch the sleep_micro readback promptly in low-traffic mode
}

void CameraWorker::cmdSetImage(const QString &param, int value) {
    if (!requireDevice(param)) return;
    const int v = value < 0 ? 0 : (value > 100 ? 100 : value);   // SDK range 0–100
    const int rc = m_cameraDevice->setImageParam(param, v);
    const bool ok = (rc == 0);
    emit commandResult(param, ok, rc, QString::number(v));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("%1 = %2  rc=%3").arg(param).arg(v).arg(rc));
    if (ok) {
        if (param == QLatin1String("brightness")) m_latestTelemetry.brightness = v;
        else if (param == QLatin1String("contrast")) m_latestTelemetry.contrast = v;
        else if (param == QLatin1String("saturation")) m_latestTelemetry.saturation = v;
        else if (param == QLatin1String("sharpness")) m_latestTelemetry.sharpness = v;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetWhiteBalance(int mode, int tempK) {
    const QString a = QStringLiteral("white balance");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ white balance %1 (%2K)")
                            .arg(mode == 0 ? "auto" : "manual")
                            .arg(tempK));
    const int rc = m_cameraDevice->setWhiteBalance(mode == 0 ? Obsbot::WhiteBalanceMode::Auto : Obsbot::WhiteBalanceMode::Manual, tempK);
    const bool ok = (rc == 0);
    emit commandResult(a, ok, rc, ok ? QStringLiteral("applied") : QStringLiteral("rejected"));
    emit logLine(ok ? "ok" : "warn", QStringLiteral("white balance %1  rc=%2").arg(mode == 0 ? "auto" : "manual").arg(rc));
    if (ok) {
        emit whiteBalanceParams(mode, tempK);
        m_latestTelemetry.wbMode = mode;
        m_latestTelemetry.wbTemp = tempK;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetExposureMode(int mode) {
    dispatchDeviceCommand(QStringLiteral("exposure mode"),
                          QStringLiteral("exposure mode %1").arg(mode),
                          [this, mode] { return m_cameraDevice->setExposureMode(mode); });
}

void CameraWorker::cmdSetExposureAbsolute(int shutterTime, bool autoEnabled) {
    const QString a = QStringLiteral("exposure absolute");
    const QString detail = QStringLiteral("exposure shutter=%1 auto=%2").arg(shutterTime).arg(autoEnabled);
    if (dispatchDeviceCommand(a, detail, [this, shutterTime, autoEnabled] {
            return m_cameraDevice->setExposureAbsolute(shutterTime, autoEnabled);
        })) {
        emit exposureStatus(autoEnabled ? 2 : 1, shutterTime, autoEnabled, false);
        m_latestTelemetry.exposureValid = true;
        m_latestTelemetry.exposureAuto = autoEnabled;
        m_latestTelemetry.exposureShutter = shutterTime;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetFaceAe(bool enabled) {
    const QString a = QStringLiteral("face ae");
    const QString detail = QStringLiteral("face ae %1").arg(enabled ? "on" : "off");
    if (dispatchDeviceCommand(a, detail, [this, enabled] {
            return m_cameraDevice->setFaceAe(enabled);
        })) {
        m_latestTelemetry.faceAe = enabled;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetAntiFlicker(int freq) {
    const QString a = QStringLiteral("antiflicker");
    const QString detail = QStringLiteral("antiflicker %1").arg(freq);
    if (dispatchDeviceCommand(a, detail, [this, freq] {
            return m_cameraDevice->setAntiFlicker(static_cast<Obsbot::AntiFlickerMode>(freq));
        })) {
        m_latestTelemetry.antiFlicker = freq;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetLed(bool enabled, int brightness) {
    const QString a = QStringLiteral("led");
    const QString detail = QStringLiteral("led %1 brightness %2").arg(enabled ? "on" : "off").arg(brightness);
    if (dispatchDeviceCommand(a, detail, [this, enabled, brightness] {
            int rc = m_cameraDevice->setLedEnabled(enabled);
            if (rc == 0 && enabled && brightness > 0) {
                m_cameraDevice->setLedBrightness(brightness);
            }
            return rc;
        })) {
        m_latestTelemetry.ledEnabled = enabled;
        m_latestTelemetry.ledBrightness = brightness;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetAudioMode(int mode) {
    const QString a = QStringLiteral("audio mode");
    const QString detail = QStringLiteral("audio mode %1").arg(mode);
    if (dispatchDeviceCommand(a, detail, [this, mode] {
            return m_cameraDevice->setAudioMode(static_cast<Obsbot::AudioMode>(mode));
        })) {
        m_latestTelemetry.audioMode = mode;
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetTrackSpeed(int speedType) {
    const QString a = QStringLiteral("track speed");
    const QString detail = QStringLiteral("track speed %1").arg(speedType);
    if (dispatchDeviceCommand(a, detail, [this, speedType] {
            return m_cameraDevice->setTrackSpeed(speedType);
        })) {
        emit trackSpeedStatus(speedType);
        m_latestTelemetry.aiTrackerSpeed = static_cast<uint8_t>(speedType);
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetVoiceControlState(int cmd, int state) {
    const QString a = QStringLiteral("voice control state");
    const QString detail = QStringLiteral("voice cmd %1 state %2").arg(cmd).arg(state);
    if (dispatchDeviceCommand(a, detail, [this, cmd, state] {
            return m_cameraDevice->setVoiceControlState(cmd, state);
        })) {
        if (cmd >= 0 && cmd <= 7) {
            if (state != 0) {
                m_latestTelemetry.voiceCtrlMask |= static_cast<uint8_t>(1 << cmd);
            } else {
                m_latestTelemetry.voiceCtrlMask &= ~static_cast<uint8_t>(1 << cmd);
            }
        }
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdSetVoiceControlLanguage(int lang) {
    const QString a = QStringLiteral("voice control lang");
    const QString detail = QStringLiteral("voice lang %1").arg(lang == 1 ? "English" : "Chinese");
    if (dispatchDeviceCommand(a, detail, [this, lang] {
            return m_cameraDevice->setVoiceControlLanguage(lang);
        })) {
        m_latestTelemetry.voiceCtrlLang = static_cast<uint8_t>(lang);
        m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
        Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    }
}

void CameraWorker::cmdReadImageParams() {
    if (!m_cameraDevice) return;
    int b = 50, c = 50, s = 50, sh = 50;
    m_cameraDevice->getImageParams(b, c, s, sh);
    emit imageParams(b, c, s, sh);

    m_latestTelemetry.brightness = b;
    m_latestTelemetry.contrast = c;
    m_latestTelemetry.saturation = s;
    m_latestTelemetry.sharpness = sh;

    Obsbot::WhiteBalanceMode wbMode = Obsbot::WhiteBalanceMode::Auto;
    int tempK = 5000;
    if (m_cameraDevice->getWhiteBalance(wbMode, tempK) == 0) {
        const int modeInt = (wbMode == Obsbot::WhiteBalanceMode::Auto ? 0 : 1);
        emit whiteBalanceParams(modeInt, tempK);
        m_latestTelemetry.wbMode = modeInt;
        m_latestTelemetry.wbTemp = tempK;
    }

    int shutter = 33;
    bool autoExp = true;
    if (m_cameraDevice->getExposureAbsolute(shutter, autoExp) == 0) {
        emit exposureStatus(autoExp ? 2 : 1, shutter, autoExp, true);
        m_latestTelemetry.exposureValid = true;
        m_latestTelemetry.exposureAuto = autoExp;
        m_latestTelemetry.exposureShutter = shutter;
    }
    m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
    Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
}

void CameraWorker::cmdPresetCapture(int idx, int currentFov, bool aiTrack, int framing, const QString &presetName) {
    const QString a = QStringLiteral("preset %1 save").arg(idx + 1);
    if (!requireDevice(a)) return;
    if (m_lifecycle != Obsbot::DeviceLifecycle::Ready) {
        const QString msg = (m_lifecycle == Obsbot::DeviceLifecycle::Sleeping)
                                ? QStringLiteral("Camera is asleep — wake camera first")
                                : QStringLiteral("Camera is busy or not ready");
        emit commandResult(a, false, -1, msg);
        emit logLine("warn", QStringLiteral("%1: rejected (%2)").arg(a, msg));
        return;
    }
    emit logLine("cmd", QStringLiteral("→ %1").arg(a));
    Obsbot::GimbalAttitude att{};
    if (m_cameraDevice->getGimbalAttitude(att) != 0) {
        emit commandResult(a, false, -1, QStringLiteral("read attitude failed"));
        emit logLine("warn", a + QStringLiteral(": read attitude failed"));
        return;
    }
    double z = 1.0;
    m_cameraDevice->getZoom(z);   // best-effort; falls back to 1.0

    // Try saving to hardware on-device memory as well
    const QString cleanName = presetName.trimmed().isEmpty() ? QStringLiteral("Preset %1").arg(idx + 1) : presetName.trimmed();
    const int hwRc = m_cameraDevice->saveHardwarePreset(idx, att.pitchDeg, att.yawDeg, z, cleanName, aiTrack, framing);
    if (hwRc == 0) {
        emit logLine("ok", QStringLiteral("preset %1: saved to camera hardware memory").arg(idx + 1));
    } else {
        emit logLine("sys", QStringLiteral("preset %1: hardware save rc=%2 (stored in local app profile)").arg(idx + 1).arg(hwRc));
    }

    emit presetCaptured(idx, att.pitchDeg, att.yawDeg, z, currentFov, aiTrack, framing);
    emit commandResult(a, true, 0, QStringLiteral("captured pitch %1, yaw %2, %3x")
                                       .arg(att.pitchDeg, 0, 'f', 1).arg(att.yawDeg, 0, 'f', 1).arg(z, 0, 'f', 2));
    emit logLine("ok", a + QStringLiteral(": captured"));
}

void CameraWorker::cmdPresetRename(int idx, const QString &name) {
    if (idx < 0 || idx >= 3) return;
    const QString a = QStringLiteral("preset %1 rename").arg(idx + 1);
    if (!requireDevice(a)) return;
    const QString cleanName = name.trimmed().isEmpty() ? QStringLiteral("Preset %1").arg(idx + 1) : name.trimmed();
    emit logLine("cmd", QStringLiteral("→ %1 '%2'").arg(a, cleanName));

    std::array<Obsbot::CameraPreset, 3> hwPresets{};
    double pitch = 0.0, yaw = 0.0, zoom = 1.0;
    bool aiTrack = false;
    int framing = 0;
    if (m_cameraDevice->getHardwarePresets(hwPresets) == 0 && hwPresets[idx].set) {
        pitch = hwPresets[idx].pitchDeg;
        yaw = hwPresets[idx].yawDeg;
        zoom = hwPresets[idx].zoomRatio;
        aiTrack = hwPresets[idx].aiTrack;
        framing = hwPresets[idx].framing;
    } else {
        Obsbot::GimbalAttitude att{};
        if (m_cameraDevice->getGimbalAttitude(att) == 0) {
            pitch = att.pitchDeg;
            yaw = att.yawDeg;
        }
        m_cameraDevice->getZoom(zoom);
    }

    const int hwRc = m_cameraDevice->saveHardwarePreset(idx, pitch, yaw, zoom, cleanName, aiTrack, framing);
    if (hwRc == 0) {
        emit logLine("ok", QStringLiteral("preset %1: renamed on hardware to '%2'").arg(idx + 1).arg(cleanName));
    } else {
        emit logLine("sys", QStringLiteral("preset %1: hardware rename rc=%2").arg(idx + 1).arg(hwRc));
    }
}

void CameraWorker::cmdPresetClear(int idx) {
    const QString a = QStringLiteral("preset %1 clear").arg(idx + 1);
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ %1").arg(a));
    const int rc = m_cameraDevice->deleteHardwarePreset(idx);
    emit logLine(rc == 0 ? "ok" : "warn", QStringLiteral("preset %1: cleared from camera hardware memory rc=%2").arg(idx + 1).arg(rc));
}

void CameraWorker::cmdPresetGo(int idx, double pitch, double yaw, double zoom, int fov, bool aiTrack, int framing, double speed) {
    const QString a = QStringLiteral("preset %1 go").arg(idx + 1);
    if (!requireDevice(a)) return;
    if (m_lifecycle != Obsbot::DeviceLifecycle::Ready) {
        const QString msg = (m_lifecycle == Obsbot::DeviceLifecycle::Sleeping)
                                ? QStringLiteral("Camera is asleep — wake camera first")
                                : QStringLiteral("Camera is busy or not ready");
        emit commandResult(a, false, -1, msg);
        emit logLine("warn", QStringLiteral("%1: rejected (%2)").arg(a, msg));
        return;
    }

    // Disengage AI tracking first if active, so gimbal can slew to preset coordinates cleanly
    if (m_aiTracking || m_latestTelemetry.rawAiMode > Device::AiWorkModeNone) {
        ensureAiDisengagedForManualMove(a);
    }

    emit logLine("cmd", QStringLiteral("→ %1").arg(a));

    const float np = clampf(static_cast<float>(pitch), kPitchMin, kPitchMax);
    const float ny = clampf(static_cast<float>(yaw), kYawMin, kYawMax);

    std::function<void()> onSettled = nullptr;
    if (aiTrack) {
        onSettled = [this, idx, framing]() {
            const int rcAi = m_cameraDevice->setAiMode(Obsbot::AiTrackingMode::Human, framing);
            m_aiTracking = (rcAi == 0);
            m_aiOnGrace.start();
            m_aiOffGrace.invalidate();
            m_latestTelemetry.rawAiMode = (rcAi == 0) ? 2 : 0;
            m_latestTelemetry.rawAiSubMode = framing;
            m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
            Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
            emit logLine(rcAi == 0 ? "ok" : "warn",
                         QStringLiteral("preset %1: AI tracking engaged (framing %2) rc=%3")
                             .arg(idx + 1).arg(framing).arg(rcAi));
        };
    }

    slewGimbal(np, ny, static_cast<float>(speed), a, onSettled);

    if (fov >= 0 && fov <= 2) {
        const int rcFov = m_cameraDevice->setFov(fov);
        emit logLine(rcFov == 0 ? "ok" : "warn", QStringLiteral("preset %1: set FOV %2 rc=%3").arg(idx + 1).arg(fov).arg(rcFov));
        // Give UVC XU FOV pipeline brief settle time before Remo zoom command to avoid ISP race
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    float tz = clampf(static_cast<float>(zoom), 1.0f, 2.0f);
    // If preset saved a specific FOV crop, ensure zoom ratio doesn't reset it back to wide
    if (fov == 1 && tz < static_cast<float>(m_fovMedZoom)) tz = static_cast<float>(m_fovMedZoom);
    else if (fov == 2 && tz < static_cast<float>(m_fovNarrowZoom)) tz = static_cast<float>(m_fovNarrowZoom);
    const int rcZoom = m_cameraDevice->setZoom(tz);
    emit logLine(rcZoom == 0 ? "ok" : "warn", QStringLiteral("preset %1: set zoom %2x rc=%3").arg(idx + 1).arg(tz, 0, 'f', 2).arg(rcZoom));
    refreshZoom();

    emit commandResult(a, true, 0,
                       QStringLiteral("recalled pitch %1, yaw %2, %3x").arg(np, 0, 'f', 1).arg(ny, 0, 'f', 1).arg(tz, 0, 'f', 2));
    emit logLine("ok", QStringLiteral("%1  rc=0").arg(a));
    statusPulse();
}

void CameraWorker::cmdResetToDefaults() {
    const QString a = QStringLiteral("reset settings");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ resetting settings to defaults…"));

    // Disengage AI tracking
    m_cameraDevice->setAiMode(Obsbot::AiTrackingMode::None, 0);
    m_aiTracking = false;
    m_aiOffGrace.start();
    m_aiOnGrace.invalidate();

    // Settle gimbal MCU before position reset
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    // Center gimbal and reset zoom
    m_cameraDevice->gimbalReset();
    m_cameraDevice->setZoom(1.0);

    // Reset image parameters to defaults (50) and white balance to Auto (5000K)
    m_cameraDevice->setImageParam(QStringLiteral("brightness"), 50);
    m_cameraDevice->setImageParam(QStringLiteral("contrast"), 50);
    m_cameraDevice->setImageParam(QStringLiteral("saturation"), 50);
    m_cameraDevice->setImageParam(QStringLiteral("sharpness"), 50);
    m_cameraDevice->setWhiteBalance(Obsbot::WhiteBalanceMode::Auto, 5000);

    m_latestTelemetry.rawAiMode = 0;
    m_latestTelemetry.rawAiSubMode = 0;
    m_latestTelemetry.zoomRatio = 1.0;
    m_latestTelemetry.tiltDeg = 0.0;
    m_latestTelemetry.panDeg = 0.0;
    m_latestTelemetry.brightness = 50;
    m_latestTelemetry.contrast = 50;
    m_latestTelemetry.saturation = 50;
    m_latestTelemetry.sharpness = 50;
    m_latestTelemetry.wbMode = 0;
    m_latestTelemetry.wbTemp = 5000;
    m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
    Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);

    emit imageParams(50, 50, 50, 50);
    emit whiteBalanceParams(0, 5000);
    emit zoomUpdate(1.0, true);

    emit logLine("ok", QStringLiteral("settings reset to defaults (ok)"));
    emit commandResult(a, true, 0, QStringLiteral("ok"));
    statusPulse();
}

void CameraWorker::cmdFactoryReset() {
    const QString a = QStringLiteral("factory reset");
    if (!requireDevice(a)) return;
    emit logLine("cmd", QStringLiteral("→ resetting device to factory defaults (hardware reboot)…"));
    const int rc = m_cameraDevice->resetToFactoryDefaults();
    m_aiTracking = false;
    m_latestTelemetry.rawAiMode = 0;
    m_latestTelemetry.rawAiSubMode = 0;
    m_latestTelemetry.zoomRatio = 1.0;
    m_latestTelemetry.tiltDeg = 0.0;
    m_latestTelemetry.panDeg = 0.0;
    m_latestTelemetry.timestamp = std::chrono::steady_clock::now();
    Obsbot::EventBus::instance().telemetryReceived(m_latestTelemetry);
    emit logLine(rc == 0 ? "ok" : "warn", QStringLiteral("factory reset  rc=%1 %2").arg(rc).arg(rc == 0 ? "(ok)" : "(error)"));
    emit commandResult(a, rc == 0, rc, rc == 0 ? QStringLiteral("ok") : QStringLiteral("error"));
    // The device reboots after a factory reset; transition lifecycle to Disconnected so no
    // subsequent commands target the rebooting MCU until USB re-enumeration completes.
    transitionLifecycle(Obsbot::DeviceLifecycle::Disconnected);
}

// ---------------------------------------------------------------------------
// PTZ velocity (hold-to-move) — see the header doc for the four safety stops.
// ---------------------------------------------------------------------------
void CameraWorker::cmdGimbalVelocity(double pitchSpeed, double yawSpeed) {
    if (!m_cameraDevice) return;   // silent: this is called on a repeating timer while dragging
    if (m_lifecycle != Obsbot::DeviceLifecycle::Ready) {
        return;
    }
    if (m_aiTracking) {
        if (!ensureAiDisengagedForManualMove(QStringLiteral("ptz velocity"))) {
            if (!m_velocityBlockedLogged) {
                emit logLine("warn", QStringLiteral("ptz velocity: blocked — AI tracking owns the gimbal"));
                m_velocityBlockedLogged = true;
            }
            return;
        }
    }
    m_velocityBlockedLogged = false;

    const int rc = m_cameraDevice->gimbalSpeedCtrl(pitchSpeed, yawSpeed);
    if (rc != 0) {
        // stop-on-error: never keep sending velocity after a rejected command.
        emit logLine("warn", QStringLiteral("ptz velocity: rc=%1 — stopping").arg(rc));
        m_cameraDevice->gimbalStop();
        m_velocityActive = false;
        m_velocityWatchdog->stop();
        return;
    }
    if (!m_velocityActive) {
        m_velocityActive = true;
        emit logLine("cmd", QStringLiteral("→ ptz velocity: moving"));
    }
    m_velocityWatchdog->start();   // deadman: refreshed by every fresh command (restarts the interval)
}

void CameraWorker::cmdGimbalStop() {
    m_velocityWatchdog->stop();
    m_velocityActive = false;
    if (m_cameraDevice) {
        const int rc = m_cameraDevice->gimbalStop();
        emit logLine(rc == 0 ? "ok" : "warn", QStringLiteral("ptz: stop rc=%1").arg(rc));
    }
    statusPulse();   // refresh guard/UI state promptly in low-traffic mode
}

void CameraWorker::statusPulse() {
    if (m_gestureFriendly && m_cameraDevice && !m_quiet && !m_shuttingDown) {
        m_awaitingDutyPush = true;
    }
}

void CameraWorker::setGestureFriendly(bool on) {
    if (on == m_gestureFriendly) return;
    m_gestureFriendly = on;
    if (on) {
        m_statusDutyTimer->start();
        emit logLine("sys", QStringLiteral(
            "gesture low-traffic mode ACTIVE — status refresh slowed to one per %1 s")
                                .arg(kStatusDutyMs / 1000));
    } else {
        m_statusDutyTimer->stop();
        m_awaitingDutyPush = false;
        emit logLine("sys", QStringLiteral("status refresh back to normal cadence"));
    }
}

void CameraWorker::cmdQuietMode(int seconds) {
    const QString a = QStringLiteral("gesture quiet test");
    if (!requireDevice(a)) return;
    if (m_quiet) { emit logLine("warn", QStringLiteral("quiet test already running")); return; }
    m_quiet = true;
    emit logLine("cmd", QStringLiteral(
        "quiet test: periodic UI status updates paused for %1 s — try palm gestures NOW "
        "(status display will freeze meanwhile)").arg(seconds));
    QTimer::singleShot(seconds * 1000, this, [this]() {
        m_quiet = false;
        emit logLine("sys", QStringLiteral("quiet test: over — status traffic resumed"));
    });
}

// ---------------------------------------------------------------------------
// Deterministic teardown (CODE_REVIEW #1/#2/#3/#9)
// ---------------------------------------------------------------------------
void CameraWorker::shutdown() {
    m_shuttingDown = true;
    transitionLifecycle(Obsbot::DeviceLifecycle::Disconnected);
    if (m_wakePollTimer) {
        m_wakePollTimer->stop();
    }
    if (m_pollTimer) m_pollTimer->stop();
    if (m_statusDutyTimer) m_statusDutyTimer->stop();
    if (m_velocityActive && m_cameraDevice) m_cameraDevice->gimbalStop();   // stop any in-flight motion
    if (m_velocityWatchdog) m_velocityWatchdog->stop();
    if (m_cameraDevice) {
        // Disable the status push BEFORE dropping the device so no further
        // sdkStatusTrampoline fires against state we are tearing down.
        m_cameraDevice->enableStatusCallback(false);
        m_cameraDevice.reset();
    }
    // Stop the SDK's discovery task and drop the plug/unplug callback.
    Devices::get().close();
    emit logLine("sys", QStringLiteral("shutdown: SDK released"));
}
