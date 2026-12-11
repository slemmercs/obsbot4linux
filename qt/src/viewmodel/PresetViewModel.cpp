#include "PresetViewModel.h"
#include "../CameraWorker.h"
#include "../service/EventBus.h"
#include "../service/PresetService.h"
#include "../service/StateReconciler.h"
#include <QMetaObject>
#include <QTimer>
#include <QVariantMap>

namespace Obsbot {

PresetViewModel::PresetViewModel(CameraWorker *worker,
                                 StateReconciler *reconciler,
                                 PresetService *presets,
                                 QObject *parent)
    : QObject(parent),
      m_worker(worker),
      m_reconciler(reconciler),
      m_presets(presets) {
    if (m_presets) {
        connect(m_presets, &PresetService::presetChanged, this, [this](int, const CameraPreset &) {
            emit presetsChanged();
        });
        connect(m_presets, &PresetService::presetsLoaded, this, [this]() {
            emit presetsChanged();
        });
    }
    if (m_worker) {
        connect(m_worker, &CameraWorker::presetCaptured, this, &PresetViewModel::onPresetCaptured);
    }
    if (m_reconciler) {
        connect(m_reconciler, &StateReconciler::stateChanged, this, [this](ControlKey key, const ReconcileSnapshot &snap) {
            if (key == ControlKey::PresetRecall) {
                if (snap.status == IntentStatus::Idle || snap.status == IntentStatus::RolledBack) {
                    m_activePreset = -1;
                    emit activePresetChanged();
                }
            }
        });
    }

    auto &bus = EventBus::instance();
    connect(&bus, &EventBus::connectionStateChanged, this, [this](ConnectionState s, const DeviceIdentity &identity) {
        m_connected = (s == ConnectionState::Connected);
        if (m_connected) {
            if (m_presets) {
                m_presets->setDeviceKey(identity.storageKey());
                emit presetsChanged();
            }
            if (!m_hadDevice) {
                m_hadDevice = true;
                scheduleStartupPreset(QStringLiteral("startup"));
            }
        } else if (s == ConnectionState::Disconnected) {
            m_hadDevice = false;
        }
    });

    connect(&bus, &EventBus::telemetryReceived, this, [this](const DeviceTelemetry &telem) {
        const bool nowAsleep = (telem.runState == RunStatus::Asleep);
        if (m_wasAsleep && !nowAsleep) {
            scheduleStartupPreset(QStringLiteral("wake"));
        }
        m_wasAsleep = nowAsleep;

        const bool nowAi = (telem.rawAiMode > 0);
        if (m_wasAi && !nowAi && m_aiReturnPreset > 0) {
            if (!m_suppressNextAiReturn) {
                const int target = m_aiReturnPreset - 1;
                if (isPresetSet(target)) {
                    emit logMessage("cmd", QStringLiteral("ai off: returning to preset %1 (after settle delay)").arg(target + 1));
                    if (!m_aiReturnTimer) {
                        m_aiReturnTimer = new QTimer(this);
                        m_aiReturnTimer->setSingleShot(true);
                        connect(m_aiReturnTimer, &QTimer::timeout, this, [this, target]() {
                            if (m_connected) go(target);
                        });
                    }
                    m_aiReturnTimer->start(1500);
                }
            } else {
                m_suppressNextAiReturn = false;
            }
        }
        m_wasAi = nowAi;
    });
}

void PresetViewModel::cancelAiReturn() {
    m_suppressNextAiReturn = true;
    if (m_aiReturnTimer && m_aiReturnTimer->isActive()) {
        m_aiReturnTimer->stop();
    }
}

void PresetViewModel::scheduleStartupPreset(const QString &why) {
    if (m_startupPreset <= 0) return;
    const int target = m_startupPreset - 1;
    if (!isPresetSet(target)) return;
    emit logMessage("cmd", QStringLiteral("%1: going to preset %2 (after gimbal settles)").arg(why).arg(target + 1));
    QTimer::singleShot(2500, this, [this, target]() {
        if (m_connected) go(target);
    });
}

void PresetViewModel::recallPreset(int index) {
    go(index);
}

void PresetViewModel::setStateProviders(std::function<int()> fovProvider,
                                       std::function<bool()> aiTrackingProvider,
                                       std::function<int()> framingProvider) {
    m_fovProvider = std::move(fovProvider);
    m_aiTrackingProvider = std::move(aiTrackingProvider);
    m_framingProvider = std::move(framingProvider);
}

QVariantList PresetViewModel::presets() const {
    QVariantList out;
    for (int i = 0; i < 3; ++i) {
        const auto p = m_presets ? m_presets->getPreset(i) : CameraPreset{};
        QVariantMap m;
        m["index"] = i;
        m["set"] = p.set;
        m["name"] = p.name.isEmpty() ? QStringLiteral("Preset %1").arg(i + 1) : p.name;
        m["pan"] = p.yawDeg;
        m["tilt"] = p.pitchDeg;
        m["zoom"] = p.zoomRatio;
        m["fov"] = p.fov;
        m["aiTrack"] = p.aiTrack;
        m["framing"] = p.framing;

        const QString fovStr = (p.fov == 1) ? QStringLiteral("Med") : ((p.fov == 2) ? QStringLiteral("Narrow") : QStringLiteral("Wide"));
        const QString aiStr = p.aiTrack ? (p.framing == 1 ? QStringLiteral("AI (Upper)") : (p.framing == 2 ? QStringLiteral("AI (Close-up)") : QStringLiteral("AI (Full)"))) : QStringLiteral("PTZ");

        m["summary"] = p.set ? QStringLiteral("pan %1° · tilt %2° · %3x · %4 · %5")
                                   .arg(p.yawDeg, 0, 'f', 0).arg(p.pitchDeg, 0, 'f', 0).arg(p.zoomRatio, 0, 'f', 2)
                                   .arg(fovStr).arg(aiStr)
                             : QStringLiteral("Empty slot");
        out.append(m);
    }
    return out;
}

bool PresetViewModel::isPresetSet(int index) const {
    return m_presets ? m_presets->isSet(index) : false;
}

bool PresetViewModel::p1Set() const { return isPresetSet(0); }
bool PresetViewModel::p2Set() const { return isPresetSet(1); }
bool PresetViewModel::p3Set() const { return isPresetSet(2); }

void PresetViewModel::setStartupPreset(int p) {
    if (m_startupPreset != p) {
        m_startupPreset = p;
        emit startupPresetChanged();
    }
}

void PresetViewModel::setAiReturnPreset(int p) {
    if (m_aiReturnPreset != p) {
        m_aiReturnPreset = p;
        emit aiReturnPresetChanged();
    }
}

void PresetViewModel::save(int index) {
    if (m_worker) {
        const int fov = m_fovProvider ? m_fovProvider() : 0;
        const bool aiTrack = m_aiTrackingProvider ? m_aiTrackingProvider() : false;
        const int framing = m_framingProvider ? m_framingProvider() : 0;
        const auto existing = m_presets ? m_presets->getPreset(index) : CameraPreset{};
        const QString name = existing.name.isEmpty() ? QStringLiteral("Preset %1").arg(index + 1) : existing.name;
        QMetaObject::invokeMethod(m_worker, "cmdPresetCapture", Qt::QueuedConnection,
                                  Q_ARG(int, index),
                                  Q_ARG(int, fov),
                                  Q_ARG(bool, aiTrack),
                                  Q_ARG(int, framing),
                                  Q_ARG(QString, name));
    }
}

void PresetViewModel::go(int index) {
    recall(index);
}

void PresetViewModel::recall(int index) {
    if (!m_presets || !m_presets->isSet(index)) return;
    const auto p = m_presets->getPreset(index);
    m_activePreset = index;
    emit activePresetChanged();

    if (m_reconciler) {
        m_reconciler->stageIntent(ControlKey::PresetRecall, index,
                                 std::chrono::milliseconds(500), std::chrono::milliseconds(5000));
    }

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdPresetGo", Qt::QueuedConnection,
                                  Q_ARG(int, index),
                                  Q_ARG(double, p.pitchDeg),
                                  Q_ARG(double, p.yawDeg),
                                  Q_ARG(double, p.zoomRatio),
                                  Q_ARG(int, p.fov),
                                  Q_ARG(bool, p.aiTrack),
                                  Q_ARG(int, p.framing),
                                  Q_ARG(double, 30.0));
    }
    emit presetRecalled(index, p.fov, p.aiTrack, p.framing);
}

void PresetViewModel::clear(int index) {
    if (m_presets) {
        m_presets->clearPreset(index);
        if (m_activePreset == index) {
            m_activePreset = -1;
            emit activePresetChanged();
        }
        emit presetsChanged();
    }
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdPresetClear", Qt::QueuedConnection,
                                  Q_ARG(int, index));
    }
}

void PresetViewModel::rename(int index, const QString &name) {
    if (index < 0 || index >= 3) return;
    const QString clean = name.trimmed().isEmpty() ? QStringLiteral("Preset %1").arg(index + 1) : name.trimmed();
    if (m_presets) {
        m_presets->renamePreset(index, clean);
        emit presetsChanged();
    }
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdPresetRename", Qt::QueuedConnection,
                                  Q_ARG(int, index),
                                  Q_ARG(QString, clean));
    }
}

void PresetViewModel::saveCurrentToNextEmpty() {
    for (int i = 0; i < 3; ++i) {
        if (!isPresetSet(i)) {
            save(i);
            return;
        }
    }
    save(0);
}

void PresetViewModel::onPresetCaptured(int idx, double pitch, double yaw, double zoom, int fov, bool aiTrack, int framing) {
    if (!m_presets || idx < 0 || idx > 2) return;
    const auto existing = m_presets->getPreset(idx);
    const QString name = existing.name.isEmpty() ? QStringLiteral("Preset %1").arg(idx + 1) : existing.name;
    m_presets->savePreset(idx, pitch, yaw, zoom, fov, name, aiTrack, framing);
    m_activePreset = idx;
    emit activePresetChanged();
    emit presetsChanged();
}

} // namespace Obsbot
