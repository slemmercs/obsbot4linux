#include "DeviceProfileRegistry.h"

namespace Obsbot {

DeviceProfile DeviceProfileRegistry::tiny3Profile() {
    DeviceProfile p;
    p.family = ProductFamily::TinySeries;
    p.modelName = QStringLiteral("Tiny 3");
    p.rawEnumId = 18;

    p.supportsGimbal = true;
    p.supportsPanTilt = true;
    p.supportsZoom = true;
    p.supportsFov = true;

    p.supportsAiTracking = true;
    p.supportsFramingTargets = true;
    p.supportsTrackSpeed = true;
    p.supportsFaceAutofocus = true;
    p.supportsGestureControl = true;
    p.supportsVoiceControl = true;
    p.supportsGroupTracking = true;
    p.supportsSpeechMode = false;

    p.supportsImageTuning = true;
    p.supportsWhiteBalance = true;
    p.supportsManualWbTemp = true;
    p.supportsExposure = true;
    p.supportsFaceAe = true;
    p.supportsExposureCompensation = false;
    p.supportsHdr = false;
    p.supportsAntiFlicker = true;

    p.supportsSleepState = true;
    p.supportsAutoSleep = true;
    p.supportsMicDuringSleep = true;
    p.supportsLedControl = true;
    p.supportsLedBrightness = true;
    p.supportsAudioBeamforming = true;

    p.panRangeDeg = {-130.0, 130.0, 1.0, 0.0};
    p.tiltRangeDeg = {-60.0, 32.0, 1.0, 0.0};
    p.zoomRange = {1.0, 2.0, 0.1, 1.0};
    p.wbTempRange = {2800.0, 7500.0, 50.0, 5000.0};
    p.exposureRange = {10.0, 42.0, 1.0, 33.0};
    p.maxHardwarePresets = 3;
    return p;
}

DeviceProfile DeviceProfileRegistry::tiny3LiteProfile() {
    DeviceProfile p;
    p.family = ProductFamily::TinySeries;
    p.modelName = QStringLiteral("Tiny 3 Lite");
    p.rawEnumId = 19;

    p.supportsGimbal = true;
    p.supportsPanTilt = true;
    p.supportsZoom = true;
    p.supportsFov = true;

    p.supportsAiTracking = true;
    p.supportsFramingTargets = true;
    p.supportsTrackSpeed = true;
    p.supportsFaceAutofocus = true;
    p.supportsGestureControl = true;
    p.supportsVoiceControl = true;
    p.supportsGroupTracking = false; // Tiny 3 Lite focuses on single-person tracking
    p.supportsSpeechMode = false;

    p.supportsImageTuning = true;
    p.supportsWhiteBalance = true;
    p.supportsManualWbTemp = true;
    p.supportsExposure = true;
    p.supportsFaceAe = true;
    p.supportsExposureCompensation = false;
    p.supportsHdr = false;
    p.supportsAntiFlicker = true;

    p.supportsSleepState = true;
    p.supportsAutoSleep = true;
    p.supportsMicDuringSleep = true;
    p.supportsLedControl = true;
    p.supportsLedBrightness = true;
    p.supportsAudioBeamforming = true;

    p.panRangeDeg = {-130.0, 130.0, 1.0, 0.0};
    p.tiltRangeDeg = {-60.0, 32.0, 1.0, 0.0};
    p.zoomRange = {1.0, 2.0, 0.1, 1.0};
    p.wbTempRange = {2800.0, 7500.0, 50.0, 5000.0};
    p.exposureRange = {10.0, 42.0, 1.0, 33.0};
    p.maxHardwarePresets = 3;
    return p;
}

DeviceProfile DeviceProfileRegistry::tiny2Profile() {
    DeviceProfile p;
    p.family = ProductFamily::TinySeries;
    p.modelName = QStringLiteral("Tiny 2");
    p.rawEnumId = 2;

    p.supportsGimbal = true;
    p.supportsPanTilt = true;
    p.supportsZoom = true;
    p.supportsFov = true;

    p.supportsAiTracking = true;
    p.supportsFramingTargets = true;
    p.supportsFaceAutofocus = true;
    p.supportsGestureControl = true;
    p.supportsVoiceControl = true;
    p.supportsGroupTracking = true;

    p.supportsImageTuning = true;
    p.supportsWhiteBalance = true;
    p.supportsManualWbTemp = true;
    p.supportsExposureCompensation = true;
    p.supportsHdr = true;
    p.supportsAntiFlicker = true;

    p.supportsSleepState = true;
    p.supportsAutoSleep = true;
    p.supportsMicDuringSleep = true;
    p.supportsLedControl = true;
    p.supportsLedBrightness = false;
    p.supportsAudioBeamforming = false;

    p.panRangeDeg = {-140.0, 140.0, 1.0, 0.0};
    p.tiltRangeDeg = {-70.0, 30.0, 1.0, 0.0};
    p.zoomRange = {1.0, 4.0, 0.1, 1.0};
    p.wbTempRange = {2800.0, 7500.0, 50.0, 5000.0};
    p.maxHardwarePresets = 3;
    return p;
}

DeviceProfile DeviceProfileRegistry::meetProfile() {
    DeviceProfile p;
    p.family = ProductFamily::MeetSeries;
    p.modelName = QStringLiteral("Meet");
    p.rawEnumId = 5;

    // Fixed mount: no physical pan/tilt motorized gimbal
    p.supportsGimbal = false;
    p.supportsPanTilt = false;
    p.supportsZoom = true;
    p.supportsFov = true;

    p.supportsAiTracking = true; // Auto-framing crop
    p.supportsFramingTargets = true;
    p.supportsFaceAutofocus = true;
    p.supportsGestureControl = false;
    p.supportsVoiceControl = false;
    p.supportsGroupTracking = true;

    p.supportsImageTuning = true;
    p.supportsWhiteBalance = true;
    p.supportsManualWbTemp = true;
    p.supportsExposureCompensation = true;
    p.supportsHdr = true;
    p.supportsAntiFlicker = true;

    p.supportsSleepState = true;
    p.supportsAutoSleep = true;
    p.supportsMicDuringSleep = true;
    p.supportsLedControl = true;
    p.supportsLedBrightness = false;
    p.supportsAudioBeamforming = false;

    p.panRangeDeg = {0.0, 0.0, 0.0, 0.0};
    p.tiltRangeDeg = {0.0, 0.0, 0.0, 0.0};
    p.zoomRange = {1.0, 2.0, 0.1, 1.0};
    p.wbTempRange = {2800.0, 7500.0, 50.0, 5000.0};
    p.maxHardwarePresets = 0;
    return p;
}

DeviceProfile DeviceProfileRegistry::genericFallbackProfile() {
    DeviceProfile p;
    p.family = ProductFamily::Unknown;
    p.modelName = QStringLiteral("OBSBOT Camera");
    p.rawEnumId = -1;

    // Safe conservative defaults
    p.supportsGimbal = false;
    p.supportsPanTilt = false;
    p.supportsZoom = true;
    p.supportsFov = true;

    p.supportsAiTracking = false;
    p.supportsFramingTargets = false;
    p.supportsFaceAutofocus = false;
    p.supportsGestureControl = false;
    p.supportsVoiceControl = false;

    p.supportsImageTuning = true;
    p.supportsWhiteBalance = true;
    p.supportsManualWbTemp = true;
    p.supportsExposureCompensation = false;
    p.supportsHdr = false;
    p.supportsAntiFlicker = true;

    p.supportsSleepState = true;
    p.supportsAutoSleep = false;
    p.supportsMicDuringSleep = false;
    p.supportsLedControl = true;
    p.supportsLedBrightness = false;
    p.supportsAudioBeamforming = false;

    p.panRangeDeg = {-90.0, 90.0, 1.0, 0.0};
    p.tiltRangeDeg = {-45.0, 30.0, 1.0, 0.0};
    p.zoomRange = {1.0, 2.0, 0.1, 1.0};
    p.wbTempRange = {2800.0, 7500.0, 50.0, 5000.0};
    p.maxHardwarePresets = 3;
    return p;
}

DeviceProfile DeviceProfileRegistry::getProfile(int rawEnumId, const QString &modelName) {
    if (rawEnumId == 18 || modelName.contains(QStringLiteral("Tiny3"), Qt::CaseInsensitive)
        || modelName.contains(QStringLiteral("Tiny 3"), Qt::CaseInsensitive)) {
        if (rawEnumId == 19 || modelName.contains(QStringLiteral("Lite"), Qt::CaseInsensitive)) {
            return tiny3LiteProfile();
        }
        return tiny3Profile();
    }
    if (rawEnumId == 19) {
        return tiny3LiteProfile();
    }
    if (rawEnumId == 2 || rawEnumId == 3 || modelName.contains(QStringLiteral("Tiny2"), Qt::CaseInsensitive)) {
        return tiny2Profile();
    }
    if (rawEnumId == 5 || rawEnumId == 6 || rawEnumId == 10 || modelName.contains(QStringLiteral("Meet"), Qt::CaseInsensitive)) {
        return meetProfile();
    }
    return genericFallbackProfile();
}

} // namespace Obsbot
