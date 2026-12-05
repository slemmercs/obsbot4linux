#include "../src/viewmodel/TrackingViewModel.h"
#include "../src/service/EventBus.h"
#include "../src/service/StateReconciler.h"
#include "../src/service/CapabilityService.h"
#include "../src/domain/DeviceProfileRegistry.h"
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

    CapabilityService caps;
    caps.setDeviceProfile(DeviceProfileRegistry::tiny3LiteProfile());
    StateReconciler reconciler;

    TrackingViewModel vm(nullptr, &reconciler, &caps);

    // 1. Initial defaults
    CHECK(vm.aiMode() == 0);
    CHECK(vm.aiPending() == false);
    CHECK(vm.faceFocus() == true);
    CHECK(vm.framingIndex() == 1);

    // 2. Capability checks
    CHECK(vm.supportsAiTracking() == true);
    CHECK(vm.supportsGroupTracking() == false);
    CHECK(vm.supportsGesture() == true);
    CHECK(vm.groupTracking() == false);

    // 3. Stage intent through reconciler
    bool aiModeChanged = false;
    bool aiPendingChanged = false;
    QObject::connect(&vm, &TrackingViewModel::aiModeChanged, [&]() { aiModeChanged = true; });
    QObject::connect(&vm, &TrackingViewModel::aiPendingChanged, [&]() { aiPendingChanged = true; });

    vm.setAiMode(1);
    CHECK(aiModeChanged);
    CHECK(aiPendingChanged);
    CHECK(vm.aiMode() == 1);
    CHECK(vm.aiPending() == true);

    // 4. Telemetry convergence
    DeviceTelemetry telem;
    telem.rawAiMode = 1;
    telem.faceAutofocus = true;

    emit EventBus::instance().telemetryReceived(telem);
    app.processEvents();

    CHECK(vm.aiPending() == false);
    CHECK(vm.aiMode() == 1);
    CHECK(vm.faceFocus() == true);

    // 5. Test rollback on rejection
    aiModeChanged = false;
    vm.setAiMode(0);
    CHECK(vm.aiPending() == true);
    CHECK(vm.aiMode() == 0);

    // Simulate rejection command execution
    CommandResultEvent cmdEvt;
    cmdEvt.action = QStringLiteral("ai mode");
    cmdEvt.success = false;
    cmdEvt.message = QStringLiteral("device rejected");
    emit EventBus::instance().commandExecuted(cmdEvt);
    app.processEvents();

    // After command failure, reconciler rolls back to previous confirmed value (1)
    CHECK(vm.aiMode() == 1);
    CHECK(vm.aiPending() == false);

    // 6. Test gesture control and low traffic
    bool gestureChanged = false;
    QObject::connect(&vm, &TrackingViewModel::gestureControlChanged, [&]() { gestureChanged = true; });
    CHECK(vm.gestureControl() == false);
    CHECK(vm.lowTraffic() == false);

    vm.setGestureControl(true);
    CHECK(gestureChanged == true);
    CHECK(vm.gestureControl() == true);

    gestureChanged = false;
    vm.setLowTraffic(true);
    CHECK(gestureChanged == true);
    CHECK(vm.lowTraffic() == true);

    // 6b. Test granular gesture controls and zoom factor
    bool gestureConfigChanged = false;
    QObject::connect(&vm, &TrackingViewModel::gestureConfigChanged, [&]() { gestureConfigChanged = true; });
    CHECK(vm.gestureTarget() == true);
    CHECK(vm.gestureZoom() == true);
    CHECK(vm.gestureDynamicZoom() == false);
    CHECK(vm.gestureZoomFactor() == 2.0);

    vm.setGestureTarget(false);
    CHECK(gestureConfigChanged == true);
    CHECK(vm.gestureTarget() == false);

    gestureConfigChanged = false;
    vm.setGestureZoom(false);
    CHECK(gestureConfigChanged == true);
    CHECK(vm.gestureZoom() == false);

    gestureConfigChanged = false;
    vm.setGestureDynamicZoom(true);
    CHECK(gestureConfigChanged == true);
    CHECK(vm.gestureDynamicZoom() == true);

    gestureConfigChanged = false;
    vm.setGestureZoomFactor(1.8);
    CHECK(gestureConfigChanged == true);
    CHECK(std::abs(vm.gestureZoomFactor() - 1.8) < 0.01);

    // 7. Test gesture quiet test
    bool testChanged = false;
    QObject::connect(&vm, &TrackingViewModel::gestureTestChanged, [&]() { testChanged = true; });
    CHECK(vm.gestureTestActive() == false);
    CHECK(vm.gestureTestRemaining() == 0);

    vm.gestureQuietTest();
    CHECK(testChanged == true);
    CHECK(vm.gestureTestActive() == true);
    CHECK(vm.gestureTestRemaining() == 60);

    // Disconnect event cancels quiet test
    emit EventBus::instance().connectionStateChanged(ConnectionState::Disconnected, {});
    app.processEvents();
    CHECK(vm.gestureTestActive() == false);
    CHECK(vm.gestureTestRemaining() == 0);

    // 8. Voice control bitmask & commands test
    bool voiceChanged = false;
    QObject::connect(&vm, &TrackingViewModel::voiceControlChanged, [&]() { voiceChanged = true; });

    // Status packet with bit 2 (Zoom In) and bit 3 (Zoom Out) set
    telem.voiceCtrlMask = (1 << 2) | (1 << 3);
    emit EventBus::instance().telemetryReceived(telem);
    app.processEvents();

    CHECK(voiceChanged == true);
    CHECK(vm.voiceZoomIn() == true);
    CHECK(vm.voiceZoomOut() == true);
    CHECK(vm.voiceTrack() == false);
    CHECK(vm.voiceUnlock() == false);
    CHECK(vm.voiceHiTiny() == false);

    // Toggle voice Zoom In off
    voiceChanged = false;
    vm.setVoiceZoomIn(false);
    CHECK(voiceChanged == true);
    CHECK(vm.voiceZoomIn() == false);
    CHECK(vm.voiceZoomOut() == true);

    // 9. QML / Qt Meta-Object invokability regression tests
    CHECK(QMetaObject::invokeMethod(&vm, "setAiMode", Q_ARG(int, 2)));
    CHECK(QMetaObject::invokeMethod(&vm, "setAiTracking", Q_ARG(bool, false)));
    CHECK(QMetaObject::invokeMethod(&vm, "setGroupTracking", Q_ARG(bool, true)));
    CHECK(QMetaObject::invokeMethod(&vm, "setFramingIndex", Q_ARG(int, 2)));
    CHECK(QMetaObject::invokeMethod(&vm, "setTrackSpeed", Q_ARG(int, 2)));
    CHECK(QMetaObject::invokeMethod(&vm, "setFaceFocus", Q_ARG(bool, false)));
    CHECK(QMetaObject::invokeMethod(&vm, "setGestureControl", Q_ARG(bool, false)));
    CHECK(QMetaObject::invokeMethod(&vm, "setGestureTarget", Q_ARG(bool, true)));
    CHECK(QMetaObject::invokeMethod(&vm, "setGestureZoom", Q_ARG(bool, true)));
    CHECK(QMetaObject::invokeMethod(&vm, "setGestureDynamicZoom", Q_ARG(bool, false)));
    CHECK(QMetaObject::invokeMethod(&vm, "setGestureZoomFactor", Q_ARG(double, 1.5)));
    CHECK(QMetaObject::invokeMethod(&vm, "setVoiceZoomIn", Q_ARG(bool, true)));
    CHECK(QMetaObject::invokeMethod(&vm, "setVoiceZoomOut", Q_ARG(bool, true)));
    CHECK(vm.setProperty("aiTracking", true));
    CHECK(vm.setProperty("groupTracking", false));

    if (failures == 0) {
        std::printf("ALL TRACKING VIEWMODEL TESTS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) FAILED\n", failures);
    return 1;
}

