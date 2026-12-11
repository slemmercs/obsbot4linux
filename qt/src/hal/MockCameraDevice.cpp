#include "MockCameraDevice.h"
#include "../domain/DeviceProfileRegistry.h"

namespace Obsbot {

MockCameraDevice::MockCameraDevice(int rawEnumId, const QString &modelName) {
    m_identity.rawEnumId = rawEnumId;
    m_identity.modelName = modelName;
    m_identity.serialNumber = QStringLiteral("MOCKSN12345678");
    m_identity.firmwareVersion = QStringLiteral("1.0.0.0");
    m_identity.connectionMode = QStringLiteral("UVC");
    m_profile = DeviceProfileRegistry::getProfile(rawEnumId, modelName);
}

void MockCameraDevice::setFailNext(bool fail, int rc) {
    m_failNext = fail;
    m_failRc = rc;
}

void MockCameraDevice::simulateStatusPush(const DeviceTelemetry &telem) {
    if (m_statusCb) m_statusCb(telem);
}

void MockCameraDevice::simulateDisconnect(const QString &reason) {
    m_connected = false;
    if (m_disconnectCb) m_disconnectCb(reason);
}

bool MockCameraDevice::open() {
    if (m_failNext) {
        m_failNext = false;
        return false;
    }
    m_connected = true;
    return true;
}

void MockCameraDevice::close() {
    m_connected = false;
}

bool MockCameraDevice::isConnected() const {
    return m_connected;
}

DeviceIdentity MockCameraDevice::identity() const {
    return m_identity;
}

DeviceProfile MockCameraDevice::profile() const {
    return m_profile;
}

void MockCameraDevice::setStatusCallback(StatusCallback cb) {
    m_statusCb = std::move(cb);
}

void MockCameraDevice::setDisconnectCallback(DisconnectCallback cb) {
    m_disconnectCb = std::move(cb);
}

void MockCameraDevice::setEventNotifyCallback(EventNotifyCallback cb) {
    m_eventNotifyCb = std::move(cb);
}

void MockCameraDevice::enableStatusCallback(bool enable) {
    Q_UNUSED(enable);
}

int MockCameraDevice::wake() {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_runStatus = RunStatus::Awake;
    return 0;
}

int MockCameraDevice::sleep() {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_runStatus = RunStatus::Asleep;
    return 0;
}

int MockCameraDevice::getSleepState(RunStatus &status) {
    status = m_runStatus;
    return 0;
}

int MockCameraDevice::setAutoSleepTimer(int seconds) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_autoSleep = seconds;
    return 0;
}

int MockCameraDevice::setMicDuringSleep(bool on) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_micDuringSleep = on;
    return 0;
}

int MockCameraDevice::gimbalSpeedCtrl(double pitchSpeedDegPerSec, double yawSpeedDegPerSec) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_pitchSpeed = pitchSpeedDegPerSec;
    m_yawSpeed = yawSpeedDegPerSec;
    ++m_speedCallCount;
    return 0;
}

int MockCameraDevice::gimbalPtzCtrl(double rollDeg, double pitchDeg, double yawDeg,
                                    double rollSpeed, double pitchSpeed, double yawSpeed) {
    Q_UNUSED(rollSpeed);
    Q_UNUSED(pitchSpeed);
    Q_UNUSED(yawSpeed);
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_attitude.rollDeg = rollDeg;
    m_attitude.pitchDeg = pitchDeg;
    m_attitude.yawDeg = yawDeg;
    return 0;
}

int MockCameraDevice::gimbalStop() {
    m_pitchSpeed = 0.0;
    m_yawSpeed = 0.0;
    ++m_stopCallCount;
    return 0;
}

int MockCameraDevice::gimbalReset() {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_attitude = {0.0, 0.0, 0.0};
    m_pitchSpeed = 0.0;
    m_yawSpeed = 0.0;
    return 0;
}

int MockCameraDevice::getGimbalAttitude(GimbalAttitude &att) {
    att = m_attitude;
    return 0;
}

int MockCameraDevice::setZoom(double ratio) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_zoomRatio = ratio;
    return 0;
}

int MockCameraDevice::getZoom(double &ratio) {
    ratio = m_zoomRatio;
    return 0;
}

void MockCameraDevice::setFovZoomRatios(double med, double narrow) {
    m_fovMedZoom = med;
    m_fovNarrowZoom = narrow;
}

int MockCameraDevice::setFov(int fovType) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_fov = fovType;
    if (fovType == 1) m_zoomRatio = m_fovMedZoom;
    else if (fovType == 2) m_zoomRatio = m_fovNarrowZoom;
    else if (fovType == 0) m_zoomRatio = 1.00;
    return 0;
}

int MockCameraDevice::setAiMode(AiTrackingMode mode, int subMode) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_aiMode = mode;
    m_aiSubMode = subMode;
    return 0;
}

int MockCameraDevice::getAiMode(int &mode, int &subMode) {
    mode = static_cast<int>(m_aiMode);
    subMode = m_aiSubMode;
    return 0;
}

int MockCameraDevice::setFramingTarget(TrackingFramingTarget target) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_framing = target;
    m_aiSubMode = static_cast<int>(target);
    return 0;
}

int MockCameraDevice::setTrackSpeed(int speedType) {
    Q_UNUSED(speedType);
    if (m_failNext) { m_failNext = false; return m_failRc; }
    return 0;
}

int MockCameraDevice::setFaceFocus(bool on) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_faceFocus = on;
    return 0;
}

int MockCameraDevice::setGestureControl(bool on) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_gesture = on;
    return 0;
}

int MockCameraDevice::setGestureGranular(bool masterOn, bool targetSelect, bool zoomToggle, bool dynamicZoom, double zoomFactor) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_gesture = masterOn;
    m_gestureTarget = targetSelect;
    m_gestureZoom = zoomToggle;
    m_gestureDynamicZoom = dynamicZoom;
    m_gestureZoomFactor = zoomFactor;
    return 0;
}

int MockCameraDevice::getGestureGranular(bool &masterOn, bool &targetSelect, bool &zoomToggle, bool &dynamicZoom, double &zoomFactor) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    masterOn = m_gesture;
    targetSelect = m_gestureTarget;
    zoomToggle = m_gestureZoom;
    dynamicZoom = m_gestureDynamicZoom;
    zoomFactor = m_gestureZoomFactor;
    return 0;
}

int MockCameraDevice::setVoiceControlState(int cmd, int state) {
    Q_UNUSED(cmd);
    Q_UNUSED(state);
    if (m_failNext) { m_failNext = false; return m_failRc; }
    return 0;
}

int MockCameraDevice::setVoiceControlLanguage(int lang) {
    Q_UNUSED(lang);
    if (m_failNext) { m_failNext = false; return m_failRc; }
    return 0;
}

int MockCameraDevice::setImageParam(const QString &param, int value) {
    Q_UNUSED(param);
    Q_UNUSED(value);
    if (m_failNext) { m_failNext = false; return m_failRc; }
    return 0;
}

int MockCameraDevice::getImageParams(int &brightness, int &contrast, int &saturation, int &sharpness) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    brightness = 50;
    contrast = 50;
    saturation = 50;
    sharpness = 50;
    return 0;
}

int MockCameraDevice::setWhiteBalance(WhiteBalanceMode mode, int tempKelvin) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_wbMode = mode;
    m_wbTempK = tempKelvin;
    return 0;
}

int MockCameraDevice::getWhiteBalance(WhiteBalanceMode &mode, int &tempKelvin) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    mode = m_wbMode;
    tempKelvin = m_wbTempK;
    return 0;
}

int MockCameraDevice::setExposureMode(int mode) {
    Q_UNUSED(mode);
    if (m_failNext) { m_failNext = false; return m_failRc; }
    return 0;
}

int MockCameraDevice::setExposureAbsolute(int shutterTime, bool autoEnabled) {
    Q_UNUSED(shutterTime);
    Q_UNUSED(autoEnabled);
    if (m_failNext) { m_failNext = false; return m_failRc; }
    return 0;
}

int MockCameraDevice::getExposureAbsolute(int &shutterTime, bool &autoEnabled) {
    shutterTime = 33;
    autoEnabled = true;
    return 0;
}

int MockCameraDevice::setFaceAe(bool enabled) {
    Q_UNUSED(enabled);
    if (m_failNext) { m_failNext = false; return m_failRc; }
    return 0;
}

int MockCameraDevice::setHdr(bool on) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_hdr = on;
    return 0;
}

int MockCameraDevice::getHdr(bool &on) {
    on = m_hdr;
    return 0;
}

int MockCameraDevice::setAntiFlicker(AntiFlickerMode mode) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_antiFlicker = mode;
    return 0;
}

int MockCameraDevice::getAntiFlicker(AntiFlickerMode &mode) {
    mode = m_antiFlicker;
    return 0;
}

int MockCameraDevice::setLedEnabled(bool enabled) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_ledEnabled = enabled;
    return 0;
}

int MockCameraDevice::getLedEnabled(bool &enabled) {
    enabled = m_ledEnabled;
    return 0;
}

int MockCameraDevice::setLedBrightness(int level) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_ledBrightness = level;
    return 0;
}

int MockCameraDevice::getLedBrightness(int &level) {
    level = m_ledBrightness;
    return 0;
}

int MockCameraDevice::setAudioMode(AudioMode mode) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_audioMode = mode;
    return 0;
}

int MockCameraDevice::getAudioMode(AudioMode &mode) {
    mode = m_audioMode;
    return 0;
}

int MockCameraDevice::saveHardwarePreset(int index, double pitchDeg, double yawDeg, double zoomRatio,
                                      const QString &name, bool aiTrack, int framing) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    GimbalAttitude att{};
    att.pitchDeg = pitchDeg;
    att.yawDeg = yawDeg;
    m_hwPresets[index] = {att, zoomRatio, name, aiTrack, framing};
    return 0;
}

int MockCameraDevice::recallHardwarePreset(int index) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    if (m_hwPresets.contains(index)) {
        const auto &p = m_hwPresets[index];
        m_attitude = p.attitude;
        m_zoomRatio = p.zoom;
        if (p.aiTrack) {
            m_aiMode = AiTrackingMode::Human;
            m_aiSubMode = p.framing;
        } else {
            m_aiMode = AiTrackingMode::None;
        }
        return 0;
    }
    return -1;
}

int MockCameraDevice::deleteHardwarePreset(int index) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_hwPresets.remove(index);
    return 0;
}

int MockCameraDevice::getHardwarePresets(std::array<CameraPreset, 3> &presets) {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    for (int i = 0; i < 3; ++i) {
        if (m_hwPresets.contains(i)) {
            const auto &p = m_hwPresets[i];
            presets[i].set = true;
            presets[i].pitchDeg = p.attitude.pitchDeg;
            presets[i].yawDeg = p.attitude.yawDeg;
            presets[i].zoomRatio = p.zoom;
            presets[i].name = p.name;
            presets[i].aiTrack = p.aiTrack;
            presets[i].framing = p.framing;
        }
    }
    return 0;
}

int MockCameraDevice::resetToFactoryDefaults() {
    if (m_failNext) { m_failNext = false; return m_failRc; }
    m_runStatus = RunStatus::Awake;
    m_attitude = {0.0, 0.0, 0.0};
    m_zoomRatio = 1.0;
    m_fov = 0;
    m_aiMode = AiTrackingMode::None;
    m_framing = TrackingFramingTarget::UpperBody;
    m_faceFocus = true;
    m_wbMode = WhiteBalanceMode::Auto;
    m_wbTempK = 5000;
    m_hdr = false;
    return 0;
}

} // namespace Obsbot
