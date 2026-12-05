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
    caps.setDeviceProfile(DeviceProfileRegistry::tiny3Profile());
    StateReconciler reconciler;

    TrackingViewModel vm(nullptr, &reconciler, &caps);

    // 1. Initial defaults
    CHECK(vm.aiMode() == 0);
    CHECK(vm.aiPending() == false);
    CHECK(vm.faceFocus() == true);
    CHECK(vm.framingIndex() == 1);

    // 2. Capability checks
    CHECK(vm.supportsAiTracking() == true);
    CHECK(vm.supportsGroupTracking() == true);
    CHECK(vm.supportsSpeechMode() == true);
    CHECK(vm.supportsGesture() == true);
    CHECK(vm.groupTracking() == false);
    CHECK(vm.speechMode() == false);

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
    CHECK(vm.lowTraffic() == true);

    vm.setGestureControl(true);
    CHECK(gestureChanged == true);
    CHECK(vm.gestureControl() == true);

    gestureChanged = false;
    vm.setLowTraffic(false);
    CHECK(gestureChanged == true);
    CHECK(vm.lowTraffic() == false);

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

    if (failures == 0) {
        std::printf("ALL TRACKING VIEWMODEL TESTS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) FAILED\n", failures);
    return 1;
}

