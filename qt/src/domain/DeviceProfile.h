#pragma once

#include <QString>
#include <QMap>
#include <algorithm>

namespace Obsbot {

enum class ProductFamily {
    Unknown = 0,
    TinySeries,
    MeetSeries,
    TailSeries
};

enum class ControlKey {
    Pan,
    Tilt,
    Zoom,
    FieldOfView,
    RunStatus,
    AiTrackingMode,
    TrackingFraming,
    TrackingSpeed,
    TrackingZone,
    FaceAutofocus,
    GestureControl,
    VoiceControl,
    Brightness,
    Contrast,
    Saturation,
    Sharpness,
    WhiteBalanceMode,
    WhiteBalanceTemp,
    ExposureMode,
    ExposureAbsolute,
    FaceAutoExposure,
    ExposureCompensation,
    HdrMode,
    AutoSleepTimer,
    MicDuringSleep,
    PresetRecall,
    AntiFlicker,
    LedControl,
    LedBrightness,
    AudioMode,
    GroupTracking,
    SpeechTracking
};

struct NumericRange {
    double min = 0.0;
    double max = 0.0;
    double step = 1.0;
    double defaultValue = 0.0;

    double clamp(double val) const {
        return std::clamp(val, min, max);
    }
};

struct DeviceProfile {
    ProductFamily family = ProductFamily::Unknown;
    QString modelName = QStringLiteral("Unknown");
    int rawEnumId = -1;

    // Core physical capabilities
    bool supportsGimbal = false;       // False for Meet series (fixed mount)
    bool supportsPanTilt = false;
    bool supportsZoom = true;
    bool supportsFov = true;

    // AI capabilities
    bool supportsAiTracking = false;
    bool supportsFramingTargets = false;
    bool supportsTrackSpeed = false;
    bool supportsFaceAutofocus = false;
    bool supportsGestureControl = false;
    bool supportsVoiceControl = false;
    bool supportsGroupTracking = false;
    bool supportsSpeechMode = false;

    // Image & Exposure capabilities
    bool supportsImageTuning = true;
    bool supportsWhiteBalance = true;
    bool supportsManualWbTemp = true;
    bool supportsExposure = false;
    bool supportsFaceAe = false;
    bool supportsExposureCompensation = false;
    bool supportsHdr = false;
    bool supportsAntiFlicker = true;

    // Power, LED & Audio
    bool supportsSleepState = true;
    bool supportsAutoSleep = true;
    bool supportsMicDuringSleep = true;
    bool supportsLedControl = true;
    bool supportsLedBrightness = false;
    bool supportsAudioBeamforming = false;

    // Physical travel and optical ranges
    NumericRange panRangeDeg{-130.0, 130.0, 1.0, 0.0};
    NumericRange tiltRangeDeg{-60.0, 32.0, 1.0, 0.0};
    NumericRange zoomRange{1.0, 2.0, 0.1, 1.0};
    NumericRange wbTempRange{2800.0, 7500.0, 50.0, 5000.0};
    NumericRange exposureRange{10.0, 42.0, 1.0, 33.0};
    int maxHardwarePresets = 3;
};

using CapabilityMap = QMap<ControlKey, bool>;

} // namespace Obsbot
