#pragma once

#include "ICameraDevice.h"
#include <QMap>

namespace Obsbot {

class MockCameraDevice : public ICameraDevice {
public:
    explicit MockCameraDevice(int rawEnumId = 19, const QString &modelName = QStringLiteral("Tiny 3 Lite"));
    ~MockCameraDevice() override = default;

    // Test simulation helpers
    void setFailNext(bool fail, int rc = -1);
    void simulateStatusPush(const DeviceTelemetry &telem);
    void simulateDisconnect(const QString &reason);
    int stopCallCount() const { return m_stopCallCount; }
    int speedCallCount() const { return m_speedCallCount; }

    // ICameraDevice interface implementation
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
    bool m_connected = false;
    bool m_failNext = false;
    int m_failRc = -1;
    int m_stopCallCount = 0;
    int m_speedCallCount = 0;

    DeviceIdentity m_identity;
    DeviceProfile m_profile;
    StatusCallback m_statusCb;
    DisconnectCallback m_disconnectCb;
    EventNotifyCallback m_eventNotifyCb;

    RunStatus m_runStatus = RunStatus::Awake;
    GimbalAttitude m_attitude{0.0, 0.0, 0.0};
    double m_pitchSpeed = 0.0;
    double m_yawSpeed = 0.0;
    double m_zoomRatio = 1.0;
    int m_fov = 0;
    double m_fovMedZoom = 1.15;
    double m_fovNarrowZoom = 1.25;
    AiTrackingMode m_aiMode = AiTrackingMode::None;
    int m_aiSubMode = 0;
    TrackingFramingTarget m_framing = TrackingFramingTarget::FullBody;
    bool m_faceFocus = true;
    bool m_gesture = false;
    bool m_gestureTarget = true;
    bool m_gestureZoom = true;
    bool m_gestureDynamicZoom = false;
    double m_gestureZoomFactor = 2.0;
    bool m_hdr = false;
    int m_autoSleep = 0;
    bool m_micDuringSleep = false;
    WhiteBalanceMode m_wbMode = WhiteBalanceMode::Auto;
    int m_wbTempK = 5000;
    AntiFlickerMode m_antiFlicker = AntiFlickerMode::Auto;
    bool m_ledEnabled = true;
    int m_ledBrightness = 2;
    AudioMode m_audioMode = AudioMode::Omnidirectional;

    struct HardwarePresetSlot {
        GimbalAttitude attitude;
        double zoom = 1.0;
        QString name;
        bool aiTrack = false;
        int framing = 0;
    };
    QMap<int, HardwarePresetSlot> m_hwPresets;
};

} // namespace Obsbot
