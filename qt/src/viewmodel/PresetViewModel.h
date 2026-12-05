#pragma once

#include <QObject>
#include <QVariantList>

class CameraWorker;
class QTimer;

namespace Obsbot {

class PresetService;
class StateReconciler;

class PresetViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList presets READ presets NOTIFY presetsChanged)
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

    QVariantList presets() const;

    int activePreset() const { return m_activePreset; }
    int startupPreset() const { return m_startupPreset; }
    void setStartupPreset(int p);

    int aiReturnPreset() const { return m_aiReturnPreset; }
    void setAiReturnPreset(int p);

    bool p1Set() const;
    bool p2Set() const;
    bool p3Set() const;

    Q_INVOKABLE bool isPresetSet(int index) const;
    Q_INVOKABLE void cancelAiReturn();
    Q_INVOKABLE void recallPreset(int index);

    void setStateProviders(std::function<int()> fovProvider,
                           std::function<bool()> aiTrackingProvider,
                           std::function<int()> framingProvider);

public slots:
    void save(int index);
    void recall(int index);
    void go(int index);
    void clear(int index);
    void rename(int index, const QString &name);
    void saveCurrentToNextEmpty();

    void onPresetCaptured(int idx, double pitch, double yaw, double zoom, int fov, bool aiTrack, int framing);

signals:
    void activePresetChanged();
    void startupPresetChanged();
    void aiReturnPresetChanged();
    void presetsChanged();
    void presetRecalled(int index, int fov, bool aiTrack, int framing);
    void logMessage(const QString &kind, const QString &message);

private:
    void scheduleStartupPreset(const QString &why);

    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    PresetService *m_presets = nullptr;

    std::function<int()> m_fovProvider;
    std::function<bool()> m_aiTrackingProvider;
    std::function<int()> m_framingProvider;

    int m_activePreset = -1;
    int m_startupPreset = 0;
    int m_aiReturnPreset = 0;
    bool m_connected = false;
    bool m_hadDevice = false;
    bool m_wasAsleep = false;
    bool m_wasAi = false;
    bool m_suppressNextAiReturn = false;
    QTimer *m_aiReturnTimer = nullptr;
};

} // namespace Obsbot
