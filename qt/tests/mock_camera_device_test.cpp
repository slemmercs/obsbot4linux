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

    CHECK(tiny3Lite.setZoom(1.75) == 0);
    double zoom = 0.0;
    CHECK(tiny3Lite.getZoom(zoom) == 0);
    CHECK(zoom == 1.75);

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
