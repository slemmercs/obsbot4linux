#pragma once

#include <QObject>
#include <QMap>
#include <QString>
#include <array>
#include <chrono>

namespace Obsbot {

struct CameraPreset {
    bool set = false;
    QString name;
    double pitchDeg = 0.0;
    double yawDeg = 0.0;
    double zoomRatio = 1.0;
    int fov = 0;
    bool aiTrack = false;
    int framing = 0;
};

class PresetService : public QObject {
    Q_OBJECT
public:
    explicit PresetService(const QString &storagePath = QString(), QObject *parent = nullptr);

    void setDeviceKey(const QString &key);
    QString deviceKey() const { return m_deviceKey; }

    bool isSet(int index) const;
    bool hasPresets(const QString &key = QString()) const;
    CameraPreset getPreset(int index) const;
    void savePreset(int index, double pitchDeg, double yawDeg, double zoomRatio, int fov,
                    const QString &name = QString(), bool aiTrack = false, int framing = 0);
    void syncFromHardware(const std::array<CameraPreset, 3> &hwPresets);
    void renamePreset(int index, const QString &name);
    void clearPreset(int index);

    // Hardware safety post-wake settling delay (default 800ms)
    void noteWakeTime(std::chrono::steady_clock::time_point wakeTime = {});
    int remainingWakeDelayMs(std::chrono::steady_clock::time_point now = {}) const;
    int postWakeDelayMs() const { return m_postWakeDelayMs; }
    void setPostWakeDelayMs(int ms) { m_postWakeDelayMs = ms; }

signals:
    void presetChanged(int index, const Obsbot::CameraPreset &preset);
    void presetRenamed(int index, const QString &name);
    void presetsLoaded();

private:
    void loadForCurrentDevice();
    void saveForCurrentDevice();

    QString m_storagePath;
    bool m_isDefaultStoragePath = false;
    QString m_deviceKey{QStringLiteral("default")};
    int m_postWakeDelayMs = 800;
    std::chrono::steady_clock::time_point m_lastWakeTime{};

    // deviceKey -> array of 3 presets
    QMap<QString, std::array<CameraPreset, 3>> m_presetsByDevice;
};

} // namespace Obsbot
