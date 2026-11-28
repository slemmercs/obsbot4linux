#include "PresetViewModel.h"
#include "../CameraWorker.h"
#include "../service/PresetService.h"
#include "../service/StateReconciler.h"
#include <QMetaObject>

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
    }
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
        QMetaObject::invokeMethod(m_worker, "cmdPresetCapture", Qt::QueuedConnection,
                                  Q_ARG(int, index));
    }
}

void PresetViewModel::recall(int index) {
    if (!m_presets || !m_presets->isSet(index)) return;
    const auto p = m_presets->getPreset(index);
    m_activePreset = index;
    emit activePresetChanged();

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdPresetGo", Qt::QueuedConnection,
                                  Q_ARG(int, index),
                                  Q_ARG(double, p.pitchDeg),
                                  Q_ARG(double, p.yawDeg),
                                  Q_ARG(double, p.zoomRatio),
                                  Q_ARG(int, p.fov),
                                  Q_ARG(double, 1.0));
    }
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
}

} // namespace Obsbot
