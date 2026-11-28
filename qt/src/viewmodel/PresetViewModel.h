#pragma once

#include <QObject>

class CameraWorker;

namespace Obsbot {

class PresetService;
class StateReconciler;

class PresetViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(int activePreset READ activePreset NOTIFY activePresetChanged)
    Q_PROPERTY(int startupPreset READ startupPreset WRITE setStartupPreset NOTIFY startupPresetChanged)
    Q_PROPERTY(int aiReturnPreset READ aiReturnPreset WRITE setAiReturnPreset NOTIFY aiReturnPresetChanged)
    Q_PROPERTY(bool p1Set READ p1Set NOTIFY presetsChanged)
    Q_PROPERTY(bool p2Set READ p2Set NOTIFY presetsChanged)
    Q_PROPERTY(bool p3Set READ p3Set NOTIFY presetsChanged)

public:
    explicit PresetViewModel(CameraWorker *worker,
                            StateReconciler *reconciler,
                            PresetService *presets,
                            QObject *parent = nullptr);

    int activePreset() const { return m_activePreset; }
    int startupPreset() const { return m_startupPreset; }
    void setStartupPreset(int p);

    int aiReturnPreset() const { return m_aiReturnPreset; }
    void setAiReturnPreset(int p);

    bool p1Set() const;
    bool p2Set() const;
    bool p3Set() const;

    Q_INVOKABLE bool isPresetSet(int index) const;

public slots:
    void save(int index);
    void recall(int index);
    void clear(int index);

signals:
    void activePresetChanged();
    void startupPresetChanged();
    void aiReturnPresetChanged();
    void presetsChanged();

private:
    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    PresetService *m_presets = nullptr;

    int m_activePreset = -1;
    int m_startupPreset = 0;
    int m_aiReturnPreset = 0;
};

} // namespace Obsbot
