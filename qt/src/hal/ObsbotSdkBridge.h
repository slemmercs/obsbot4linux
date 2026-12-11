#pragma once

#include "ICameraDevice.h"
#include <memory>

class Device;

namespace Obsbot {

class ObsbotSdkBridge : public ICameraDevice {
public:
    explicit ObsbotSdkBridge(std::shared_ptr<Device> dev = nullptr);
    ~ObsbotSdkBridge() override;

    void setDevice(std::shared_ptr<Device> dev);
    std::shared_ptr<Device> device() const { return m_dev; }

    bool open() override;
    void close() override;
    bool isConnected() const override;
    DeviceIdentity identity() const override;
    DeviceProfile profile() const override;

    void setStatusCallback(StatusCallback cb) override;
    void setDisconnectCallback(DisconnectCallback cb) override;
    void setEventNotifyCallback(EventNotifyCallback cb) override;
    void enableStatusCallback(bool enable) override;

    int wake() override;
    int sleep() override;
    int getSleepState(RunStatus &status) override;
    int setAutoSleepTimer(int seconds) override;
    int setMicDuringSleep(bool on) override;

    int gimbalSpeedCtrl(double pitchSpeedDegPerSec, double yawSpeedDegPerSec) override;
    int gimbalPtzCtrl(double rollDeg, double pitchDeg, double yawDeg,
                      double rollSpeed = 0, double pitchSpeed = 0, double yawSpeed = 0) override;
    int gimbalStop() override;
    int gimbalReset() override;
    int getGimbalAttitude(GimbalAttitude &att) override;

    int setZoom(double ratio) override;
    int getZoom(double &ratio) override;
    int setFov(int fovType) override;
    void setFovZoomRatios(double med, double narrow) override;

    int setAiMode(AiTrackingMode mode, int subMode = 0) override;
    int getAiMode(int &mode, int &subMode) override;
    int setFramingTarget(TrackingFramingTarget target) override;
    int setTrackSpeed(int speedType) override;
    int setFaceFocus(bool on) override;
    int setGestureControl(bool on) override;
    int setGestureGranular(bool masterOn, bool targetSelect, bool zoomToggle, bool dynamicZoom, double zoomFactor) override;
    int getGestureGranular(bool &masterOn, bool &targetSelect, bool &zoomToggle, bool &dynamicZoom, double &zoomFactor) override;

    int setVoiceControlState(int cmd, int state) override;
    int setVoiceControlLanguage(int lang) override;

    int setImageParam(const QString &param, int value) override;
    int getImageParams(int &brightness, int &contrast, int &saturation, int &sharpness) override;
    int setWhiteBalance(WhiteBalanceMode mode, int tempKelvin) override;
    int getWhiteBalance(WhiteBalanceMode &mode, int &tempKelvin) override;
    int setExposureMode(int mode) override;
    int setExposureAbsolute(int shutterTime, bool autoEnabled) override;
    int getExposureAbsolute(int &shutterTime, bool &autoEnabled) override;
    int setFaceAe(bool enabled) override;
    int setHdr(bool on) override;
    int getHdr(bool &on) override;
    int setAntiFlicker(AntiFlickerMode mode) override;
    int getAntiFlicker(AntiFlickerMode &mode) override;

    int setLedEnabled(bool enabled) override;
    int getLedEnabled(bool &enabled) override;
    int setLedBrightness(int level) override;
    int getLedBrightness(int &level) override;
    int setAudioMode(AudioMode mode) override;
    int getAudioMode(AudioMode &mode) override;

    int saveHardwarePreset(int index, double pitchDeg = 0.0, double yawDeg = 0.0, double zoomRatio = 1.0,
                           const QString &name = QString(), bool aiTrack = false, int framing = 0) override;
    int recallHardwarePreset(int index) override;
    int deleteHardwarePreset(int index) override;
    int getHardwarePresets(std::array<CameraPreset, 3> &presets) override;
    int resetToFactoryDefaults() override;

private:
    static void sdkStatusTrampoline(void *param, const void *data);
    static void sdkDevEventTrampoline(void *param, int32_t event_type, const void *result, int32_t len);

    std::shared_ptr<Device> m_dev;
    DeviceIdentity m_identity;
    DeviceProfile m_profile;
    StatusCallback m_statusCb;
    DisconnectCallback m_disconnectCb;
    EventNotifyCallback m_eventNotifyCb;

    RunStatus m_lastStatus = RunStatus::Unknown;
    int m_lastAiMode = 0;
    int m_lastAiSubMode = 1;
    float m_fovMedZoom = 1.15f;
    float m_fovNarrowZoom = 1.25f;

    void updateIdentityAndProfile();
};

} // namespace Obsbot
