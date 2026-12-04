// CameraController — the single QML-facing object (lives on the GUI thread).
//
// It owns the worker QThread, mirrors device state into Q_PROPERTYs that QML
// binds to, forwards user actions to the worker as queued calls, and persists
// settings/presets. It never makes a blocking SDK call itself.
//
// Design-honesty responsibilities implemented here:
//   * AI toggle revert-on-failure + resync for undecoded modes (CODE_REVIEW #5/#7)
//   * pending-suppression so a status push can't fight an in-flight AI toggle (#8)
//   * capability gating: only expose controls backed by a verified Tiny 3 SDK call
//   * deterministic shutdown of the worker thread (#1/#2/#3/#9)
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QThread>
#include <QVariantList>

#include "Settings.h"
#include "viewmodel/ConnectionViewModel.h"
#include "viewmodel/PtzViewModel.h"
#include "viewmodel/TrackingViewModel.h"
#include "viewmodel/ImageTuningViewModel.h"
#include "viewmodel/PresetViewModel.h"
#include "viewmodel/SystemViewModel.h"
#include "viewmodel/PreviewViewModel.h"

class CameraWorker;
class PreviewEngine;
class QTimer;
class QProcess;

namespace Obsbot {
class StateReconciler;
class CapabilityService;
class PresetService;
}

class CameraController : public QObject {
    Q_OBJECT

    // ----- specialized ViewModels (Hexagonal Architecture) -----
    Q_PROPERTY(Obsbot::ConnectionViewModel* connectionVM READ connectionVM CONSTANT)
    Q_PROPERTY(Obsbot::PtzViewModel* ptzVM READ ptzVM CONSTANT)
    Q_PROPERTY(Obsbot::TrackingViewModel* trackingVM READ trackingVM CONSTANT)
    Q_PROPERTY(Obsbot::ImageTuningViewModel* imageTuningVM READ imageTuningVM CONSTANT)
    Q_PROPERTY(Obsbot::PresetViewModel* presetVM READ presetVM CONSTANT)
    Q_PROPERTY(Obsbot::SystemViewModel* systemVM READ systemVM CONSTANT)
    Q_PROPERTY(Obsbot::PreviewViewModel* previewVM READ previewVM CONSTANT)



public:
    explicit CameraController(QObject *parent = nullptr);
    ~CameraController() override;

    void start(int waitMs);
    void attachPreviewEngine(PreviewEngine *engine);

    Obsbot::ConnectionViewModel *connectionVM() const { return m_connVM; }
    Obsbot::PtzViewModel *ptzVM() const { return m_ptzVM; }
    Obsbot::TrackingViewModel *trackingVM() const { return m_trackingVM; }
    Obsbot::ImageTuningViewModel *imageTuningVM() const { return m_imageVM; }
    Obsbot::PresetViewModel *presetVM() const { return m_presetVM; }
    Obsbot::SystemViewModel *systemVM() const { return m_systemVM; }
    Obsbot::PreviewViewModel *previewVM() const { return m_previewVM; }

signals:
    void logLine(const QString &kind, const QString &message);
    void commandResult(const QString &action, bool ok, const QString &message);
    void discoveryFinished(bool found, const QString &product = {}, const QString &sn = {},
                           const QString &fw = {}, int enumId = -1);

private slots:
    void onConnectionResolved(bool found, const QString &product, const QString &sn,
                              const QString &fw, const QString &mode, int enumId);
    void onDeviceLost(const QString &reason);

private:
    void persist();

    QThread m_thread;
    CameraWorker *m_worker = nullptr;

    AppSettings m_settings;

    Obsbot::StateReconciler *m_reconciler = nullptr;
    Obsbot::CapabilityService *m_caps = nullptr;
    Obsbot::PresetService *m_presetService = nullptr;
    Obsbot::ConnectionViewModel *m_connVM = nullptr;
    Obsbot::PtzViewModel *m_ptzVM = nullptr;
    Obsbot::TrackingViewModel *m_trackingVM = nullptr;
    Obsbot::ImageTuningViewModel *m_imageVM = nullptr;
    Obsbot::PresetViewModel *m_presetVM = nullptr;
    Obsbot::SystemViewModel *m_systemVM = nullptr;
    Obsbot::PreviewViewModel *m_previewVM = nullptr;
};
