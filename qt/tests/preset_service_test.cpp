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

    service.savePreset(0, 10.5, -20.0, 1.4, 1, QStringLiteral("Desk"), true, 2);
    CHECK(service.isSet(0));
    auto pA = service.getPreset(0);
    CHECK(pA.pitchDeg == 10.5);
    CHECK(pA.yawDeg == -20.0);
    CHECK(pA.zoomRatio == 1.4);
    CHECK(pA.fov == 1);
    CHECK(pA.aiTrack == true);
    CHECK(pA.framing == 2);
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
    CHECK(pA2.aiTrack == true);
    CHECK(pA2.framing == 2);

    // 2b. Sync from hardware presets into empty slots
    CHECK(!service2.isSet(1));
    std::array<CameraPreset, 3> hwPresets{};
    hwPresets[0].set = true;
    hwPresets[0].pitchDeg = 99.0;
    hwPresets[0].yawDeg = 88.0;
    hwPresets[0].aiTrack = false;
    hwPresets[0].framing = 0;
    hwPresets[1].set = true;
    hwPresets[1].pitchDeg = 5.0;
    hwPresets[1].yawDeg = -10.0;
    hwPresets[1].zoomRatio = 1.25;
    hwPresets[1].aiTrack = true;
    hwPresets[1].framing = 1;
    hwPresets[1].name = QStringLiteral("HW Preset 2");
    service2.syncFromHardware(hwPresets);
    CHECK(service2.isSet(1));
    auto p1Hw = service2.getPreset(1);
    CHECK(p1Hw.pitchDeg == 5.0);
    CHECK(p1Hw.yawDeg == -10.0);
    CHECK(p1Hw.zoomRatio == 1.25);
    CHECK(p1Hw.aiTrack == true);
    CHECK(p1Hw.framing == 1);
    CHECK(p1Hw.name == QStringLiteral("HW Preset 2"));

    // Existing slot 0 must not be clobbered by hardware sync
    auto p0Kept = service2.getPreset(0);
    CHECK(p0Kept.pitchDeg == 10.5);
    CHECK(p0Kept.yawDeg == -20.0);
    CHECK(p0Kept.aiTrack == true);
    CHECK(p0Kept.framing == 2);

    // 2c. Negative fov clamping on save
    service2.savePreset(2, 0.0, 0.0, 1.0, -1, QStringLiteral("InvalidFov"));
    CHECK(service2.getPreset(2).fov == 0);

    // 3. Rename and hasPresets
    CHECK(service.hasPresets());
    CHECK(!service.hasPresets(QStringLiteral("NonExistentCamera")));

    int renamedIdx = -1;
    QString renamedName;
    QObject::connect(&service, &PresetService::presetRenamed,
                     [&](int idx, const QString &name) {
        renamedIdx = idx;
        renamedName = name;
    });

    service.renamePreset(0, QStringLiteral("  Desk Renamed  "));
    CHECK(renamedIdx == 0);
    CHECK(renamedName == QStringLiteral("Desk Renamed"));
    auto pRenamed = service.getPreset(0);
    CHECK(pRenamed.name == QStringLiteral("Desk Renamed"));

    // Empty/whitespace-only rename falls back to default "Preset 1"
    service.renamePreset(0, QStringLiteral("   "));
    CHECK(renamedIdx == 0);
    CHECK(renamedName == QStringLiteral("Preset 1"));
    CHECK(service.getPreset(0).name == QStringLiteral("Preset 1"));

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
