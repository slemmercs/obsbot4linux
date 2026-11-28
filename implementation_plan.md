# Implementation Plan — Phase 4: PreviewViewModel, SystemViewModel & Shell Modernization

## [Overview]
Complete the Hexagonal MVVM architectural migration by decoupling embedded/external video preview into `PreviewViewModel`, extracting power management and app lifecycle settings into a dedicated `SystemViewModel`, and migrating the remaining QML views (`Viewfinder.qml`, `SettingsPage.qml`, `LogPage.qml`, `StatusPill.qml`, `NavRail.qml`, `Main.qml`).

This achieves full MVVM purity: `CameraController` becomes a thin facade and application shell coordinator with no direct domain logic or device I/O. All ViewModels communicate via ports/adapters and domain services, facilitating future headless, CLI, or multi-window camera control without touching UI controllers. Zero regressions will be verified against Docker unit tests and real hardware self-tests.

---

## [Types]

### 1. Existing Normalized Contracts
Phase 4 leverages already established domain contracts:
- `Obsbot::DeviceTelemetry` (`qt/src/domain/DeviceTypes.h`): `runState`, `streamFps`, `micDuringSleep`, `autoSleepSeconds`, `zoomRatio`.
- `Obsbot::ConnectionState` (`qt/src/domain/DeviceTypes.h`): `Disconnected`, `Discovering`, `Connected`.
- `Obsbot::RunStatus` (`qt/src/domain/DeviceTypes.h`): `Unknown`, `Awake`, `Asleep`.
- `AppSettings` (`qt/src/Settings.h`): `previewResIndex`, `previewAutoStart`, `sleepOnExit`, `autoSleepIdx`, `micSleepIdx`, `gestureLowTraffic`.

No additional domain-level structs are needed.

---

## [Files]

### New Files
1. `qt/src/viewmodel/SystemViewModel.h`
   - Defines `SystemViewModel` for power states, auto-sleep, sleep-mic, sleep-on-exit, gesture traffic mode, clipboard utility, and application metadata.
2. `qt/src/viewmodel/SystemViewModel.cpp`
   - Implements power command dispatching to `CameraWorker`, persistence synchronization via `AppSettings`, and telemetry listener.
3. `qt/tests/system_viewmodel_test.cpp`
   - Unit tests covering `SystemViewModel` setting transitions, auto-sleep/mic-sleep synchronization, and clipboard operations.

### Modified Files
1. `qt/src/viewmodel/PreviewViewModel.h` & `qt/src/viewmodel/PreviewViewModel.cpp`
   - Expand `PreviewViewModel` to handle both embedded `PreviewEngine` (via `QVideoSink*`) and external `ffplay` fallback (`QProcess`).
   - Add properties: `videoSink`, `externalActive`, `previewRes`, `previewAutoStart`, `unavailableReason`.
   - Add slots: `launchFallback()`, `stopFallback()`, `setPreviewAutoStart(bool)`.
2. `qt/CMakeLists.txt`
   - Register `SystemViewModel.h` and `SystemViewModel.cpp` into `obsbot4linux` target.
   - Register `system_viewmodel_test` executable target in `BUILD_TESTS`.
3. `qt/qml/Viewfinder.qml`
   - Replace legacy `preview.*` and `cam.*` references with `cam.previewVM`, `cam.connectionVM`, and `cam.ptzVM`.
4. `qt/qml/SettingsPage.qml`
   - Replace remaining `cam.*` settings with `cam.systemVM` (`sleepOnExit`, `autoSleepIndex`, `autoSleepDevice`, `micSleepIndex`, `micSleepDevice`) and `cam.previewVM` (`previewAutoStart`).
5. `qt/qml/LogPage.qml`
   - Replace legacy status readouts with `cam.connectionVM`, `cam.ptzVM`, `cam.trackingVM`, and `cam.systemVM.copyToClipboard()`.
6. `qt/qml/StatusPill.qml`
   - Bind `cam.connectionVM.connectionState` directly instead of legacy `cam.connState`.
7. `qt/qml/NavRail.qml`
   - Bind to `cam.connectionVM.connected`, `cam.connectionVM.discovering`, and `cam.systemVM.appVersion`.
8. `qt/qml/Main.qml`
   - Replace `cam.gimbalStop()` with `cam.ptzVM.stop()`.
9. `qt/src/CameraController.h` & `qt/src/CameraController.cpp`
   - Instantiate and expose `m_systemVM` (`systemVM()`) and update `m_previewVM` (`previewVM()`).
   - Retain facade forwarders for backwards compatibility during migration.

---

## [Functions]

### New Functions in `SystemViewModel`:
- `int autoSleepIndex() const`, `void setAutoSleepIndex(int idx)`: Configures auto-sleep idle threshold.
- `int micSleepIndex() const`, `void setMicSleepIndex(int idx)`: Configures microphone mute policy during sleep.
- `int autoSleepDevice() const`: Readback reported by camera status push.
- `int micSleepDevice() const`: Readback reported by camera status push.
- `bool sleepOnExit() const`, `void setSleepOnExit(bool on)`: Persisted setting whether to sleep camera on application quit.
- `bool gestureLowTraffic() const`, `void setGestureLowTraffic(bool on)`: Reduces status polling when gesture is active.
- `void copyToClipboard(const QString &text)`: Copies formatted text to system clipboard.
- `QString appVersion() const`: Returns current application semver.
- `void wake()`, `void sleep()`: Dispatches wake/sleep commands to worker.

### Modified Functions in `PreviewViewModel`:
- `QVideoSink *videoSink() const`, `void setVideoSink(QVideoSink *sink)`: Routes QML `VideoOutput` sink to `PreviewEngine`.
- `void launchFallback()`, `void stopFallback()`: Manages external `ffplay` subprocess.
- `QString previewRes() const`: Formatted resolution string (e.g. "1080p30").
- `bool previewAutoStart() const`, `void setPreviewAutoStart(bool on)`: Manages auto-start policy.

---

## [Classes]

### New Classes:
- `Obsbot::SystemViewModel` (`qt/src/viewmodel/SystemViewModel.h`):
  - Inherits `QObject`.
  - Manages power commands, sleep policies, hardware telemetry readback, and app-level settings.

### Modified Classes:
- `Obsbot::PreviewViewModel` (`qt/src/viewmodel/PreviewViewModel.h`):
  - Full wrapper managing embedded V4L2 preview and external ffplay fallback.
- `CameraController` (`qt/src/CameraController.h`):
  - Exposes `systemVM()` and `previewVM()`.
  - Deprecates internal state ownership; delegates all remaining operations to child ViewModels.

---

## [Dependencies]
No new external dependencies. Standard Qt 6 modules (`QtCore`, `QtGui`, `QtQuick`, `QtMultimedia`) and existing HAL/Domain models are used.

---

## [Testing]

1. **Unit Testing (`ctest`)**:
   - Create `qt/tests/system_viewmodel_test.cpp` to verify `SystemViewModel` power states, sleep timing index calculations, and setting updates.
   - Run existing tests: `settings_roundtrip`, `state_reconciler`, `mock_camera_device`, `preset_service`.
2. **Container Build & Packaging**:
   - Run `./build-in-docker.sh` ensuring clean compilation and AppImage packaging in isolated environment.
3. **Live Hardware Verification**:
   - Run `./dist/OBSBOT4Linux-x86_64.AppImage --self-test` on the connected OBSBOT Tiny 3 Lite to ensure video device discovery, UVC connection, and clean teardown.

---

## [Implementation Order]

1. **Create `SystemViewModel`**:
   - Implement `SystemViewModel.h` and `SystemViewModel.cpp`.
   - Register in `qt/CMakeLists.txt`.
   - Create and run `system_viewmodel_test.cpp`.
2. **Expand `PreviewViewModel`**:
   - Implement `videoSink` pass-through, resolution management, auto-start, and external `ffplay` lifecycle inside `PreviewViewModel`.
3. **Wire ViewModels into `CameraController` and `main.cpp`**:
   - Instantiate `SystemViewModel` in `CameraController`.
   - Provide `cam.systemVM` and `cam.previewVM` to QML.
4. **Migrate Remaining QML Pages**:
   - `Viewfinder.qml` -> `cam.previewVM`, `cam.connectionVM`, `cam.ptzVM`.
   - `SettingsPage.qml` -> `cam.systemVM`, `cam.previewVM`.
   - `LogPage.qml` -> `cam.connectionVM`, `cam.systemVM`.
   - `StatusPill.qml` -> `cam.connectionVM`.
   - `NavRail.qml` -> `cam.connectionVM`, `cam.systemVM`.
   - `Main.qml` -> `cam.ptzVM`.
5. **Thin `CameraController`**:
   - Prune residual logic and forward remaining methods to `SystemViewModel` and `PreviewViewModel`.
6. **Full Validation**:
   - Run all 5 unit test suites in Docker.
   - Build AppImage and run live `--self-test` on the OBSBOT Tiny 3 Lite.
