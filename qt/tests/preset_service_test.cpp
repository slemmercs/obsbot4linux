#include "../src/service/PresetService.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdio>

using namespace Obsbot;
using namespace std::chrono_literals;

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
    const QString storagePath = tempDir.path() + QStringLiteral("/test_presets.json");

    // 1. Isolation between two cameras
    PresetService service(storagePath);
    service.setDeviceKey(QStringLiteral("Tiny3_AAA111"));
    CHECK(!service.isSet(0));

    service.savePreset(0, 10.5, -20.0, 1.4, 1, QStringLiteral("Desk"));
    CHECK(service.isSet(0));
    auto pA = service.getPreset(0);
    CHECK(pA.pitchDeg == 10.5);
    CHECK(pA.yawDeg == -20.0);
    CHECK(pA.zoomRatio == 1.4);
    CHECK(pA.name == QStringLiteral("Desk"));

    // Switch to another camera
    service.setDeviceKey(QStringLiteral("Tiny2_BBB222"));
    CHECK(!service.isSet(0)); // Must be empty!
    service.savePreset(0, -5.0, 45.0, 2.0, 0, QStringLiteral("Whiteboard"));
    CHECK(service.isSet(0));

    // Switch back to camera A
    service.setDeviceKey(QStringLiteral("Tiny3_AAA111"));
    CHECK(service.isSet(0));
    pA = service.getPreset(0);
    CHECK(pA.pitchDeg == 10.5);
    CHECK(pA.yawDeg == -20.0);

    // 2. Persistence reload
    PresetService service2(storagePath);
    service2.setDeviceKey(QStringLiteral("Tiny3_AAA111"));
    CHECK(service2.isSet(0));
    auto pA2 = service2.getPreset(0);
    CHECK(pA2.pitchDeg == 10.5);
    CHECK(pA2.yawDeg == -20.0);

    // 3. Rename and hasPresets
    CHECK(service.hasPresets());
    CHECK(!service.hasPresets(QStringLiteral("NonExistentCamera")));
    service.renamePreset(0, QStringLiteral("Desk Renamed"));
    auto pRenamed = service.getPreset(0);
    CHECK(pRenamed.name == QStringLiteral("Desk Renamed"));

    // 4. Post-wake delay timing logic
    auto simTime = std::chrono::steady_clock::time_point{5000s};
    CHECK(service.remainingWakeDelayMs(simTime) == 0);

    service.noteWakeTime(simTime);
    CHECK(service.remainingWakeDelayMs(simTime) == 800);
    CHECK(service.remainingWakeDelayMs(simTime + 300ms) == 500);
    CHECK(service.remainingWakeDelayMs(simTime + 800ms) == 0);
    CHECK(service.remainingWakeDelayMs(simTime + 1200ms) == 0);

    if (failures == 0) {
        std::printf("ALL PRESET SERVICE TESTS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) FAILED\n", failures);
    return 1;
}
