#include "PresetService.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace Obsbot {

PresetService::PresetService(const QString &storagePath, QObject *parent)
    : QObject(parent),
      m_storagePath(storagePath) {
    if (m_storagePath.isEmpty()) {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        m_storagePath = dir + QStringLiteral("/presets.json");
    }
}

void PresetService::setDeviceKey(const QString &key) {
    if (m_deviceKey != key) {
        m_deviceKey = key.isEmpty() ? QStringLiteral("default") : key;
        loadForCurrentDevice();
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

void PresetService::savePreset(int index, double pitchDeg, double yawDeg, double zoomRatio, int fov, const QString &name) {
    if (index < 0 || index >= 3) return;
    auto &arr = m_presetsByDevice[m_deviceKey];
    arr[index].set = true;
    arr[index].pitchDeg = pitchDeg;
    arr[index].yawDeg = yawDeg;
    arr[index].zoomRatio = zoomRatio;
    arr[index].fov = fov;
    arr[index].name = name.isEmpty() ? QStringLiteral("Preset %1").arg(index + 1) : name;

    saveForCurrentDevice();
    emit presetChanged(index, arr[index]);
}

void PresetService::renamePreset(int index, const QString &name) {
    if (index < 0 || index >= 3) return;
    auto &arr = m_presetsByDevice[m_deviceKey];
    arr[index].name = name;

    saveForCurrentDevice();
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
    if (!f.open(QIODevice::ReadOnly)) return;

    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;

    const auto root = doc.object();
    if (!root.contains(m_deviceKey)) return;

    const auto arrVal = root.value(m_deviceKey).toArray();
    auto &presets = m_presetsByDevice[m_deviceKey];
    for (int i = 0; i < qMin(3, arrVal.size()); ++i) {
        const auto o = arrVal[i].toObject();
        presets[i].set = o.value(QStringLiteral("set")).toBool();
        presets[i].name = o.value(QStringLiteral("name")).toString();
        presets[i].pitchDeg = o.value(QStringLiteral("pitch")).toDouble();
        presets[i].yawDeg = o.value(QStringLiteral("yaw")).toDouble();
        presets[i].zoomRatio = o.value(QStringLiteral("zoom")).toDouble(1.0);
        presets[i].fov = o.value(QStringLiteral("fov")).toInt(0);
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
        o[QStringLiteral("fov")] = presets[i].fov;
        arrVal.append(o);
    }
    root[m_deviceKey] = arrVal;

    QFile fOut(m_storagePath);
    if (fOut.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fOut.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

} // namespace Obsbot
