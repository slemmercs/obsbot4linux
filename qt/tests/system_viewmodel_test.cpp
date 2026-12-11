#include "../src/viewmodel/SystemViewModel.h"
#include "../src/service/EventBus.h"
#include <QCoreApplication>
#include <QTemporaryDir>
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

    QTemporaryDir tempDir;
    CHECK(tempDir.isValid());
    const QString configPath = tempDir.path() + QStringLiteral("/obsbot4linux.json");
    qputenv("OBSBOT4LINUX_CONFIG", configPath.toUtf8());

    SystemViewModel vm(nullptr);

    // 1. Initial defaults
    CHECK(vm.sleepOnExit() == false);
    CHECK(vm.autoSleepIndex() == 0);
    CHECK(vm.micSleepIndex() == 0);
    CHECK(vm.gestureLowTraffic() == false);
    CHECK(vm.ledEnabled() == true);
    CHECK(vm.ledBrightness() == 2);
    CHECK(vm.audioMode() == 0);
    CHECK(vm.autoSleepDevice() == -1);
    CHECK(vm.micSleepDevice() == -1);
    CHECK(vm.streamFps() == 0);
    CHECK(!vm.appVersion().isEmpty());
    CHECK(std::abs(vm.fovMedZoom() - 1.15) < 0.001);
    CHECK(std::abs(vm.fovNarrowZoom() - 1.25) < 0.001);

    // 2. Setting mutations & persistence
    bool sleepOnExitChanged = false;
    QObject::connect(&vm, &SystemViewModel::sleepOnExitChanged, [&]() { sleepOnExitChanged = true; });
    vm.setSleepOnExit(true);
    CHECK(vm.sleepOnExit() == true);
    CHECK(sleepOnExitChanged);

    bool autoSleepChanged = false;
    QObject::connect(&vm, &SystemViewModel::autoSleepIndexChanged, [&]() { autoSleepChanged = true; });
    vm.setAutoSleepIndex(3); // 5 min
    CHECK(vm.autoSleepIndex() == 3);
    CHECK(autoSleepChanged);

    // Out of bounds check
    vm.setAutoSleepIndex(10);
    CHECK(vm.autoSleepIndex() == 3);

    bool micSleepChanged = false;
    QObject::connect(&vm, &SystemViewModel::micSleepIndexChanged, [&]() { micSleepChanged = true; });
    vm.setMicSleepIndex(2); // On
    CHECK(vm.micSleepIndex() == 2);
    CHECK(micSleepChanged);

    // Out of bounds check
    vm.setMicSleepIndex(5);
    CHECK(vm.micSleepIndex() == 2);

    bool gestureTrafficChanged = false;
    QObject::connect(&vm, &SystemViewModel::gestureLowTrafficChanged, [&]() { gestureTrafficChanged = true; });
    vm.setGestureLowTraffic(true);
    CHECK(vm.gestureLowTraffic() == true);
    CHECK(gestureTrafficChanged);

    bool ledChanged = false;
    QObject::connect(&vm, &SystemViewModel::ledChanged, [&]() { ledChanged = true; });
    vm.setLedEnabled(false);
    CHECK(vm.ledEnabled() == false);
    CHECK(ledChanged);

    vm.setLedBrightness(4);
    CHECK(vm.ledBrightness() == 4);

    bool audioModeChanged = false;
    QObject::connect(&vm, &SystemViewModel::audioModeChanged, [&]() { audioModeChanged = true; });
    vm.setAudioMode(2);
    CHECK(vm.audioMode() == 2);
    CHECK(audioModeChanged);

    bool fovZoomsChanged = false;
    QObject::connect(&vm, &SystemViewModel::fovZoomsChanged, [&]() { fovZoomsChanged = true; });
    vm.setFovMedZoom(1.10);
    CHECK(std::abs(vm.fovMedZoom() - 1.10) < 0.001);
    CHECK(fovZoomsChanged);
    vm.setFovNarrowZoom(1.30);
    CHECK(std::abs(vm.fovNarrowZoom() - 1.30) < 0.001);

    // 2b. QML / Qt Meta-Object invokability regression tests
    CHECK(QMetaObject::invokeMethod(&vm, "setLedEnabled", Q_ARG(bool, false)));
    CHECK(vm.ledEnabled() == false);
    CHECK(QMetaObject::invokeMethod(&vm, "setLedBrightness", Q_ARG(int, 3)));
    CHECK(vm.ledBrightness() == 3);
    CHECK(QMetaObject::invokeMethod(&vm, "setAudioMode", Q_ARG(int, 1)));
    CHECK(vm.audioMode() == 1);
    CHECK(vm.setProperty("ledEnabled", true));
    CHECK(vm.ledEnabled() == true);
    CHECK(vm.setProperty("audioMode", 2));
    CHECK(vm.audioMode() == 2);

    // 3. Reload from disk to verify persistence
    SystemViewModel vm2(nullptr);
    CHECK(vm2.sleepOnExit() == true);
    CHECK(vm2.autoSleepIndex() == 3);
    CHECK(vm2.micSleepIndex() == 2);
    CHECK(vm2.gestureLowTraffic() == true);
    CHECK(vm2.ledEnabled() == true);
    CHECK(vm2.ledBrightness() == 3);
    CHECK(vm2.audioMode() == 2);
    CHECK(std::abs(vm2.fovMedZoom() - 1.10) < 0.001);
    CHECK(std::abs(vm2.fovNarrowZoom() - 1.30) < 0.001);

    // 4. Telemetry updates
    DeviceTelemetry telem;
    telem.runState = RunStatus::Awake;
    telem.autoSleepSeconds = 300;
    telem.micDuringSleep = 1;
    telem.streamFps = 30;

    vm.onTelemetryReceived(telem);
    CHECK(vm.autoSleepDevice() == 300);
    CHECK(vm.micSleepDevice() == 1);
    CHECK(vm.streamFps() == 30);

    // 5. Reset to defaults
    bool defaultsResetEmitted = false;
    QObject::connect(&vm, &SystemViewModel::defaultsReset, [&defaultsResetEmitted]() {
        defaultsResetEmitted = true;
    });
    vm.resetToDefaults();
    CHECK(defaultsResetEmitted == true);
    CHECK(vm.sleepOnExit() == false);
    CHECK(vm.autoSleepIndex() == 0);
    CHECK(vm.micSleepIndex() == 0);
    CHECK(vm.gestureLowTraffic() == false);
    CHECK(std::abs(vm.fovMedZoom() - 1.15) < 0.001);
    CHECK(std::abs(vm.fovNarrowZoom() - 1.25) < 0.001);

    if (failures == 0) {
        std::printf("ALL SYSTEM VIEWMODEL TESTS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) FAILED\n", failures);
    return 1;
}
