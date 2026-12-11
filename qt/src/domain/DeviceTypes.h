#pragma once

#include <QString>
#include <chrono>

namespace Obsbot {

enum class ConnectionState {
    Disconnected = 0,
    Discovering = 1,
    Connected = 2
};

enum class RunStatus {
    Unknown = 0,
    Awake = 1,
    Asleep = 2
};

enum class AiTrackingMode {
    None = 0,
    Group = 1,
    Human = 2,
    Speech = 7,
    PortraitTrack = 14
};

enum class AntiFlickerMode {
    Off = 0,
    Freq50Hz = 1,
    Freq60Hz = 2,
    Auto = 3
};

enum class AudioMode {
    Omnidirectional = 0,
    Stereo = 1,
    DirectionalFront = 2
};
enum class DeviceLifecycle {
    Disconnected = 0,
    Sleeping = 1,
    Waking = 2,
    LoadingState = 3,
    Ready = 4,
    Fault = 5
};



enum class TrackingFramingTarget {
    FullBody = 0,
    UpperBody = 1,
    CloseUp = 2
};

enum class WhiteBalanceMode {
    Auto = 0,
    Manual = 1
};

struct DeviceIdentity {
    QString modelName;
    QString serialNumber;
    QString firmwareVersion;
    QString connectionMode; // "UVC", "Network"
    int rawEnumId = -1;

    QString storageKey() const {
        if (modelName.isEmpty() && serialNumber.isEmpty()) return QStringLiteral("default");
        return QStringLiteral("%1_%2").arg(modelName, serialNumber);
    }
};

struct GimbalAttitude {
    double pitchDeg = 0.0;
    double yawDeg = 0.0;
    double rollDeg = 0.0;
};

struct DeviceTelemetry {
    RunStatus runState = RunStatus::Unknown;
    int rawAiMode = -1;
    int rawAiSubMode = -1;
    int fov = -1; // 0=Wide (86°), 1=Med (78°), 2=Narrow (65°), -1=Unpopulated
    double panDeg = 0.0;
    double tiltDeg = 0.0;
    double zoomRatio = 1.0;
    bool zoomValid = false;
    bool faceAutofocus = false;
    bool hdrActive = false;
    bool hdrSupported = false;
    int streamFps = 0;
    int micDuringSleep = -1;
    int autoSleepSeconds = -1;
    uint8_t voiceCtrlMask = 0;
    uint8_t voiceCtrlLang = 1; // 0=Chinese, 1=English
    uint8_t aiTrackerSpeed = 0; // 0=Unset, 1=Slow, 2=Std, 3=Fast
    bool faceAe = false;
    int exposureShutter = 33;
    bool exposureAuto = true;
    bool exposureValid = false;

    // Live image tuning parameters (-1 means unpopulated in this push)
    int brightness = -1;
    int contrast = -1;
    int saturation = -1;
    int sharpness = -1;
    int wbMode = -1; // 0=Auto, 1=Manual
    int wbTemp = -1;
    int antiFlicker = -1; // 0=Off, 1=50Hz, 2=60Hz, 3=Auto

    // Indicators & Audio
    bool ledEnabled = true;
    int ledBrightness = -1; // 0=Off, 1..4=Levels
    int audioMode = -1;     // 0=Omni, 1=Stereo, 2=Front

    std::chrono::steady_clock::time_point timestamp{};
};

struct CommandResultEvent {
    QString action;
    bool success = false;
    int returnCode = -1;
    QString message;
    qint64 timestampMs = 0;
};

struct LogEvent {
    QString level; // "ok", "cmd", "sys", "warn", "err", "net"
    QString message;
    qint64 timestampMs = 0;
};

} // namespace Obsbot
