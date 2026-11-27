#include "../src/service/StateReconciler.h"
#include "../src/domain/DeviceTypes.h"
#include <QCoreApplication>
#include <cstdio>
#include <cstdlib>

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

    auto simTime = std::chrono::steady_clock::time_point{1000s};
    auto mockClock = [&simTime]() { return simTime; };

    StateReconciler reconciler(mockClock);

    // 1. Initial state
    auto snap = reconciler.snapshot(ControlKey::Pan);
    CHECK(snap.status == IntentStatus::Idle);
    CHECK(snap.isSupported == true);

    // 2. Stage user intent (Optimistic state)
    uint64_t seq1 = reconciler.stageIntent(ControlKey::Pan, 45.0, 500ms, 3000ms);
    CHECK(seq1 == 1);
    snap = reconciler.snapshot(ControlKey::Pan);
    CHECK(snap.status == IntentStatus::Pending);
    CHECK(snap.displayValue.toDouble() == 45.0);

    // 3. Stale telemetry arriving from pre-command state (should be discarded)
    auto staleTime = simTime - 100ms;
    reconciler.onTelemetry(ControlKey::Pan, 0.0, staleTime);
    snap = reconciler.snapshot(ControlKey::Pan);
    CHECK(snap.status == IntentStatus::Pending);
    CHECK(snap.displayValue.toDouble() == 45.0); // Not clobbered by 0.0!

    // 4. Physical travel takes time: advance clock by 600ms (exceeds 500ms grace)
    simTime += 600ms;
    reconciler.onTick(simTime);
    snap = reconciler.snapshot(ControlKey::Pan);
    CHECK(snap.status == IntentStatus::Slow); // Physical motion in progress
    CHECK(snap.displayValue.toDouble() == 45.0);

    // 5. Motor completes move: telemetry converges
    simTime += 200ms;
    reconciler.onTelemetry(ControlKey::Pan, 45.0, simTime);
    snap = reconciler.snapshot(ControlKey::Pan);
    CHECK(snap.status == IntentStatus::Idle);
    CHECK(snap.confirmedValue.toDouble() == 45.0);

    // 6. Test intent superseding (rapid scrubbing / new targets)
    uint64_t seq2 = reconciler.stageIntent(ControlKey::Zoom, 1.5, 300ms, 2000ms);
    CHECK(seq2 == 2);
    uint64_t seq3 = reconciler.stageIntent(ControlKey::Zoom, 1.8, 300ms, 2000ms);
    CHECK(seq3 == 3);
    snap = reconciler.snapshot(ControlKey::Zoom);
    CHECK(snap.displayValue.toDouble() == 1.8);

    // 7. Test command failure rollback and self-healing capability downgrade
    bool capabilityDowngraded = false;
    QObject::connect(&reconciler, &StateReconciler::capabilityDowngraded,
                     [&capabilityDowngraded](ControlKey k, const QString &) {
                         if (k == ControlKey::HdrMode) capabilityDowngraded = true;
                     });

    uint64_t seqHdr = reconciler.stageIntent(ControlKey::HdrMode, true, 300ms, 1500ms);
    reconciler.onCommandCompleted(seqHdr, false, FailureKind::Unsupported, QStringLiteral("HDR unsupported"));
    snap = reconciler.snapshot(ControlKey::HdrMode);
    CHECK(snap.status == IntentStatus::RolledBack);
    CHECK(snap.isSupported == false);
    CHECK(capabilityDowngraded == true);

    // 8. Test out-of-band external trigger (e.g. lens tilted down into sleep)
    reconciler.onTelemetry(ControlKey::RunStatus, static_cast<int>(RunStatus::Asleep), simTime);
    snap = reconciler.snapshot(ControlKey::RunStatus);
    CHECK(snap.status == IntentStatus::Idle);
    CHECK(snap.confirmedValue.toInt() == static_cast<int>(RunStatus::Asleep));

    if (failures == 0) {
        std::printf("ALL STATE RECONCILER TESTS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) FAILED\n", failures);
    return 1;
}
