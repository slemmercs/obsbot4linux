#include "ObsbotSdkBridge.h"
#include "V4l2DeviceResolver.h"
#include "../domain/DeviceProfileRegistry.h"
#include <dev/devs.hpp>

#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>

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
    if (m_dev) {
        if (m_statusCb) {
            m_dev->setDevStatusCallbackFunc(&ObsbotSdkBridge::sdkStatusTrampoline, this);
            m_dev->enableDevStatusCallback(true);
        }
        if (m_eventNotifyCb) {
            m_dev->setDevEventNotifyCallbackFunc(&ObsbotSdkBridge::sdkDevEventTrampoline, this);
            m_dev->enableDevStatusCallback(true);
        }
    }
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
        m_dev->setDevEventNotifyCallbackFunc(nullptr, nullptr);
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

void ObsbotSdkBridge::setEventNotifyCallback(EventNotifyCallback cb) {
    m_eventNotifyCb = std::move(cb);
    if (m_dev && m_eventNotifyCb) {
        m_dev->setDevEventNotifyCallbackFunc(&ObsbotSdkBridge::sdkDevEventTrampoline, this);
        m_dev->enableDevStatusCallback(true);
    }
}

void ObsbotSdkBridge::sdkDevEventTrampoline(void *param, int32_t event_type, const void *result, int32_t len) {
    if (!param) return;
    auto *self = static_cast<ObsbotSdkBridge *>(param);
    if (self->m_eventNotifyCb) {
        self->m_eventNotifyCb(event_type, result, len);
    }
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

    const ObsbotProductType pType = self->m_dev ? self->m_dev->productType() : ObsbotProdTiny;
    const bool isTiny3 = (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite);
    if (isTiny3) {
        Device::AiStatus aiSt{};
        if (self->m_dev && self->m_dev->aiGetAiStatusR(&aiSt) == 0) {
            const int mainMode = static_cast<int>(aiSt.ai_main_mode);
            telem.rawAiMode = (mainMode == static_cast<int>(Device::AiMainModeTypeTrack)) ? 2 :
                              (mainMode == static_cast<int>(Device::AiMainModeTypeGroup)) ? 1 : 0;
            if (telem.rawAiMode > 0 && aiSt.ai_track_sub_mode > 0) {
                telem.rawAiSubMode = static_cast<int>(aiSt.ai_track_sub_mode);
            } else {
                telem.rawAiSubMode = self->m_lastAiSubMode;
            }
            self->m_lastAiMode = telem.rawAiMode;
            self->m_lastAiSubMode = telem.rawAiSubMode;
        } else {
            telem.rawAiMode = self->m_lastAiMode;
            telem.rawAiSubMode = self->m_lastAiSubMode;
        }
    } else {
        telem.rawAiMode = st->tiny.ai_mode;
        telem.rawAiSubMode = st->tiny.ai_sub_mode;
    }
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
    if (!isTiny3) {
        self->m_lastAiMode = telem.rawAiMode;
        self->m_lastAiSubMode = telem.rawAiSubMode;
    }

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
    const float sRoll = (rollSpeed > 0.0) ? static_cast<float>(rollSpeed) : 30.0f;
    const float sPitch = (pitchSpeed > 0.0) ? static_cast<float>(pitchSpeed) : 30.0f;
    const float sYaw = (yawSpeed > 0.0) ? static_cast<float>(yawSpeed) : 30.0f;
    const int rc = m_dev->gimbalSetSpeedPositionR(static_cast<float>(rollDeg),
                                                  static_cast<float>(pitchDeg),
                                                  static_cast<float>(yawDeg),
                                                  sRoll,
                                                  sPitch,
                                                  sYaw);
    qDebug("[bridge] gimbalPtzCtrl(pitch=%.2f, yaw=%.2f, spd=%.1f) -> rc=%d", pitchDeg, yawDeg, sPitch, rc);
    return rc;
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
    const int rc = m_dev->cameraSetZoomAbsoluteR(static_cast<float>(ratio));
    qDebug("[bridge] cameraSetZoomAbsoluteR(%.2f) -> rc=%d", ratio, rc);
    return rc;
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

void ObsbotSdkBridge::setFovZoomRatios(double med, double narrow) {
    m_fovMedZoom = static_cast<float>(med);
    m_fovNarrowZoom = static_cast<float>(narrow);
}

int ObsbotSdkBridge::setFov(int fovType) {
    if (!m_dev) return -1;
    const ObsbotProductType pType = m_dev->productType();
    if (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite) {
        // Tiny 3 Lite sensor has a fixed focal length lens. cameraSetFovU returns success from
        // firmware but does not alter sensor crop. Field of view is achieved via sensor crop
        // (digital zoom): Wide (86°) = 1.00x, Medium = m_fovMedZoom, Narrow = m_fovNarrowZoom.
        float z = 1.0f;
        if (fovType == 1) z = m_fovMedZoom;
        else if (fovType == 2) z = m_fovNarrowZoom;
        m_dev->cameraSetFovU(static_cast<Device::FovType>(fovType));
        const int rc = m_dev->cameraSetZoomAbsoluteR(z);
        qDebug("[bridge] Tiny3 setFov(%d) -> cameraSetZoomAbsoluteR(%.2f) rc=%d", fovType, z, rc);
        return rc;
    }
    const int rc = m_dev->cameraSetFovU(static_cast<Device::FovType>(fovType));
    qDebug("[bridge] cameraSetFovU(fovType=%d) -> rc=%d", fovType, rc);
    return rc;
}

int ObsbotSdkBridge::setAiMode(AiTrackingMode mode, int subMode) {
    if (!m_dev) return -1;
    m_lastAiMode = static_cast<int>(mode);
    if (subMode >= 0) {
        m_lastAiSubMode = subMode;
    }
    const ObsbotProductType pType = m_dev->productType();
    if (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite) {
        if (mode == AiTrackingMode::None) {
            // Release active target selection to return LED to standby (Green)
            const int rc_del = m_dev->aiDelSelectedTargetR();
            m_dev->aiSetAiTrackModeEnabledR(Device::AiTrackNormal, false);

            Device::DevTargetSelection delSel{};
            delSel.selection_type = Device::DevTargetSelectionTypeDelete;
            delSel.class_type = Device::DevTargetClassTypeIgnored;
            delSel.zoom_type = Device::DevTargetZoomTypeIgnored;
            delSel.view_type = Device::DevTargetViewTypeIgnored;
            m_dev->aiSetSelectedTargetR(delSel);

            // Reset vertical framing offset
            m_dev->aiSetVerticalOffset(0.0f);

            // Tiny 3 native disable tracking: invoke native Remo aiSetWorkModeR.
            // Do NOT call legacy cameraSetAiModeU or legacy aiSetTargetSelectR
            // which disrupts Tiny 3 NPU communications and triggers watchdog red error state.
            const int rc_mode = m_dev->aiSetWorkModeR(Device::AiMainModeTypeNormal, Device::AiTrackSubModeTypeHumanNormal);
            m_dev->gimbalSpeedCtrlR(0.0, 0.0, 0.0);
            qDebug("[bridge] Tiny3 setAiMode(None) -> aiDelSelectedTargetR rc=%d, aiSetWorkModeR(Normal) rc=%d",
                   rc_del, rc_mode);
            return rc_mode;
        } else if (mode == AiTrackingMode::Group) {
            const int rc_mode = m_dev->aiSetWorkModeR(Device::AiMainModeTypeGroup, Device::AiTrackSubModeTypeHumanNormal);
            qDebug("[bridge] Tiny3 setAiMode(Group) -> aiSetWorkModeR(Group) rc=%d", rc_mode);
            return rc_mode;
        } else {
            Device::AiTrackSubModeType s = Device::AiTrackSubModeTypeHumanFullBody;
            Device::AiTrackModeType trackMode = Device::AiTrackHumanFullBody;
            Device::DevTargetZoomType zType = Device::DevTargetZoomTypeFullBody;
            const int effectiveSub = (subMode >= 0) ? subMode : m_lastAiSubMode;
            if (effectiveSub == 1) {
                s = Device::AiTrackSubModeTypeHumanHalfBody;
                trackMode = Device::AiTrackHumanHalfBody;
                zType = Device::DevTargetZoomTypeHalfBody;
            } else if (effectiveSub == 2) {
                s = Device::AiTrackSubModeTypeHumanCloseUp;
                trackMode = Device::AiTrackHumanCloseUp;
                zType = Device::DevTargetZoomTypeCloseUp;
            } else {
                s = Device::AiTrackSubModeTypeHumanFullBody;
                trackMode = Device::AiTrackHumanFullBody;
                zType = Device::DevTargetZoomTypeFullBody;
            }

            // Tiny 3 native tracking control via Remo v3 protocol:
            // 1. aiSetWorkModeR(AiMainModeTypeTrack, s) sets NPU operating mode to single-person track
            const int rc_mode = m_dev->aiSetWorkModeR(Device::AiMainModeTypeTrack, s);

            // 2. aiSetAiTrackModeEnabledR engages Remo v3 tracking with framing sub-mode
            const int rc_track_en = m_dev->aiSetAiTrackModeEnabledR(trackMode, true);

            // 3. Acquire/lock target using native Remo v3 target selection commands:
            // Instructs the NPU to select and lock the detected subject in the frame
            const int rc_pos = m_dev->aiSetSelectTargetByPos(0.5f, 0.5f, Device::AiTargetAuto);
            const int rc_central = m_dev->aiSetSelectCentralTarget(Device::AiTargetAuto);

            // 4. Dispatch unified Remo v3 target selection with valid zoom framing
            Device::DevTargetSelection sel{};
            sel.selection_type = Device::DevTargetSelectionTypeCenter;
            sel.class_type = Device::DevTargetClassTypeHuman;
            sel.zoom_type = zType;
            sel.view_type = Device::DevTargetViewTypeIgnored;
            sel.location.point.x = 0.5f;
            sel.location.point.y = 0.5f;
            const int rc_sel = m_dev->aiSetSelectedTargetR(sel);

            // 5. Close-Up vertical framing adjustment:
            // When Close-Up framing is active, adjust vertical offset upward so the camera
            // frames the head/face in the center rather than the chest.
            if (effectiveSub == 2) {
                m_dev->aiSetVerticalOffset(0.18f);
            } else {
                m_dev->aiSetVerticalOffset(0.0f);
            }

            qDebug("[bridge] Tiny3 setAiMode(Track, sub=%d) -> workMode rc=%d, trackEn rc=%d, pos rc=%d, central rc=%d, sel rc=%d",
                   effectiveSub, rc_mode, rc_track_en, rc_pos, rc_central, rc_sel);
            return rc_mode;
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
    const ObsbotProductType pType = m_dev->productType();
    const bool isTiny3 = (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite);
    if (isTiny3) {
        Device::AiStatus aiSt{};
        if (m_dev->aiGetAiStatusR(&aiSt) == 0) {
            const int mainMode = static_cast<int>(aiSt.ai_main_mode);
            m_lastAiMode = (mainMode == static_cast<int>(Device::AiMainModeTypeTrack)) ? 2 :
                           (mainMode == static_cast<int>(Device::AiMainModeTypeGroup)) ? 1 : 0;
            if (m_lastAiMode > 0 && aiSt.ai_track_sub_mode > 0) {
                m_lastAiSubMode = static_cast<int>(aiSt.ai_track_sub_mode);
            }
        }
    }
    mode = m_lastAiMode;
    subMode = m_lastAiSubMode;
    return 0;
}

int ObsbotSdkBridge::setFramingTarget(TrackingFramingTarget target) {
    if (!m_dev) return -1;
    return setAiMode(AiTrackingMode::Human, static_cast<int>(target));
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
    return setGestureGranular(on, on, on, false, 2.0);
}

int ObsbotSdkBridge::setGestureGranular(bool masterOn, bool targetSelect, bool zoomToggle, bool dynamicZoom, double zoomFactor) {
    if (!m_dev) return -1;
    int okCount = 0;
    const ObsbotProductType pType = m_dev->productType();
    const bool isTiny3 = (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite);

    if (isTiny3) {
        // STRICTLY MODERN REMO V3 PROTOCOL ONLY FOR TINY 3 / TINY 3 LITE
        // Uses Remo v3 opcode 0x0b / 0x7e (cmd_set=11, cmd_id=126).
        // Zero legacy calls executed to prevent firmware confusion or watchdog reset.
        if (m_dev->aiSetGestureParaR(Device::DevGestureParaTypeGesture, masterOn) == 0) okCount++;
        if (m_dev->aiSetGestureParaR(Device::DevGestureParaTypeTargetSelection, targetSelect) == 0) okCount++;
        if (m_dev->aiSetGestureParaR(Device::DevGestureParaTypeZoom, zoomToggle) == 0) okCount++;
        if (m_dev->aiSetGestureParaR(Device::DevGestureParaTypeDynamicZoom, dynamicZoom) == 0) okCount++;

        // dev.hpp: DevGestureParaTypeZoomFactor takes a float in 100x units (e.g. 200.0f = 2.0x)
        const float factor100x = static_cast<float>(zoomFactor * 100.0);
        if (m_dev->aiSetGestureParaR(Device::DevGestureParaTypeZoomFactor, factor100x) == 0) okCount++;

        qDebug("[bridge] Tiny3 setGestureGranular master=%d target=%d zoom=%d dynZoom=%d factor=%.1f (100x=%.1f) -> okCount=%d",
               masterOn, targetSelect, zoomToggle, dynamicZoom, zoomFactor, factor100x, okCount);
        return (okCount > 0) ? 0 : -1;
    } else {
        // Legacy cameras (Tiny 1, Tiny 4K, Tiny 2, Tail Air)
        if (pType == ObsbotProdTailAir || pType == ObsbotProdTiny2) {
            if (m_dev->aiSetGestureTargetSelectR(targetSelect) == 0) okCount++;
            if (m_dev->aiSetGestureZoomR(zoomToggle) == 0) okCount++;
            if (m_dev->aiSetGestureCtrlIndividualR(0, targetSelect) == 0) okCount++;
            if (m_dev->aiSetGestureCtrlIndividualR(1, zoomToggle) == 0) okCount++;
            if (m_dev->aiSetGestureCtrlIndividualR(2, dynamicZoom) == 0) okCount++;
            if (m_dev->aiSetGestureZoomFactorR(static_cast<float>(zoomFactor)) == 0) okCount++;
        } else {
            // Tiny 1 / Tiny 4K (UVC extension)
            const uint16_t val = static_cast<uint16_t>(zoomFactor * 100.0);
            if (m_dev->cameraSetGestureControlU(targetSelect, 0, zoomToggle, val) == 0) okCount++;
        }
        return (okCount > 0) ? 0 : -1;
    }
}

int ObsbotSdkBridge::getGestureGranular(bool &masterOn, bool &targetSelect, bool &zoomToggle, bool &dynamicZoom, double &zoomFactor) {
    if (!m_dev) return -1;
    const ObsbotProductType pType = m_dev->productType();
    const bool isTiny3 = (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite);

    if (isTiny3) {
        bool m = false, t = false, z = false, dz = false;
        float f = 200.0f;
        int rc0 = m_dev->aiGetGestureParaR(Device::DevGestureParaTypeGesture, m);
        int rc1 = m_dev->aiGetGestureParaR(Device::DevGestureParaTypeTargetSelection, t);
        int rc2 = m_dev->aiGetGestureParaR(Device::DevGestureParaTypeZoom, z);
        int rc3 = m_dev->aiGetGestureParaR(Device::DevGestureParaTypeDynamicZoom, dz);
        int rc4 = m_dev->aiGetGestureParaR(Device::DevGestureParaTypeZoomFactor, f);
        if (rc0 == 0 || rc1 == 0 || rc2 == 0 || rc3 == 0 || rc4 == 0) {
            masterOn = m;
            targetSelect = t;
            zoomToggle = z;
            dynamicZoom = dz;
            zoomFactor = (f > 10.0f) ? (f / 100.0) : 2.0;
            return 0;
        }
        return -1;
    } else {
        Device::AiStatus aiStatus{};
        if (m_dev->aiGetAiStatusR(&aiStatus) == 0) {
            masterOn = aiStatus.gesture_target || aiStatus.gesture_zoom;
            targetSelect = aiStatus.gesture_target;
            zoomToggle = aiStatus.gesture_zoom;
            dynamicZoom = aiStatus.gesture_dynamic_zoom;
            zoomFactor = aiStatus.gesture_zoom_factor > 0 ? (aiStatus.gesture_zoom_factor / 100.0) : 2.0;
            return 0;
        }
        return -1;
    }
}

int ObsbotSdkBridge::setVoiceControlState(int cmd, int state) {
    if (!m_dev) return -1;
    // Set zoom factor percentage to 100 so voice zoom commands know the target step
    m_dev->cameraSetAudioCtrlStateU(Device::AudioCtrlZoomFactor, 100);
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
    int rc = m_dev->cameraSetWhiteBalanceR(sdkMode, tempKelvin);
    if (rc != RM_RET_OK) {
        // Fallback to V4L2 user controls directly if SDK call fails
        const QString devNode = V4l2DeviceResolver::findObsbotVideoDevice();
        if (!devNode.isEmpty()) {
            int fd = ::open(devNode.toLatin1().constData(), O_RDWR);
            if (fd >= 0) {
                struct v4l2_control ctrl{};
                if (mode == WhiteBalanceMode::Auto) {
                    ctrl.id = V4L2_CID_AUTO_WHITE_BALANCE;
                    ctrl.value = 1;
                    if (::ioctl(fd, VIDIOC_S_CTRL, &ctrl) == 0) {
                        rc = RM_RET_OK;
                    }
                } else {
                    ctrl.id = V4L2_CID_AUTO_WHITE_BALANCE;
                    ctrl.value = 0;
                    ::ioctl(fd, VIDIOC_S_CTRL, &ctrl);
                    ctrl.id = V4L2_CID_WHITE_BALANCE_TEMPERATURE;
                    ctrl.value = tempKelvin;
                    if (::ioctl(fd, VIDIOC_S_CTRL, &ctrl) == 0) {
                        rc = RM_RET_OK;
                    }
                }
                ::close(fd);
            }
        }
    }
    return rc;
}

int ObsbotSdkBridge::getWhiteBalance(WhiteBalanceMode &mode, int &tempKelvin) {
    if (!m_dev) return -1;
    Device::DevWhiteBalanceType wb_type = Device::DevWhiteBalanceAuto;
    int32_t wb_param = 5000;
    int rc = m_dev->cameraGetWhiteBalanceR(wb_type, wb_param);
    if (rc == RM_RET_OK) {
        mode = (wb_type == Device::DevWhiteBalanceAuto) ? WhiteBalanceMode::Auto : WhiteBalanceMode::Manual;
        tempKelvin = wb_param;
        return rc;
    }
    // Fallback to V4L2 user controls
    const QString devNode = V4l2DeviceResolver::findObsbotVideoDevice();
    if (!devNode.isEmpty()) {
        int fd = ::open(devNode.toLatin1().constData(), O_RDWR);
        if (fd >= 0) {
            struct v4l2_control ctrl{};
            ctrl.id = V4L2_CID_AUTO_WHITE_BALANCE;
            if (::ioctl(fd, VIDIOC_G_CTRL, &ctrl) == 0) {
                mode = (ctrl.value != 0) ? WhiteBalanceMode::Auto : WhiteBalanceMode::Manual;
                rc = RM_RET_OK;
            }
            ctrl.id = V4L2_CID_WHITE_BALANCE_TEMPERATURE;
            if (::ioctl(fd, VIDIOC_G_CTRL, &ctrl) == 0) {
                tempKelvin = ctrl.value;
                rc = RM_RET_OK;
            }
            ::close(fd);
        }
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

int ObsbotSdkBridge::setAntiFlicker(AntiFlickerMode mode) {
    if (!m_dev) return -1;
    int32_t freq = static_cast<int32_t>(mode);
    return m_dev->cameraSetAntiFlickR(freq);
}

int ObsbotSdkBridge::getAntiFlicker(AntiFlickerMode &mode) {
    if (!m_dev) return -1;
    int32_t freq = 3;
    const int rc = m_dev->cameraGetAntiFlickR(freq);
    if (rc == RM_RET_OK) {
        mode = static_cast<AntiFlickerMode>(freq);
    }
    return rc;
}

int ObsbotSdkBridge::setLedEnabled(bool enabled) {
    if (!m_dev) return -1;
    const ObsbotProductType pType = m_dev->productType();
    if (pType == ObsbotProdTiny3 || pType == ObsbotProdTiny3Lite) {
        int rc = m_dev->sysMgSetLedEnabledR(enabled);
        qDebug("[bridge] Tiny3 sysMgSetLedEnabledR(%d) -> rc=%d", enabled ? 1 : 0, rc);
        if (rc != RM_RET_OK) {
            rc = m_dev->sysMgSetLedBrightnessR(enabled ? 2 : 0);
            qDebug("[bridge] Tiny3 fallback sysMgSetLedBrightnessR(%d) -> rc=%d", enabled ? 2 : 0, rc);
        }
        return rc;
    }
    return m_dev->cameraSetLedCtrlU(enabled);
}

int ObsbotSdkBridge::getLedEnabled(bool &enabled) {
    if (!m_dev) return -1;
    bool en = true;
    const int rc = m_dev->sysMgGetLedEnabledR(en);
    if (rc == RM_RET_OK) {
        enabled = en;
    }
    return rc;
}

int ObsbotSdkBridge::setLedBrightness(int level) {
    if (!m_dev) return -1;
    const uint8_t lvl = static_cast<uint8_t>(std::clamp(level, 0, 3));
    const int rc = m_dev->sysMgSetLedBrightnessR(lvl);
    qDebug("[bridge] Tiny3 sysMgSetLedBrightnessR(%d) -> rc=%d", lvl, rc);
    return rc;
}

int ObsbotSdkBridge::getLedBrightness(int &level) {
    if (!m_dev) return -1;
    uint8_t lvl = 2;
    const int rc = m_dev->sysMgGetLedBrightnessR(lvl);
    if (rc == RM_RET_OK) {
        level = lvl;
    }
    return rc;
}

int ObsbotSdkBridge::setAudioMode(AudioMode mode) {
    if (!m_dev) return -1;
    Device::AudioMode sdkMode{};
    sdkMode.source = 0;
    sdkMode.mode = static_cast<uint8_t>(mode);
    const int rc = m_dev->cameraSetAudioModeU(sdkMode);
    qDebug("[bridge] Tiny3 cameraSetAudioModeU(source=0, mode=%d) -> rc=%d", static_cast<int>(mode), rc);
    return rc;
}

int ObsbotSdkBridge::getAudioMode(AudioMode &mode) {
    Q_UNUSED(mode);
    return 0;
}

int ObsbotSdkBridge::saveHardwarePreset(int index, double pitchDeg, double yawDeg, double zoomRatio,
                                        const QString &name, bool aiTrack, int framing) {
    if (!m_dev || index < 0 || index >= 3) return -1;
    Device::PresetPosInfo info{};
    info.id = index;
    info.pitch = static_cast<float>(pitchDeg);
    info.yaw = static_cast<float>(yawDeg);
    info.zoom = static_cast<float>(zoomRatio);
    info.roll = 0.0f;
    const QByteArray utf8Name = name.toUtf8();
    info.name_len = qMin(static_cast<int>(utf8Name.size()), 63);
    qstrncpy(info.name, utf8Name.constData(), sizeof(info.name));

    // For Tiny 3 / Tiny 3 Lite, presets_flag must be false because Tiny 3 firmware
    // does not support the legacy 40-byte PresetsAction structure (calling it trips motor watchdog fault).
    int rc = m_dev->aiAddGimbalPresetR(&info);
    if (rc != RM_RET_OK) {
        rc = m_dev->aiUpdGimbalPresetR(&info, false);
    }
    qDebug("[bridge] saveHardwarePreset(index=%d, pitch=%.2f, yaw=%.2f, zoom=%.2f, name='%s') -> rc=%d",
           index, pitchDeg, yawDeg, zoomRatio, qPrintable(name), rc);

    const bool isTiny3 = (m_identity.rawEnumId == 18 || m_identity.rawEnumId == 19 ||
                          m_dev->productType() == ObsbotProdTiny3 || m_dev->productType() == ObsbotProdTiny3Lite);
    if (!isTiny3) {
        Device::PresetsAction act;
        act.ai_track_type = aiTrack ? 0 : -1;
        act.ai_track_mode = -1;
        act.auto_focus = -1;
        act.auto_focus_priority = -1;
        act.manual_focus_val = -1;
        act.auto_exposure = -1;
        act.auto_exposure_priority = -1;
        act.ev_compensation = -128;
        act.manual_shutter = -1;
        act.manual_iso = -1;
        act.wb_type = -1;
        act.wb_manual_color_temp = -1;
        act.background[0] = 0;
        act.background[1] = 0;
        act.background[2] = 0;
        act.background[3] = 0;
        act.contrast = -1;
        act.saturation = -1;
        act.sharpness = -1;
        act.hue = -1;
        act.auto_frame = aiTrack ? static_cast<int8_t>(framing + 1) : 0;
        act.ai_mode = -1;
        act.manual_adjust_mode = -1;
        act.red_gain = -1;
        act.blue_gain = -1;
        act.bax = -1;
        act.gmy = -1;
        act.iso_down = 0;
        act.iso_up = 0;
        std::memset(act.rvd, 0, sizeof(act.rvd));

        const int actRc = m_dev->aiSetPresetsActionR(act, index);
        qDebug("[bridge] aiSetPresetsActionR(preset=%d, aiTrack=%d, framing=%d) -> rc=%d", index + 1, aiTrack ? 1 : 0, framing, actRc);
    }
    return rc;
}

int ObsbotSdkBridge::recallHardwarePreset(int index) {
    if (!m_dev || index < 0 || index >= 3) return -1;
    return m_dev->aiTrgGimbalPresetR(index);
}

int ObsbotSdkBridge::deleteHardwarePreset(int index) {
    if (!m_dev || index < 0 || index >= 3) return -1;
    return m_dev->aiDelGimbalPresetR(index);
}

int ObsbotSdkBridge::getHardwarePresets(std::array<CameraPreset, 3> &presets) {
    if (!m_dev) return -1;
    Device::DevDataArray ids{};
    const int rc = m_dev->aiGetGimbalPresetListR(&ids);
    if (rc != RM_RET_OK) return rc;

    for (int i = 0; i < ids.len; ++i) {
        const int id = ids.data_int32[i];
        if (id >= 0 && id < 3) {
            Device::PresetPosInfo info{};
            if (m_dev->aiGetGimbalPresetInfoWithIdR(&info, id) == RM_RET_OK) {
                presets[id].set = true;
                presets[id].pitchDeg = info.pitch;
                presets[id].yawDeg = info.yaw;
                presets[id].zoomRatio = info.zoom;
                presets[id].name = QString::fromUtf8(info.name, info.name_len);

                const bool isTiny3 = (m_identity.rawEnumId == 18 || m_identity.rawEnumId == 19 ||
                                      m_dev->productType() == ObsbotProdTiny3 || m_dev->productType() == ObsbotProdTiny3Lite);
                if (!isTiny3) {
                    Device::PresetsAction act{};
                    if (m_dev->aiGetPresetsActionR(act, id) == RM_RET_OK) {
                        presets[id].aiTrack = (act.ai_track_type == 11 || (act.ai_track_type >= 0 && act.auto_frame > 0));
                        presets[id].framing = (act.auto_frame >= 1 && act.auto_frame <= 3) ? (act.auto_frame - 1) : 0;
                    }
                }
            }
        }
    }
    return RM_RET_OK;
}

int ObsbotSdkBridge::resetToFactoryDefaults() {
    if (!m_dev) return -1;
    setAiMode(AiTrackingMode::None, 0);
    m_dev->aiSetControlParaR(Device::DevControlTargetTypeHuman, Device::DevControlParaTypeOffsetY, 0.0f);
    const int rc = m_dev->cameraSetRestoreFactorySettingsR();
    qDebug("[bridge] cameraSetRestoreFactorySettingsR rc=%d", rc);
    return rc;
}

} // namespace Obsbot
