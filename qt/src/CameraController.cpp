#include "CameraController.h"
#include "CameraWorker.h"
#include "service/CapabilityService.h"
#include "service/PresetService.h"
#include "service/StateReconciler.h"
#include "viewmodel/ConnectionViewModel.h"
#include "viewmodel/ImageTuningViewModel.h"
#include "viewmodel/PresetViewModel.h"
#include "viewmodel/PreviewViewModel.h"
#include "viewmodel/PtzViewModel.h"
#include "viewmodel/SystemViewModel.h"
#include "viewmodel/TrackingViewModel.h"

#include <QMetaObject>

CameraController::CameraController(QObject *parent) : QObject(parent) {
    m_settings = Settings::load();

    m_worker = new CameraWorker;   // lives on m_thread
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::started, m_worker, &CameraWorker::init);

    m_reconciler = new Obsbot::StateReconciler(this);
    m_caps = new Obsbot::CapabilityService(QString(), this);
    m_presetService = new Obsbot::PresetService(QString(), this);

    m_connVM = new Obsbot::ConnectionViewModel(m_worker, m_reconciler, m_caps, this);
    m_ptzVM = new Obsbot::PtzViewModel(m_worker, m_reconciler, m_caps, this);
    m_trackingVM = new Obsbot::TrackingViewModel(m_worker, m_reconciler, m_caps, this);
    m_imageVM = new Obsbot::ImageTuningViewModel(m_worker, m_reconciler, m_caps, this);
    m_presetVM = new Obsbot::PresetViewModel(m_worker, m_reconciler, m_presetService, this);
    m_systemVM = new Obsbot::SystemViewModel(m_worker, m_reconciler, m_caps, this);
    m_previewVM = new Obsbot::PreviewViewModel(nullptr, this);

    qRegisterMetaType<std::array<Obsbot::CameraPreset, 3>>("std::array<Obsbot::CameraPreset, 3>");

    m_presetVM->setStateProviders(
        [this]() { return m_ptzVM ? m_ptzVM->fovIndex() : 0; },
        [this]() { return m_trackingVM ? m_trackingVM->aiTracking() : false; },
        [this]() { return m_trackingVM ? m_trackingVM->framingIndex() : 0; }
    );

    connect(m_worker, &CameraWorker::hardwarePresetsRead, m_presetService, &Obsbot::PresetService::syncFromHardware);
    connect(m_presetVM, &Obsbot::PresetViewModel::presetRecalled, this,
            [this](int /*index*/, int fov, bool /*aiTrack*/, int /*framing*/) {
        if (fov >= 0 && fov <= 2 && fov != m_ptzVM->fovIndex()) {
            m_ptzVM->syncFovIndex(fov);
            m_settings.fovIndex = fov;
            persist();
        }
    });

    // Initial settings propagation
    m_ptzVM->setMoveStepDeg(m_settings.moveStepDeg);
    m_ptzVM->setSpeedMode(m_settings.speedMode);
    m_ptzVM->setFovIndex(m_settings.fovIndex);
    m_presetVM->setStartupPreset(m_settings.startupPreset);
    m_presetVM->setAiReturnPreset(m_settings.aiReturnPreset);
    m_trackingVM->setGestureTarget(m_settings.gestureTarget);
    m_trackingVM->setGestureZoom(m_settings.gestureZoom);
    m_trackingVM->setGestureDynamicZoom(m_settings.gestureDynamicZoom);
    m_trackingVM->setGestureZoomFactor(m_settings.gestureZoomFactor);
    m_trackingVM->setLowTraffic(m_settings.gestureLowTraffic);
    m_trackingVM->setGestureControl(m_settings.gesture);
    m_systemVM->setAutoSleepIndex(m_settings.autoSleepIdx);
    m_systemVM->setMicSleepIndex(m_settings.micSleepIdx);
    m_systemVM->setSleepOnExit(m_settings.sleepOnExit);
    m_systemVM->setGestureLowTraffic(m_settings.gestureLowTraffic);
    m_previewVM->setPreviewResIndex(m_settings.previewResIndex);
    m_previewVM->setPreviewAutoStart(m_settings.previewAutoStart);

    // Persist when user modifies settings in ViewModels
    connect(m_ptzVM, &Obsbot::PtzViewModel::moveStepDegChanged, this, [this]() {
        if (m_settings.moveStepDeg != m_ptzVM->moveStepDeg()) {
            m_settings.moveStepDeg = m_ptzVM->moveStepDeg();
            persist();
        }
    });
    connect(m_ptzVM, &Obsbot::PtzViewModel::speedModeChanged, this, [this]() {
        if (m_settings.speedMode != m_ptzVM->speedMode()) {
            m_settings.speedMode = m_ptzVM->speedMode();
            persist();
        }
    });
    connect(m_ptzVM, &Obsbot::PtzViewModel::fovIndexChanged, this, [this]() {
        if (m_settings.fovIndex != m_ptzVM->fovIndex()) {
            m_settings.fovIndex = m_ptzVM->fovIndex();
            persist();
        }
    });
    connect(m_presetVM, &Obsbot::PresetViewModel::startupPresetChanged, this, [this]() {
        if (m_settings.startupPreset != m_presetVM->startupPreset()) {
            m_settings.startupPreset = m_presetVM->startupPreset();
            persist();
        }
    });
    connect(m_presetVM, &Obsbot::PresetViewModel::aiReturnPresetChanged, this, [this]() {
        if (m_settings.aiReturnPreset != m_presetVM->aiReturnPreset()) {
            m_settings.aiReturnPreset = m_presetVM->aiReturnPreset();
            persist();
        }
    });
    connect(m_systemVM, &Obsbot::SystemViewModel::autoSleepIndexChanged, this, [this]() {
        if (m_settings.autoSleepIdx != m_systemVM->autoSleepIndex()) {
            m_settings.autoSleepIdx = m_systemVM->autoSleepIndex();
            persist();
        }
    });
    connect(m_systemVM, &Obsbot::SystemViewModel::micSleepIndexChanged, this, [this]() {
        if (m_settings.micSleepIdx != m_systemVM->micSleepIndex()) {
            m_settings.micSleepIdx = m_systemVM->micSleepIndex();
            persist();
        }
    });
    connect(m_systemVM, &Obsbot::SystemViewModel::sleepOnExitChanged, this, [this]() {
        if (m_settings.sleepOnExit != m_systemVM->sleepOnExit()) {
            m_settings.sleepOnExit = m_systemVM->sleepOnExit();
            persist();
        }
    });
    connect(m_systemVM, &Obsbot::SystemViewModel::fovZoomsChanged, this, [this]() {
        if (std::abs(m_settings.fovMedZoom - m_systemVM->fovMedZoom()) > 0.001 ||
            std::abs(m_settings.fovNarrowZoom - m_systemVM->fovNarrowZoom()) > 0.001) {
            m_settings.fovMedZoom = m_systemVM->fovMedZoom();
            m_settings.fovNarrowZoom = m_systemVM->fovNarrowZoom();
            persist();
        }
    });
    connect(m_trackingVM, &Obsbot::TrackingViewModel::gestureControlChanged, this, [this]() {
        bool changed = false;
        if (m_settings.gesture != m_trackingVM->gestureControl()) {
            m_settings.gesture = m_trackingVM->gestureControl();
            changed = true;
        }
        if (m_settings.gestureLowTraffic != m_trackingVM->lowTraffic()) {
            m_settings.gestureLowTraffic = m_trackingVM->lowTraffic();
            m_systemVM->setGestureLowTraffic(m_settings.gestureLowTraffic);
            changed = true;
        }
        if (changed) {
            persist();
        }
    });
    connect(m_trackingVM, &Obsbot::TrackingViewModel::gestureConfigChanged, this, [this]() {
        bool changed = false;
        if (m_settings.gestureTarget != m_trackingVM->gestureTarget()) {
            m_settings.gestureTarget = m_trackingVM->gestureTarget();
            changed = true;
        }
        if (m_settings.gestureZoom != m_trackingVM->gestureZoom()) {
            m_settings.gestureZoom = m_trackingVM->gestureZoom();
            changed = true;
        }
        if (m_settings.gestureDynamicZoom != m_trackingVM->gestureDynamicZoom()) {
            m_settings.gestureDynamicZoom = m_trackingVM->gestureDynamicZoom();
            changed = true;
        }
        if (m_settings.gestureZoomFactor != m_trackingVM->gestureZoomFactor()) {
            m_settings.gestureZoomFactor = m_trackingVM->gestureZoomFactor();
            changed = true;
        }
        if (changed) {
            persist();
        }
    });
    connect(m_systemVM, &Obsbot::SystemViewModel::gestureLowTrafficChanged, this, [this]() {
        if (m_settings.gestureLowTraffic != m_systemVM->gestureLowTraffic()) {
            m_settings.gestureLowTraffic = m_systemVM->gestureLowTraffic();
            m_trackingVM->setLowTraffic(m_settings.gestureLowTraffic);
            persist();
        }
    });
    connect(m_previewVM, &Obsbot::PreviewViewModel::previewResIndexChanged, this, [this]() {
        if (m_settings.previewResIndex != m_previewVM->previewResIndex()) {
            m_settings.previewResIndex = m_previewVM->previewResIndex();
            persist();
        }
    });
    connect(m_previewVM, &Obsbot::PreviewViewModel::previewAutoStartChanged, this, [this]() {
        if (m_settings.previewAutoStart != m_previewVM->previewAutoStart()) {
            m_settings.previewAutoStart = m_previewVM->previewAutoStart();
            persist();
        }
    });
    connect(m_systemVM, &Obsbot::SystemViewModel::defaultsReset, this, [this]() {
        m_settings = AppSettings{};
        m_imageVM->resetDefaults();
        m_ptzVM->syncFovIndex(0);
        m_trackingVM->setAiTracking(false);
        m_trackingVM->setFramingIndex(0);
        m_trackingVM->setLowTraffic(false);
        m_previewVM->setPreviewResIndex(0);
        persist();
    });

    // Logging aggregation
    connect(m_worker, &CameraWorker::logLine, this, [this](const QString &k, const QString &m) {
        qDebug("[worker-%s] %s", qPrintable(k), qPrintable(m));
        emit logLine(k, m);
    });
    connect(m_systemVM, &Obsbot::SystemViewModel::logMessage, this, [this](const QString &k, const QString &m) {
        qDebug("[system-%s] %s", qPrintable(k), qPrintable(m));
        emit logLine(k, m);
    });
    connect(m_previewVM, &Obsbot::PreviewViewModel::logLine, this, [this](const QString &k, const QString &m) {
        qDebug("[preview-%s] %s", qPrintable(k), qPrintable(m));
        emit logLine(k, m);
    });
    connect(m_presetVM, &Obsbot::PresetViewModel::logMessage, this, [this](const QString &k, const QString &m) {
        qDebug("[preset-%s] %s", qPrintable(k), qPrintable(m));
        emit logLine(k, m);
    });

    // Command execution feedback for QML action buttons & PTZ controls
    connect(m_worker, &CameraWorker::commandResult, this,
            [this](const QString &action, bool ok, int /*rc*/, const QString &message) {
                if (action.startsWith(QLatin1String("ptz")) || action == QLatin1String("center") ||
                    action == QLatin1String("manual ai mode")) {
                    m_presetVM->cancelAiReturn();
                }
                emit commandResult(action, ok, message);
            });
    connect(m_ptzVM, &Obsbot::PtzViewModel::ptzMovingChanged, this, [this]() {
        if (m_ptzVM->ptzMoving()) {
            m_presetVM->cancelAiReturn();
        }
    });

    // Lifecycle
    connect(m_worker, &CameraWorker::connectionResolved, this, &CameraController::onConnectionResolved);
    connect(m_worker, &CameraWorker::deviceLost, this, &CameraController::onDeviceLost);

    m_thread.start();
}

CameraController::~CameraController() {
    if (m_previewVM) {
        m_previewVM->stop();
    }
    if (m_worker && m_connVM && m_connVM->connected() && m_settings.sleepOnExit) {
        QMetaObject::invokeMethod(m_worker, "cmdSleep", Qt::BlockingQueuedConnection);
    }
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "shutdown", Qt::BlockingQueuedConnection);
    }
    m_thread.quit();
    m_thread.wait();
    delete m_worker;
    m_worker = nullptr;
}

void CameraController::start(int waitMs) {
    QMetaObject::invokeMethod(m_worker, "startDiscovery", Qt::QueuedConnection, Q_ARG(int, waitMs));
}

void CameraController::attachPreviewEngine(PreviewEngine *engine) {
    if (m_previewVM) {
        m_previewVM->attachEngine(engine);
    }
}

void CameraController::onConnectionResolved(bool found, const QString &product, const QString &sn,
                                          const QString &fw, const QString &mode, int enumId) {
    Q_UNUSED(mode);
    if (found) {
        QMetaObject::invokeMethod(m_worker, "cmdConfigureFovZooms", Qt::QueuedConnection,
                                  Q_ARG(double, m_settings.fovMedZoom),
                                  Q_ARG(double, m_settings.fovNarrowZoom));
    }
    if (found && m_settings.startupPreset <= 0 && m_settings.fovIndex >= 0) {
        QMetaObject::invokeMethod(m_worker, "cmdSetFov", Qt::QueuedConnection,
                                  Q_ARG(int, m_settings.fovIndex),
                                  Q_ARG(QString, QStringLiteral("restore fov")));
    }
    emit discoveryFinished(found, product, sn, fw, enumId);
}

void CameraController::onDeviceLost(const QString &reason) {
    emit logLine("warn", QStringLiteral("device lost: %1").arg(reason));
}

void CameraController::persist() {
    if (!Settings::save(m_settings)) {
        emit logLine("warn", QStringLiteral("settings: failed to write %1").arg(Settings::configPath()));
    }
}
