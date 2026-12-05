#include "../src/viewmodel/ImageTuningViewModel.h"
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

    ImageTuningViewModel vm(nullptr, &reconciler, &caps);

    // 1. Initial capability checks on Tiny 3 Lite
    CHECK(vm.supportsImageTuning() == true);
    CHECK(vm.supportsWhiteBalance() == true);
    CHECK(vm.supportsExposure() == true);
    CHECK(vm.supportsFaceAe() == true);
    CHECK(vm.supportsHdr() == true);
    CHECK(vm.supportsAntiFlicker() == true);

    // 2. White balance property and slots
    bool wbChanged = false;
    QObject::connect(&vm, &ImageTuningViewModel::whiteBalanceChanged, [&]() { wbChanged = true; });

    vm.setWbMode(1);
    CHECK(wbChanged == true);
    CHECK(vm.wbMode() == 1);

    wbChanged = false;
    vm.setWbTemp(6200);
    CHECK(wbChanged == true);
    CHECK(vm.wbTemp() == 6200);

    // 3. HDR property and slot
    bool hdrChanged = false;
    QObject::connect(&vm, &ImageTuningViewModel::hdrChanged, [&]() { hdrChanged = true; });

    vm.setHdr(true);
    CHECK(hdrChanged == true);
    CHECK(vm.hdrOn() == true);

    // 4. Telemetry update
    DeviceTelemetry telem;
    telem.wbMode = 0;
    telem.wbTemp = 4800;
    telem.hdrActive = false;
    emit EventBus::instance().telemetryReceived(telem);
    app.processEvents();

    CHECK(vm.wbMode() == 0);
    CHECK(vm.wbTemp() == 4800);
    CHECK(vm.hdrOn() == false);

    // 5. QML / Qt Meta-Object invokability regression tests
    CHECK(QMetaObject::invokeMethod(&vm, "setWbMode", Q_ARG(int, 1)));
    CHECK(QMetaObject::invokeMethod(&vm, "setWbTemp", Q_ARG(int, 5500)));
    CHECK(QMetaObject::invokeMethod(&vm, "setAntiFlicker", Q_ARG(int, 2)));
    CHECK(QMetaObject::invokeMethod(&vm, "setHdr", Q_ARG(bool, true)));
    CHECK(QMetaObject::invokeMethod(&vm, "setBrightness", Q_ARG(int, 60)));
    CHECK(QMetaObject::invokeMethod(&vm, "setContrast", Q_ARG(int, 60)));
    CHECK(QMetaObject::invokeMethod(&vm, "setSaturation", Q_ARG(int, 60)));
    CHECK(QMetaObject::invokeMethod(&vm, "setSharpness", Q_ARG(int, 60)));
    CHECK(QMetaObject::invokeMethod(&vm, "setAutoExposure", Q_ARG(bool, false)));
    CHECK(QMetaObject::invokeMethod(&vm, "setExposureValue", Q_ARG(int, 20)));
    CHECK(QMetaObject::invokeMethod(&vm, "setFaceAe", Q_ARG(bool, true)));

    if (failures == 0) {
        std::printf("ALL IMAGE TUNING VIEWMODEL TESTS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) FAILED\n", failures);
    return 1;
}
