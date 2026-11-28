#include "../src/viewmodel/PreviewViewModel.h"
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

    // Headless test with nullptr engine
    PreviewViewModel vm(nullptr);

    // 1. Initial defaults
    CHECK(vm.available() == false);
    CHECK(vm.active() == false);
    CHECK(vm.externalActive() == false);
    CHECK(vm.previewAutoStart() == true);
    CHECK(vm.previewResIndex() == 1);
    CHECK(vm.previewRes() == QStringLiteral("1080p60"));

    // 2. Resolution index mutation & persistence
    bool resChanged = false;
    QObject::connect(&vm, &PreviewViewModel::previewResIndexChanged, [&]() { resChanged = true; });
    vm.setPreviewResIndex(0); // 1080p30
    CHECK(vm.previewResIndex() == 0);
    CHECK(vm.previewRes() == QStringLiteral("1080p30"));
    CHECK(resChanged);

    // Out-of-bounds rejection
    vm.setPreviewResIndex(10);
    CHECK(vm.previewResIndex() == 0);

    // 3. Auto-start mutation & persistence
    bool autoStartChanged = false;
    QObject::connect(&vm, &PreviewViewModel::previewAutoStartChanged, [&]() { autoStartChanged = true; });
    vm.setPreviewAutoStart(false);
    CHECK(vm.previewAutoStart() == false);
    CHECK(autoStartChanged);

    // 4. Reload from disk to verify persistence
    PreviewViewModel vm2(nullptr);
    CHECK(vm2.previewResIndex() == 0);
    CHECK(vm2.previewAutoStart() == false);
    CHECK(vm2.previewRes() == QStringLiteral("1080p30"));

    // 5. Fallback stop is safe when not running
    vm.stopFallback();
    CHECK(vm.externalActive() == false);

    if (failures == 0) {
        std::printf("ALL PREVIEW VIEWMODEL TESTS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) FAILED\n", failures);
    return 1;
}
