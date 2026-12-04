#include "ObsbotSdkBridge.h"
#include "../domain/DeviceProfileRegistry.h"
#include <dev/devs.hpp>

namespace Obsbot {

namespace {

const char *productName(ObsbotProductType t) {
    switch (t) {
    case ObsbotProdTiny:      return "Tiny";
    case ObsbotProdTiny4k:    return "Tiny4K";
    case ObsbotProdTiny2:     return "Tiny2";
    case ObsbotProdTiny2Lite: return "Tiny2Lite";
    case ObsbotProdTinySE:    return "TinySE";
    case ObsbotProdTiny3:     return "Tiny3";
    case ObsbotProdTiny3Lite: return "Tiny3Lite";
    case ObsbotProdMeet:      return "Meet";
    case ObsbotProdMeet4k:    return "Meet4K";
    case ObsbotProdTailAir:   return "TailAir";
    default:                  return "Unknown";
    }
}

const char *devModeName(Device::DevMode m) {
    switch (m) {
    case Device::DevModeUvc: return "UVC";
    case Device::DevModeNet: return "Net";
    case Device::DevModeMtp: return "MTP";
    case Device::DevModeBle: return "BLE";
    default:                 return "Unknown";
    }
}

} // namespace

ObsbotSdkBridge::ObsbotSdkBridge(std::shared_ptr<Device> dev) {
    setDevice(std::move(dev));
}

ObsbotSdkBridge::~ObsbotSdkBridge() {
    close();
}

void ObsbotSdkBridge::setDevice(std::shared_ptr<Device> dev) {
    m_dev = std::move(dev);
    updateIdentityAndProfile();
}

void ObsbotSdkBridge::updateIdentityAndProfile() {
    if (!m_dev) {
        m_identity = {};
        m_profile = DeviceProfileRegistry::genericFallbackProfile();
        return;
    }

    m_identity.serialNumber = QString::fromStdString(m_dev->devSn());
    m_identity.firmwareVersion = QString::fromStdString(m_dev->devVersion());
    m_identity.modelName = QString::fromLatin1(productName(m_dev->productType()));
    m_identity.connectionMode = QString::fromLatin1(devModeName(m_dev->devMode()));
    m_identity.rawEnumId = static_cast<int>(m_dev->productType());

    m_profile = DeviceProfileRegistry::getProfile(m_identity.rawEnumId, m_identity.modelName);
}

bool ObsbotSdkBridge::open() {
    return isConnected();
}

void ObsbotSdkBridge::close() {
    if (m_dev) {
        m_dev->enableDevStatusCallback(false);
    }
}

bool ObsbotSdkBridge::isConnected() const {
    return m_dev != nullptr;
}

DeviceIdentity ObsbotSdkBridge::identity() const {
    return m_identity;
}

DeviceProfile ObsbotSdkBridge::profile() const {
    return m_profile;
}

void ObsbotSdkBridge::setStatusCallback(StatusCallback cb) {
    m_statusCb = std::move(cb);
    if (m_dev && m_statusCb) {
        m_dev->setDevStatusCallbackFunc(&ObsbotSdkBridge::sdkStatusTrampoline, this);
        m_dev->enableDevStatusCallback(true);
    }
}

void ObsbotSdkBridge::setDisconnectCallback(DisconnectCallback cb) {
    m_disconnectCb = std::move(cb);
}

void ObsbotSdkBridge::enableStatusCallback(bool enable) {
    if (m_dev) {
        m_dev->enableDevStatusCallback(enable);
    }
}

void ObsbotSdkBridge::sdkStatusTrampoline(void *param, const void *data) {
    if (!param || !data) return;
    auto *self = static_cast<ObsbotSdkBridge *>(param);
    const auto *st = static_cast<const Device::CameraStatus *>(data);

    DeviceTelemetry telem;
    switch (st->tiny.dev_status) {
    case Device::DevStatusRun:   telem.runState = RunStatus::Awake; break;
    case Device::DevStatusSleep: telem.runState = RunStatus::Asleep; break;
    default:                     telem.runState = RunStatus::Unknown; break;
    }

    telem.rawAiMode = st->tiny.ai_mode;
    telem.rawAiSubMode = st->tiny.ai_sub_mode;
    telem.faceAutofocus = (st->tiny.face_auto_focus != 0);
    telem.hdrActive = (st->tiny.hdr != 0);
    telem.hdrSupported = (st->tiny.hdr_support != 0);
    telem.streamFps = st->tiny.fps;
    telem.micDuringSleep = st->tiny.sleep_micro;
    telem.autoSleepSeconds = st->tiny.auto_sleep_time;
    telem.voiceCtrlMask = st->tiny.voice_ctrl;
    telem.voiceCtrlLang = st->tiny.voice_ctrl_language;
    telem.aiTrackerSpeed = st->tiny.ai_tracker_speed;
    telem.faceAe = false; // Updated when polled or set
    telem.timestamp = std::chrono::steady_clock::now();

    self->m_lastStatus = telem.runState;
    self->m_lastAiMode = telem.rawAiMode;
    self->m_lastAiSubMode = telem.rawAiSubMode;

    if (self->m_statusCb) {
        self->m_statusCb(telem);
    }
}

int ObsbotSdkBridge::wake() {
    if (!m_dev) return -1;
    return m_dev->cameraSetDevRunStatusR(Device::DevStatusRun);
}

int ObsbotSdkBridge::sleep() {
    if (!m_dev) return -1;
    return m_dev->cameraSetDevRunStatusR(Device::DevStatusSleep);
}

int ObsbotSdkBridge::getSleepState(RunStatus &status) {
    if (!m_dev) return -1;
    status = m_lastStatus;
    return 0;
}

int ObsbotSdkBridge::setAutoSleepTimer(int seconds) {
    if (!m_dev) return -1;
    return m_dev->cameraSetSuspendTimeU(seconds);
}

int ObsbotSdkBridge::setMicDuringSleep(bool on) {
    if (!m_dev) return -1;
    return m_dev->cameraSetMicrophoneDuringSleepU(on ? 1 : 0);
}

int ObsbotSdkBridge::gimbalSpeedCtrl(double pitchSpeedDegPerSec, double yawSpeedDegPerSec) {
    if (!m_dev) return -1;
    return m_dev->gimbalSpeedCtrlR(pitchSpeedDegPerSec, yawSpeedDegPerSec, 0.0);
}

int ObsbotSdkBridge::gimbalPtzCtrl(double rollDeg, double pitchDeg, double yawDeg,
                                  double rollSpeed, double pitchSpeed, double yawSpeed) {
    if (!m_dev) return -1;
    return m_dev->gimbalSetSpeedPositionR(static_cast<float>(rollDeg),
                                          static_cast<float>(pitchDeg),
                                          static_cast<float>(yawDeg),
                                          static_cast<float>(rollSpeed),
                                          static_cast<float>(pitchSpeed),
                                          static_cast<float>(yawSpeed));
}

int ObsbotSdkBridge::gimbalStop() {
    if (!m_dev) return -1;
    return m_dev->gimbalSpeedCtrlR(0.0, 0.0, 0.0);
}

int ObsbotSdkBridge::gimbalReset() {
    if (!m_dev) return -1;
    return m_dev->gimbalRstPosR();
}

int ObsbotSdkBridge::getGimbalAttitude(GimbalAttitude &att) {
    if (!m_dev) return -1;
    float xyz[3] = {0, 0, 0};
    const int rc = m_dev->gimbalGetAttitudeInfoR(xyz);
    if (rc == RM_RET_OK) {
        att.rollDeg = xyz[0];
        att.pitchDeg = xyz[1];
        att.yawDeg = xyz[2];
    }
    return rc;
}

int ObsbotSdkBridge::setZoom(double ratio) {
    if (!m_dev) return -1;
    return m_dev->cameraSetZoomAbsoluteR(static_cast<float>(ratio));
}

int ObsbotSdkBridge::getZoom(double &ratio) {
    if (!m_dev) return -1;
    float z = 1.0f;
    const int rc = m_dev->cameraGetZoomAbsoluteR(z);
    if (rc == RM_RET_OK) {
        ratio = z;
    }
    return rc;
}

int ObsbotSdkBridge::setFov(int fovType) {
    if (!m_dev) return -1;
    return m_dev->cameraSetFovU(static_cast<Device::FovType>(fovType));
}

int ObsbotSdkBridge::setAiMode(AiTrackingMode mode, int subMode) {
    if (!m_dev) return -1;
    const ObsbotProductType pType = m_dev->productType();
    if (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite) {
        if (mode == AiTrackingMode::None) {
            m_dev->aiSetEnabledR(false);
            const int rc_mode = m_dev->aiSetWorkModeR(Device::AiMainModeTypeNormal, Device::AiTrackSubModeTypeHumanNormal);
            const int rc_uvc = m_dev->cameraSetAiModeU(Device::AiWorkModeNone, 0);
            qDebug("[bridge] Tiny3 setAiMode(None) -> aiSetEnabledR(false), workMode rc=%d cameraSetAiModeU rc=%d", rc_mode, rc_uvc);
            return (rc_mode == RM_RET_OK || rc_uvc == RM_RET_OK) ? RM_RET_OK : rc_mode;
        } else {
            m_dev->aiSetEnabledR(true);
            Device::AiTrackSubModeType s = Device::AiTrackSubModeTypeHumanNormal;
            float offsetY = 0.0f;
            if (subMode == 0) {
                s = Device::AiTrackSubModeTypeHumanFullBody;
                offsetY = 0.0f;
            } else if (subMode == 1) {
                s = Device::AiTrackSubModeTypeHumanHalfBody;
                offsetY = 0.0f;
            } else if (subMode == 2) {
                s = Device::AiTrackSubModeTypeHumanCloseUp;
                offsetY = -0.15f;
            }
            const int rc_mode = m_dev->aiSetWorkModeR(Device::AiMainModeTypeTrack, s);
            const int rc_uvc = m_dev->cameraSetAiModeU(Device::AiWorkModeHuman, subMode);
            m_dev->aiSetControlParaR(Device::DevControlTargetTypeHuman, Device::DevControlParaTypeOffsetY, offsetY);
            qDebug("[bridge] Tiny3 setAiMode(Track, %d, offsetY=%.2f) -> workMode rc=%d cameraSetAiModeU rc=%d",
                   static_cast<int>(s), offsetY, rc_mode, rc_uvc);
            return (rc_mode == RM_RET_OK || rc_uvc == RM_RET_OK) ? RM_RET_OK : rc_mode;
        }
    }
    const int rc_legacy = m_dev->cameraSetAiModeU(static_cast<Device::AiWorkModeType>(mode), subMode);
    if (mode == AiTrackingMode::None) {
        m_dev->aiSetEnabledR(false);
        m_dev->aiSetTargetSelectR(false);
    } else {
        m_dev->aiSetEnabledR(true);
    }
    return rc_legacy;
}

int ObsbotSdkBridge::getAiMode(int &mode, int &subMode) {
    if (!m_dev) return -1;
    mode = m_lastAiMode;
    subMode = m_lastAiSubMode;
    return 0;
}

int ObsbotSdkBridge::setFramingTarget(TrackingFramingTarget target) {
    if (!m_dev) return -1;
    const ObsbotProductType pType = m_dev->productType();
    if (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite) {
        Device::AiTrackSubModeType s = Device::AiTrackSubModeTypeHumanFullBody;
        float offsetY = 0.0f;
        switch (target) {
        case TrackingFramingTarget::FullBody:
            s = Device::AiTrackSubModeTypeHumanFullBody;
            offsetY = 0.0f;
            break;
        case TrackingFramingTarget::UpperBody:
            s = Device::AiTrackSubModeTypeHumanHalfBody;
            offsetY = 0.0f;
            break;
        case TrackingFramingTarget::CloseUp:
            s = Device::AiTrackSubModeTypeHumanCloseUp;
            offsetY = -0.15f;
            break;
        }
        m_dev->aiSetEnabledR(true);
        const int rc_mode = m_dev->aiSetWorkModeR(Device::AiMainModeTypeTrack, s);
        const int rc_uvc = m_dev->cameraSetAiModeU(Device::AiWorkModeHuman, static_cast<int>(target));
        m_dev->aiSetControlParaR(Device::DevControlTargetTypeHuman, Device::DevControlParaTypeOffsetY, offsetY);
        return (rc_mode == RM_RET_OK || rc_uvc == RM_RET_OK) ? RM_RET_OK : rc_mode;
    }
    return m_dev->cameraSetAiModeU(Device::AiWorkModeHuman, static_cast<int>(target));
}

int ObsbotSdkBridge::setFaceFocus(bool on) {
    if (!m_dev) return -1;
    return m_dev->cameraSetFaceFocusR(on);
}

int ObsbotSdkBridge::setTrackSpeed(int speedType) {
    if (!m_dev) return -1;
    const ObsbotProductType pType = m_dev->productType();
    int rc = -1;
    if (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite) {
        rc = m_dev->aiSetGestureTrackParaR(Device::DevGestureTrackParaTypeTrackSpeed, speedType);
        qDebug("[bridge] aiSetGestureTrackParaR(TrackSpeed, %d) -> rc=%d", speedType, rc);
        if (rc != RM_RET_OK) {
            rc = m_dev->aiSetTrackSpeedTypeR(static_cast<Device::AiTrackSpeedType>(speedType));
            qDebug("[bridge] fallback aiSetTrackSpeedTypeR(%d) -> rc=%d", speedType, rc);
        }
    } else {
        rc = m_dev->aiSetTrackSpeedTypeR(static_cast<Device::AiTrackSpeedType>(speedType));
        qDebug("[bridge] aiSetTrackSpeedTypeR(%d) -> rc=%d", speedType, rc);
    }
    return rc;
}

int ObsbotSdkBridge::setGestureControl(bool on) {
    if (!m_dev) return -1;
    int okCount = 0;
    const ObsbotProductType pType = m_dev->productType();
    const bool isTiny3 = (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite);

    // 1. Parameter switches (verified on Tiny 3 Lite hardware via sdk-probe)
    if (m_dev->aiSetGestureParaR(Device::DevGestureParaTypeGesture, on) == 0) okCount++;
    if (m_dev->aiSetGestureParaR(Device::DevGestureParaTypeTargetSelection, on) == 0) okCount++;
    if (m_dev->aiSetGestureParaR(Device::DevGestureParaTypeZoom, on) == 0) okCount++;

    // 2. Dedicated switches (Tiny 2, Tiny 3 / Lite, Tail Air)
    if (m_dev->aiSetGestureTargetSelectR(on) == 0) okCount++;
    if (m_dev->aiSetGestureZoomR(on) == 0) okCount++;

    // 3. Individual gesture switches
    if (m_dev->aiSetGestureCtrlIndividualR(0, on) == 0) okCount++;
    if (m_dev->aiSetGestureCtrlIndividualR(1, on) == 0) okCount++;
    if (m_dev->aiSetGestureCtrlIndividualR(2, on) == 0) okCount++;

    // 4. Legacy UVC extension switch (Tiny 1, Tiny 4K, Meet2 only - NEVER call on Tiny 3)
    if (!isTiny3) {
        if (m_dev->cameraSetGestureControlU(on, 0, on, 200) == 0) okCount++;
    }

    return (okCount > 0) ? 0 : -1;
}

int ObsbotSdkBridge::setVoiceControlState(int cmd, int state) {
    if (!m_dev) return -1;
    return m_dev->cameraSetAudioCtrlStateU(static_cast<Device::AudioCtrlCmdType>(cmd), state);
}

int ObsbotSdkBridge::setVoiceControlLanguage(int lang) {
    if (!m_dev) return -1;
    return m_dev->cameraSetAudioCtrlStateU(Device::AudioCtrlLanguage, lang);
}

int ObsbotSdkBridge::setImageParam(const QString &param, int value) {
    if (!m_dev) return -1;
    if (param == QLatin1String("brightness")) {
        return m_dev->cameraSetImageBrightnessR(value);
    } else if (param == QLatin1String("contrast")) {
        return m_dev->cameraSetImageContrastR(value);
    } else if (param == QLatin1String("saturation")) {
        return m_dev->cameraSetImageSaturationR(value);
    } else if (param == QLatin1String("sharpness")) {
        return m_dev->cameraSetImageSharpR(value);
    }
    return -1;
}

int ObsbotSdkBridge::getImageParams(int &brightness, int &contrast, int &saturation, int &sharpness) {
    if (!m_dev) return -1;
    m_dev->cameraGetImageBrightnessR(brightness);
    m_dev->cameraGetImageContrastR(contrast);
    m_dev->cameraGetImageSaturationR(saturation);
    m_dev->cameraGetImageSharpR(sharpness);
    return RM_RET_OK;
}

int ObsbotSdkBridge::setWhiteBalance(WhiteBalanceMode mode, int tempKelvin) {
    if (!m_dev) return -1;
    const auto sdkMode = (mode == WhiteBalanceMode::Auto)
                             ? Device::DevWhiteBalanceAuto
                             : Device::DevWhiteBalanceManual;
    return m_dev->cameraSetWhiteBalanceR(sdkMode, tempKelvin);
}

int ObsbotSdkBridge::getWhiteBalance(WhiteBalanceMode &mode, int &tempKelvin) {
    if (!m_dev) return -1;
    Device::DevWhiteBalanceType wb_type = Device::DevWhiteBalanceAuto;
    int32_t wb_param = 5000;
    const int rc = m_dev->cameraGetWhiteBalanceR(wb_type, wb_param);
    if (rc == RM_RET_OK) {
        mode = (wb_type == Device::DevWhiteBalanceAuto) ? WhiteBalanceMode::Auto : WhiteBalanceMode::Manual;
        tempKelvin = wb_param;
    }
    return rc;
}

int ObsbotSdkBridge::setExposureMode(int mode) {
    if (!m_dev) return -1;
    return m_dev->cameraSetExposureModeR(mode);
}

int ObsbotSdkBridge::setExposureAbsolute(int shutterTime, bool autoEnabled) {
    if (!m_dev) return -1;
    return m_dev->cameraSetExposureAbsolute(shutterTime, autoEnabled);
}

int ObsbotSdkBridge::getExposureAbsolute(int &shutterTime, bool &autoEnabled) {
    if (!m_dev) return -1;
    int32_t st = 0;
    const int rc = m_dev->cameraGetExposureAbsolute(st, autoEnabled);
    if (rc == RM_RET_OK) {
        shutterTime = st;
    }
    return rc;
}

int ObsbotSdkBridge::setFaceAe(bool enabled) {
    if (!m_dev) return -1;
    return m_dev->cameraSetFaceAER(enabled ? 1 : 0);
}

int ObsbotSdkBridge::setHdr(bool on) {
    if (!m_dev) return -1;
    return m_dev->cameraSetWdrR(on ? 1 : 0);
}

int ObsbotSdkBridge::getHdr(bool &on) {
    if (!m_dev) return -1;
    int wdr = 0;
    const int rc = m_dev->cameraGetWdrR(wdr);
    if (rc == RM_RET_OK) {
        on = (wdr != 0);
    }
    return rc;
}

int ObsbotSdkBridge::saveHardwarePreset(int index, double pitchDeg, double yawDeg, double zoomRatio, const QString &name) {
    if (!m_dev) return -1;
    Device::PresetPosInfo info{};
    info.id = index + 1;
    info.pitch = static_cast<float>(pitchDeg);
    info.yaw = static_cast<float>(yawDeg);
    info.zoom = static_cast<float>(zoomRatio);
    info.roll = 0.0f;
    const QByteArray utf8Name = name.toUtf8();
    info.name_len = qMin(static_cast<int>(utf8Name.size()), 63);
    qstrncpy(info.name, utf8Name.constData(), sizeof(info.name));
    return m_dev->aiAddGimbalPresetR(&info);
}

int ObsbotSdkBridge::recallHardwarePreset(int index) {
    if (!m_dev) return -1;
    return m_dev->aiTrgGimbalPresetR(index + 1);
}

} // namespace Obsbot
