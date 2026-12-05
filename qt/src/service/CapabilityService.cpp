#include "CapabilityService.h"
#include "EventBus.h"
#include "../domain/DeviceProfileRegistry.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace Obsbot {

static QString controlKeyToString(ControlKey key) {
    switch (key) {
    case ControlKey::Pan: return QStringLiteral("Pan");
    case ControlKey::Tilt: return QStringLiteral("Tilt");
    case ControlKey::Zoom: return QStringLiteral("Zoom");
    case ControlKey::FieldOfView: return QStringLiteral("FieldOfView");
    case ControlKey::RunStatus: return QStringLiteral("RunStatus");
    case ControlKey::AiTrackingMode: return QStringLiteral("AiTrackingMode");
    case ControlKey::TrackingFraming: return QStringLiteral("TrackingFraming");
    case ControlKey::TrackingSpeed: return QStringLiteral("TrackingSpeed");
    case ControlKey::TrackingZone: return QStringLiteral("TrackingZone");
    case ControlKey::FaceAutofocus: return QStringLiteral("FaceAutofocus");
    case ControlKey::GestureControl: return QStringLiteral("GestureControl");
    case ControlKey::VoiceControl: return QStringLiteral("VoiceControl");
    case ControlKey::Brightness: return QStringLiteral("Brightness");
    case ControlKey::Contrast: return QStringLiteral("Contrast");
    case ControlKey::Saturation: return QStringLiteral("Saturation");
    case ControlKey::Sharpness: return QStringLiteral("Sharpness");
    case ControlKey::WhiteBalanceMode: return QStringLiteral("WhiteBalanceMode");
    case ControlKey::WhiteBalanceTemp: return QStringLiteral("WhiteBalanceTemp");
    case ControlKey::ExposureMode: return QStringLiteral("ExposureMode");
    case ControlKey::ExposureAbsolute: return QStringLiteral("ExposureAbsolute");
    case ControlKey::FaceAutoExposure: return QStringLiteral("FaceAutoExposure");
    case ControlKey::ExposureCompensation: return QStringLiteral("ExposureCompensation");
    case ControlKey::HdrMode: return QStringLiteral("HdrMode");
    case ControlKey::AutoSleepTimer: return QStringLiteral("AutoSleepTimer");
    case ControlKey::MicDuringSleep: return QStringLiteral("MicDuringSleep");
    case ControlKey::PresetRecall: return QStringLiteral("PresetRecall");
    case ControlKey::AntiFlicker: return QStringLiteral("AntiFlicker");
    case ControlKey::LedControl: return QStringLiteral("LedControl");
    case ControlKey::LedBrightness: return QStringLiteral("LedBrightness");
    case ControlKey::AudioMode: return QStringLiteral("AudioMode");
    case ControlKey::GroupTracking: return QStringLiteral("GroupTracking");
    case ControlKey::SpeechTracking: return QStringLiteral("SpeechTracking");
    }
    return QStringLiteral("Unknown");
}

static ControlKey stringToControlKey(const QString &str) {
    if (str == QLatin1String("Pan")) return ControlKey::Pan;
    if (str == QLatin1String("Tilt")) return ControlKey::Tilt;
    if (str == QLatin1String("Zoom")) return ControlKey::Zoom;
    if (str == QLatin1String("FieldOfView")) return ControlKey::FieldOfView;
    if (str == QLatin1String("RunStatus")) return ControlKey::RunStatus;
    if (str == QLatin1String("AiTrackingMode")) return ControlKey::AiTrackingMode;
    if (str == QLatin1String("TrackingFraming")) return ControlKey::TrackingFraming;
    if (str == QLatin1String("TrackingSpeed")) return ControlKey::TrackingSpeed;
    if (str == QLatin1String("TrackingZone")) return ControlKey::TrackingZone;
    if (str == QLatin1String("FaceAutofocus")) return ControlKey::FaceAutofocus;
    if (str == QLatin1String("GestureControl")) return ControlKey::GestureControl;
    if (str == QLatin1String("VoiceControl")) return ControlKey::VoiceControl;
    if (str == QLatin1String("Brightness")) return ControlKey::Brightness;
    if (str == QLatin1String("Contrast")) return ControlKey::Contrast;
    if (str == QLatin1String("Saturation")) return ControlKey::Saturation;
    if (str == QLatin1String("Sharpness")) return ControlKey::Sharpness;
    if (str == QLatin1String("WhiteBalanceMode")) return ControlKey::WhiteBalanceMode;
    if (str == QLatin1String("WhiteBalanceTemp")) return ControlKey::WhiteBalanceTemp;
    if (str == QLatin1String("ExposureMode")) return ControlKey::ExposureMode;
    if (str == QLatin1String("ExposureAbsolute")) return ControlKey::ExposureAbsolute;
    if (str == QLatin1String("FaceAutoExposure")) return ControlKey::FaceAutoExposure;
    if (str == QLatin1String("ExposureCompensation")) return ControlKey::ExposureCompensation;
    if (str == QLatin1String("HdrMode")) return ControlKey::HdrMode;
    if (str == QLatin1String("AutoSleepTimer")) return ControlKey::AutoSleepTimer;
    if (str == QLatin1String("MicDuringSleep")) return ControlKey::MicDuringSleep;
    if (str == QLatin1String("PresetRecall")) return ControlKey::PresetRecall;
    if (str == QLatin1String("AntiFlicker")) return ControlKey::AntiFlicker;
    if (str == QLatin1String("LedControl")) return ControlKey::LedControl;
    if (str == QLatin1String("LedBrightness")) return ControlKey::LedBrightness;
    if (str == QLatin1String("AudioMode")) return ControlKey::AudioMode;
    if (str == QLatin1String("GroupTracking")) return ControlKey::GroupTracking;
    if (str == QLatin1String("SpeechTracking")) return ControlKey::SpeechTracking;
    return ControlKey::RunStatus;
}

CapabilityService::CapabilityService(const QString &configFilePath, QObject *parent)
    : QObject(parent),
      m_configFilePath(configFilePath) {
    if (m_configFilePath.isEmpty()) {
        QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        if (base.isEmpty())
            base = QDir::homePath() + QStringLiteral("/.config");
        m_configFilePath = base + QStringLiteral("/obsbot4linux/capabilities.json");
    }

    connect(&EventBus::instance(), &EventBus::connectionStateChanged, this,
            [this](ConnectionState state, const DeviceIdentity &identity) {
        if (state == ConnectionState::Connected) {
            setDevice(identity, DeviceProfileRegistry::getProfile(identity.rawEnumId, identity.modelName));
        } else if (state == ConnectionState::Disconnected) {
            setDevice({}, DeviceProfileRegistry::genericFallbackProfile());
        }
    });
}

void CapabilityService::setDevice(const DeviceIdentity &identity, const DeviceProfile &profile) {
    m_identity = identity;
    m_profile = profile;
    m_overrides.clear();
    loadOverrides();
    emit profileChanged();
}

void CapabilityService::setDeviceProfile(const DeviceProfile &profile) {
    m_profile = profile;
    m_overrides.clear();
    loadOverrides();
    emit profileChanged();
}

bool CapabilityService::isSupported(ControlKey key) const {
    if (m_overrides.contains(key)) {
        return m_overrides.value(key);
    }
    switch (key) {
    case ControlKey::Pan:
    case ControlKey::Tilt:
        return m_profile.supportsPanTilt;
    case ControlKey::Zoom:
        return m_profile.supportsZoom;
    case ControlKey::FieldOfView:
        return m_profile.supportsFov;
    case ControlKey::RunStatus:
        return m_profile.supportsSleepState;
    case ControlKey::AiTrackingMode:
        return m_profile.supportsAiTracking;
    case ControlKey::TrackingFraming:
        return m_profile.supportsFramingTargets;
    case ControlKey::TrackingSpeed:
        return m_profile.supportsTrackSpeed;
    case ControlKey::TrackingZone:
        return false;
    case ControlKey::FaceAutofocus:
        return m_profile.supportsFaceAutofocus;
    case ControlKey::GestureControl:
        return m_profile.supportsGestureControl;
    case ControlKey::VoiceControl:
        return m_profile.supportsVoiceControl;
    case ControlKey::Brightness:
    case ControlKey::Contrast:
    case ControlKey::Saturation:
    case ControlKey::Sharpness:
        return m_profile.supportsImageTuning;
    case ControlKey::WhiteBalanceMode:
        return m_profile.supportsWhiteBalance;
    case ControlKey::WhiteBalanceTemp:
        return m_profile.supportsManualWbTemp;
    case ControlKey::ExposureMode:
    case ControlKey::ExposureAbsolute:
        return m_profile.supportsExposure;
    case ControlKey::FaceAutoExposure:
        return m_profile.supportsFaceAe;
    case ControlKey::ExposureCompensation:
        return m_profile.supportsExposureCompensation;
    case ControlKey::HdrMode:
        return m_profile.supportsHdr;
    case ControlKey::AutoSleepTimer:
        return m_profile.supportsAutoSleep;
    case ControlKey::MicDuringSleep:
        return m_profile.supportsMicDuringSleep;
    case ControlKey::PresetRecall:
        return m_profile.supportsGimbal;
    case ControlKey::AntiFlicker:
        return m_profile.supportsAntiFlicker;
    case ControlKey::LedControl:
        return m_profile.supportsLedControl;
    case ControlKey::LedBrightness:
        return m_profile.supportsLedBrightness;
    case ControlKey::AudioMode:
        return m_profile.supportsAudioBeamforming;
    case ControlKey::GroupTracking:
        return m_profile.supportsGroupTracking;
    case ControlKey::SpeechTracking:
        return m_profile.supportsSpeechMode;
    }
    return true;
}

void CapabilityService::downgrade(ControlKey key, const QString &reason) {
    Q_UNUSED(reason);
    if (m_overrides.value(key, true) != false) {
        m_overrides[key] = false;
        saveOverrides();
        emit capabilityChanged(key, false);
        emit profileChanged();
    }
}

void CapabilityService::resetOverrides() {
    m_overrides.clear();
    saveOverrides();
    emit profileChanged();
}

void CapabilityService::loadOverrides() {
    if (m_configFilePath.isEmpty()) return;
    QFile f(m_configFilePath);
    if (!f.open(QIODevice::ReadOnly)) return;

    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;

    const auto root = doc.object();
    const QString devKey = m_identity.storageKey();
    if (!root.contains(devKey)) return;

    const auto devObj = root.value(devKey).toObject();
    for (auto it = devObj.begin(); it != devObj.end(); ++it) {
        const ControlKey k = stringToControlKey(it.key());
        m_overrides[k] = it.value().toBool();
    }
}

void CapabilityService::saveOverrides() {
    if (m_configFilePath.isEmpty()) return;
    QFileInfo fi(m_configFilePath);
    fi.dir().mkpath(QStringLiteral("."));

    QJsonObject root;
    QFile fIn(m_configFilePath);
    if (fIn.open(QIODevice::ReadOnly)) {
        root = QJsonDocument::fromJson(fIn.readAll()).object();
        fIn.close();
    }

    QJsonObject devObj;
    for (auto it = m_overrides.begin(); it != m_overrides.end(); ++it) {
        devObj[controlKeyToString(it.key())] = it.value();
    }
    root[m_identity.storageKey()] = devObj;

    QFile fOut(m_configFilePath);
    if (fOut.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fOut.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

} // namespace Obsbot
