#include "../src/hal/MockCameraDevice.h"
#include <QCoreApplication>
#include <cstdio>

using namespace Obsbot;

static int failures = 0;
#define CHECK(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL: %s (line %d)\n", #cond, __LINE__); \
        ++failures; \
    } \
} while (0)

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);

    // 1. Tiny 3 Lite Mock initialization & profile validation
    MockCameraDevice tiny3Lite(19, QStringLiteral("Tiny 3 Lite"));
    CHECK(!tiny3Lite.isConnected());
    CHECK(tiny3Lite.open());
    CHECK(tiny3Lite.isConnected());
    CHECK(tiny3Lite.identity().modelName == QStringLiteral("Tiny 3 Lite"));
    CHECK(tiny3Lite.identity().rawEnumId == 19);
    CHECK(tiny3Lite.profile().supportsGimbal == true);
    CHECK(tiny3Lite.profile().supportsPanTilt == true);
    CHECK(tiny3Lite.profile().supportsZoom == true);
    CHECK(tiny3Lite.profile().supportsVoiceControl == true);
    CHECK(tiny3Lite.profile().supportsExposure == true);
    CHECK(tiny3Lite.profile().supportsFaceAe == true);
    CHECK(tiny3Lite.profile().supportsTrackSpeed == true);
    CHECK(tiny3Lite.profile().supportsGroupTracking == false);
    CHECK(tiny3Lite.profile().supportsSpeechMode == false);

    // 2. Meet Series Mock initialization & fixed-mount validation
    MockCameraDevice meetCam(5, QStringLiteral("Meet"));
    CHECK(meetCam.open());
    CHECK(meetCam.profile().supportsGimbal == false);
    CHECK(meetCam.profile().supportsPanTilt == false);
    CHECK(meetCam.profile().supportsZoom == true);

    // 3. PTZ & Zoom Command verification
    CHECK(tiny3Lite.gimbalSpeedCtrl(10.0, -15.0) == 0);
    CHECK(tiny3Lite.speedCallCount() == 1);
    CHECK(tiny3Lite.gimbalStop() == 0);
    CHECK(tiny3Lite.stopCallCount() == 1);

    CHECK(tiny3Lite.gimbalPtzCtrl(0.0, 15.0, -30.0) == 0);
    GimbalAttitude att;
    CHECK(tiny3Lite.getGimbalAttitude(att) == 0);
    CHECK(att.pitchDeg == 15.0);
    CHECK(att.yawDeg == -30.0);
    // On Tiny 3 hardware, position moves must be followed by gimbalStop() to engage holding brake against gravity
    CHECK(tiny3Lite.gimbalStop() == 0);
    CHECK(tiny3Lite.stopCallCount() == 2);

    CHECK(tiny3Lite.setZoom(1.75) == 0);
    double zoom = 0.0;
    CHECK(tiny3Lite.getZoom(zoom) == 0);
    CHECK(zoom == 1.75);

    // FOV digital crop verification: Narrow=1.25x, Medium=1.15x, Wide=1.0x
    CHECK(tiny3Lite.setFov(2) == 0);
    CHECK(tiny3Lite.getZoom(zoom) == 0);
    CHECK(zoom == 1.25);
    CHECK(tiny3Lite.setFov(1) == 0);
    CHECK(tiny3Lite.getZoom(zoom) == 0);
    CHECK(zoom == 1.15);
    CHECK(tiny3Lite.setFov(0) == 0);
    CHECK(tiny3Lite.getZoom(zoom) == 0);
    CHECK(zoom == 1.00);

    // Custom FOV ratios configuration
    tiny3Lite.setFovZoomRatios(1.10, 1.35);
    CHECK(tiny3Lite.setFov(1) == 0);
    CHECK(tiny3Lite.getZoom(zoom) == 0);
    CHECK(zoom == 1.10);
    CHECK(tiny3Lite.setFov(2) == 0);
    CHECK(tiny3Lite.getZoom(zoom) == 0);
    CHECK(zoom == 1.35);

    // 3b. AI, Voice & Exposure verification
    CHECK(tiny3Lite.setTrackSpeed(1) == 0);
    CHECK(tiny3Lite.setVoiceControlState(0, 1) == 0);
    CHECK(tiny3Lite.setVoiceControlLanguage(1) == 0);
    CHECK(tiny3Lite.setExposureMode(2) == 0);
    CHECK(tiny3Lite.setExposureAbsolute(33, true) == 0);
    int shutter = 0; bool autoExp = false;
    CHECK(tiny3Lite.getExposureAbsolute(shutter, autoExp) == 0);
    CHECK(shutter == 33);
    CHECK(autoExp == true);
    CHECK(tiny3Lite.setFaceAe(true) == 0);

    // 3c. Anti-flicker, LED and Audio mode verification
    CHECK(tiny3Lite.setAntiFlicker(AntiFlickerMode::Freq50Hz) == 0);
    AntiFlickerMode flickMode = AntiFlickerMode::Off;
    CHECK(tiny3Lite.getAntiFlicker(flickMode) == 0);
    CHECK(flickMode == AntiFlickerMode::Freq50Hz);

    CHECK(tiny3Lite.setLedEnabled(false) == 0);
    bool ledOn = true;
    CHECK(tiny3Lite.getLedEnabled(ledOn) == 0);
    CHECK(ledOn == false);

    CHECK(tiny3Lite.setLedBrightness(3) == 0);
    int ledLvl = 0;
    CHECK(tiny3Lite.getLedBrightness(ledLvl) == 0);
    CHECK(ledLvl == 3);

    CHECK(tiny3Lite.setAudioMode(AudioMode::DirectionalFront) == 0);
    AudioMode aMode = AudioMode::Omnidirectional;
    CHECK(tiny3Lite.getAudioMode(aMode) == 0);
    CHECK(aMode == AudioMode::DirectionalFront);

    // 3d. Group Tracking verification
    CHECK(tiny3Lite.setAiMode(AiTrackingMode::Group) == 0);
    int checkAiMode = 0, checkAiSub = 0;
    CHECK(tiny3Lite.getAiMode(checkAiMode, checkAiSub) == 0);
    CHECK(checkAiMode == static_cast<int>(AiTrackingMode::Group));

    // 3e. Hardware Preset save, get, recall & delete verification
    CHECK(tiny3Lite.saveHardwarePreset(1, 12.0, -15.0, 1.5, QStringLiteral("Preset 2"), true, 2) == 0);
    std::array<CameraPreset, 3> readPresets{};
    CHECK(tiny3Lite.getHardwarePresets(readPresets) == 0);
    CHECK(readPresets[1].set == true);
    CHECK(readPresets[1].pitchDeg == 12.0);
    CHECK(readPresets[1].yawDeg == -15.0);
    CHECK(readPresets[1].zoomRatio == 1.5);
    CHECK(readPresets[1].aiTrack == true);
    CHECK(readPresets[1].framing == 2);
    CHECK(readPresets[1].name == QStringLiteral("Preset 2"));

    CHECK(tiny3Lite.recallHardwarePreset(1) == 0);
    CHECK(tiny3Lite.getGimbalAttitude(att) == 0);
    CHECK(att.pitchDeg == 12.0);
    CHECK(att.yawDeg == -15.0);
    CHECK(tiny3Lite.getZoom(zoom) == 0);
    CHECK(zoom == 1.5);
    int aiMode = 0, aiSubMode = 0;
    CHECK(tiny3Lite.getAiMode(aiMode, aiSubMode) == 0);
    CHECK(aiMode == static_cast<int>(AiTrackingMode::Human));
    CHECK(aiSubMode == 2);

    CHECK(tiny3Lite.deleteHardwarePreset(1) == 0);
    std::array<CameraPreset, 3> postDelPresets{};
    CHECK(tiny3Lite.getHardwarePresets(postDelPresets) == 0);
    CHECK(postDelPresets[1].set == false);

    // 4. Failure injection & error propagation
    tiny3Lite.setFailNext(true, -99);
    CHECK(tiny3Lite.wake() == -99);
    // Subsequent call succeeds (one-shot failure)
    CHECK(tiny3Lite.wake() == 0);

    // 5. Telemetry callback delivery
    bool telemetryReceived = false;
    DeviceTelemetry lastTelem;
    tiny3Lite.setStatusCallback([&](const DeviceTelemetry &t) {
        telemetryReceived = true;
        lastTelem = t;
    });

    DeviceTelemetry push;
    push.runState = RunStatus::Awake;
    push.rawAiMode = 2; // Human
    push.streamFps = 60;
    tiny3Lite.simulateStatusPush(push);

    CHECK(telemetryReceived == true);
    CHECK(lastTelem.runState == RunStatus::Awake);
    CHECK(lastTelem.rawAiMode == 2);
    CHECK(lastTelem.streamFps == 60);

    if (failures == 0) {
        std::printf("ALL MOCK CAMERA DEVICE TESTS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) FAILED\n", failures);
    return 1;
}
