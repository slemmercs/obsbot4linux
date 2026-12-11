#pragma once

#include "../domain/DeviceTypes.h"
#include "../domain/DeviceProfile.h"
#include "../service/PresetService.h"
#include <array>
#include <functional>
#include <QString>

namespace Obsbot {

class ICameraDevice {
public:
    virtual ~ICameraDevice() = default;

    using StatusCallback = std::function<void(const DeviceTelemetry &)>;
    using DisconnectCallback = std::function<void(const QString &reason)>;

    // Connection & Lifecycle
    using EventNotifyCallback = std::function<void(int eventType, const void *result, int len)>;

    virtual bool open() = 0;
    virtual void close() = 0;
    virtual bool isConnected() const = 0;
    virtual DeviceIdentity identity() const = 0;
    virtual DeviceProfile profile() const = 0;

    virtual void setStatusCallback(StatusCallback cb) = 0;
    virtual void setDisconnectCallback(DisconnectCallback cb) = 0;
    virtual void setEventNotifyCallback(EventNotifyCallback cb) = 0;
    virtual void enableStatusCallback(bool enable) = 0;

    // Power & Sleep
    virtual int wake() = 0;
    virtual int sleep() = 0;
    virtual int getSleepState(RunStatus &status) = 0;
    virtual int setAutoSleepTimer(int seconds) = 0;
    virtual int setMicDuringSleep(bool on) = 0;

    // Gimbal / PTZ
    virtual int gimbalSpeedCtrl(double pitchSpeedDegPerSec, double yawSpeedDegPerSec) = 0;
    virtual int gimbalPtzCtrl(double rollDeg, double pitchDeg, double yawDeg,
                              double rollSpeed = 0, double pitchSpeed = 0, double yawSpeed = 0) = 0;
    virtual int gimbalStop() = 0;
    virtual int gimbalReset() = 0;
    virtual int getGimbalAttitude(GimbalAttitude &att) = 0;

    // Optical / Zoom
    virtual int setZoom(double ratio) = 0;
    virtual int getZoom(double &ratio) = 0;
    virtual int setFov(int fovType) = 0;
    virtual void setFovZoomRatios(double med, double narrow) {
        Q_UNUSED(med);
        Q_UNUSED(narrow);
    }

    // AI & Tracking
    virtual int setAiMode(AiTrackingMode mode, int subMode = 0) = 0;
    virtual int getAiMode(int &mode, int &subMode) = 0;
    virtual int setFramingTarget(TrackingFramingTarget target) = 0;
    virtual int setTrackSpeed(int speedType) = 0;
    virtual int setFaceFocus(bool on) = 0;
    virtual int setGestureControl(bool on) = 0;
    virtual int setGestureGranular(bool masterOn, bool targetSelect, bool zoomToggle, bool dynamicZoom, double zoomFactor) = 0;
    virtual int getGestureGranular(bool &masterOn, bool &targetSelect, bool &zoomToggle, bool &dynamicZoom, double &zoomFactor) = 0;

    // Voice Control
    virtual int setVoiceControlState(int cmd, int state) = 0;
    virtual int setVoiceControlLanguage(int lang) = 0;

    // Image & Exposure
    virtual int setImageParam(const QString &param, int value) = 0;
    virtual int getImageParams(int &brightness, int &contrast, int &saturation, int &sharpness) = 0;
    virtual int setWhiteBalance(WhiteBalanceMode mode, int tempKelvin) = 0;
    virtual int getWhiteBalance(WhiteBalanceMode &mode, int &tempKelvin) = 0;
    virtual int setExposureMode(int mode) = 0;
    virtual int setExposureAbsolute(int shutterTime, bool autoEnabled) = 0;
    virtual int getExposureAbsolute(int &shutterTime, bool &autoEnabled) = 0;
    virtual int setFaceAe(bool enabled) = 0;
    virtual int setHdr(bool on) = 0;
    virtual int getHdr(bool &on) = 0;
    virtual int setAntiFlicker(AntiFlickerMode mode) = 0;
    virtual int getAntiFlicker(AntiFlickerMode &mode) = 0;

    // Indicators & Audio
    virtual int setLedEnabled(bool enabled) = 0;
    virtual int getLedEnabled(bool &enabled) = 0;
    virtual int setLedBrightness(int level) = 0;
    virtual int getLedBrightness(int &level) = 0;
    virtual int setAudioMode(AudioMode mode) = 0;
    virtual int getAudioMode(AudioMode &mode) = 0;

    // Presets
    virtual int saveHardwarePreset(int index, double pitchDeg = 0.0, double yawDeg = 0.0, double zoomRatio = 1.0,
                                   const QString &name = QString(), bool aiTrack = false, int framing = 0) = 0;
    virtual int recallHardwarePreset(int index) = 0;
    virtual int deleteHardwarePreset(int index) = 0;
    virtual int getHardwarePresets(std::array<CameraPreset, 3> &presets) = 0;

    // Maintenance
    virtual int resetToFactoryDefaults() = 0;
};

} // namespace Obsbot
