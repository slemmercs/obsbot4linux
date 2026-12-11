#include "PresetService.h"
#include "EventBus.h"
#include "../Settings.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace Obsbot {

PresetService::PresetService(const QString &storagePath, QObject *parent)
    : QObject(parent),
      m_storagePath(storagePath) {
    if (m_storagePath.isEmpty()) {
        m_isDefaultStoragePath = true;
        QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        if (base.isEmpty())
            base = QDir::homePath() + QStringLiteral("/.config");
        m_storagePath = base + QStringLiteral("/obsbot4linux/presets.json");
    }

    connect(&EventBus::instance(), &EventBus::connectionStateChanged, this,
            [this](ConnectionState state, const DeviceIdentity &identity) {
        if (state == ConnectionState::Connected) {
            setDeviceKey(identity.storageKey());
        }
    });
}

void PresetService::setDeviceKey(const QString &key) {
    const QString newKey = key.isEmpty() ? QStringLiteral("default") : key;
    if (m_deviceKey != newKey || !hasPresets(m_deviceKey)) {
        m_deviceKey = newKey;
        loadForCurrentDevice();
        emit presetsLoaded();
        emit presetChanged(-1, {});
    }
}

bool PresetService::isSet(int index) const {
    if (index < 0 || index >= 3) return false;
    const auto &arr = m_presetsByDevice.value(m_deviceKey);
    return arr[index].set;
}

bool PresetService::hasPresets(const QString &key) const {
    const QString k = key.isEmpty() ? m_deviceKey : key;
    if (!m_presetsByDevice.contains(k)) return false;
    const auto &arr = m_presetsByDevice.value(k);
    for (int i = 0; i < 3; ++i) {
        if (arr[i].set) return true;
    }
    return false;
}

CameraPreset PresetService::getPreset(int index) const {
    if (index < 0 || index >= 3) return {};
    const auto &arr = m_presetsByDevice.value(m_deviceKey);
    return arr[index];
}

void PresetService::savePreset(int index, double pitchDeg, double yawDeg, double zoomRatio, int fov,
                               const QString &name, bool aiTrack, int framing) {
    if (index < 0 || index >= 3) return;
    auto &arr = m_presetsByDevice[m_deviceKey];
    arr[index].set = true;
    arr[index].pitchDeg = pitchDeg;
    arr[index].yawDeg = yawDeg;
    arr[index].zoomRatio = zoomRatio;
    arr[index].fov = qBound(0, fov, 2);
    arr[index].aiTrack = aiTrack;
    arr[index].framing = qBound(0, framing, 2);
    arr[index].name = name.isEmpty() ? QStringLiteral("Preset %1").arg(index + 1) : name;

    saveForCurrentDevice();
    emit presetChanged(index, arr[index]);
}

void PresetService::syncFromHardware(const std::array<CameraPreset, 3> &hwPresets) {
    auto &presets = m_presetsByDevice[m_deviceKey];
    bool changed = false;
    for (int i = 0; i < 3; ++i) {
        if (!presets[i].set && hwPresets[i].set) {
            presets[i] = hwPresets[i];
            changed = true;
        } else if (presets[i].set && hwPresets[i].set) {
            // Update PTZ, zoom, AI tracking & framing from hardware flash, preserving local name & FOV
            presets[i].pitchDeg = hwPresets[i].pitchDeg;
            presets[i].yawDeg = hwPresets[i].yawDeg;
            presets[i].zoomRatio = hwPresets[i].zoomRatio;
            presets[i].aiTrack = hwPresets[i].aiTrack;
            presets[i].framing = hwPresets[i].framing;
            if (presets[i].name.isEmpty() && !hwPresets[i].name.isEmpty()) {
                presets[i].name = hwPresets[i].name;
            }
            changed = true;
        }
    }
    if (changed) {
        saveForCurrentDevice();
        emit presetsLoaded();
        emit presetChanged(-1, {});
    }
}

void PresetService::renamePreset(int index, const QString &name) {
    if (index < 0 || index >= 3) return;
    auto &arr = m_presetsByDevice[m_deviceKey];
    const QString trimmed = name.trimmed();
    const QString finalName = trimmed.isEmpty() ? QStringLiteral("Preset %1").arg(index + 1) : trimmed;
    arr[index].name = finalName;

    saveForCurrentDevice();
    emit presetRenamed(index, finalName);
    emit presetChanged(index, arr[index]);
}

void PresetService::clearPreset(int index) {
    if (index < 0 || index >= 3) return;
    auto &arr = m_presetsByDevice[m_deviceKey];
    arr[index] = {};

    saveForCurrentDevice();
    emit presetChanged(index, arr[index]);
}

void PresetService::noteWakeTime(std::chrono::steady_clock::time_point wakeTime) {
    if (wakeTime == std::chrono::steady_clock::time_point{}) {
        wakeTime = std::chrono::steady_clock::now();
    }
    m_lastWakeTime = wakeTime;
}

int PresetService::remainingWakeDelayMs(std::chrono::steady_clock::time_point now) const {
    if (m_lastWakeTime == std::chrono::steady_clock::time_point{}) return 0;
    if (now == std::chrono::steady_clock::time_point{}) {
        now = std::chrono::steady_clock::now();
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastWakeTime).count();
    if (elapsed >= m_postWakeDelayMs) return 0;
    return static_cast<int>(m_postWakeDelayMs - elapsed);
}

void PresetService::loadForCurrentDevice() {
    if (m_storagePath.isEmpty()) return;
    QFile f(m_storagePath);
    bool loadedFromPresetsJson = false;
    if (f.open(QIODevice::ReadOnly)) {
        const auto doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject()) {
            const auto root = doc.object();
            if (root.contains(m_deviceKey)) {
                const auto arrVal = root.value(m_deviceKey).toArray();
                auto &presets = m_presetsByDevice[m_deviceKey];
                for (int i = 0; i < qMin(3, arrVal.size()); ++i) {
                    const auto o = arrVal[i].toObject();
                    presets[i].set = o.value(QStringLiteral("set")).toBool();
                    presets[i].name = o.value(QStringLiteral("name")).toString();
                    presets[i].pitchDeg = o.value(QStringLiteral("pitch")).toDouble();
                    presets[i].yawDeg = o.value(QStringLiteral("yaw")).toDouble();
                    presets[i].zoomRatio = o.value(QStringLiteral("zoom")).toDouble(1.0);
                    presets[i].fov = qBound(0, o.value(QStringLiteral("fov")).toInt(0), 2);
                    presets[i].aiTrack = o.value(QStringLiteral("aiTrack")).toBool(false);
                    presets[i].framing = qBound(0, o.value(QStringLiteral("framing")).toInt(0), 2);
                }
                loadedFromPresetsJson = true;
            }
        }
        f.close();
    }

    // Migration: If no presets exist in presets.json for this device key, migrate from legacy settings
    if (!loadedFromPresetsJson && !hasPresets(m_deviceKey) && (m_isDefaultStoragePath || !f.exists())) {
        const auto legacy = Settings::load();
        bool foundLegacy = false;
        auto &presets = m_presetsByDevice[m_deviceKey];
        for (int i = 0; i < 3; ++i) {
            if (legacy.presets[i].set) {
                presets[i].set = true;
                presets[i].name = legacy.presets[i].name;
                presets[i].pitchDeg = legacy.presets[i].tilt;
                presets[i].yawDeg = legacy.presets[i].pan;
                presets[i].zoomRatio = legacy.presets[i].zoom;
                presets[i].fov = qBound(0, legacy.presets[i].fov, 2);
                presets[i].aiTrack = legacy.presets[i].aiTrack;
                presets[i].framing = qBound(0, legacy.presets[i].framing, 2);
                foundLegacy = true;
            }
        }
        if (foundLegacy) {
            saveForCurrentDevice();
        }
    }
}

void PresetService::saveForCurrentDevice() {
    if (m_storagePath.isEmpty()) return;
    QFileInfo fi(m_storagePath);
    fi.dir().mkpath(QStringLiteral("."));

    QJsonObject root;
    QFile fIn(m_storagePath);
    if (fIn.open(QIODevice::ReadOnly)) {
        root = QJsonDocument::fromJson(fIn.readAll()).object();
        fIn.close();
    }

    QJsonArray arrVal;
    const auto &presets = m_presetsByDevice[m_deviceKey];
    for (int i = 0; i < 3; ++i) {
        QJsonObject o;
        o[QStringLiteral("set")] = presets[i].set;
        o[QStringLiteral("name")] = presets[i].name;
        o[QStringLiteral("pitch")] = presets[i].pitchDeg;
        o[QStringLiteral("yaw")] = presets[i].yawDeg;
        o[QStringLiteral("zoom")] = presets[i].zoomRatio;
        o[QStringLiteral("fov")] = qBound(0, presets[i].fov, 2);
        o[QStringLiteral("aiTrack")] = presets[i].aiTrack;
        o[QStringLiteral("framing")] = qBound(0, presets[i].framing, 2);
        arrVal.append(o);
    }
    root[m_deviceKey] = arrVal;

    QFile fOut(m_storagePath);
    if (fOut.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fOut.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

} // namespace Obsbot
