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


---

## [Phase 5: Capability Gating, Gimbal Hold-To-Move & Preset Migration Fixes]
- **Capability Gating on Tiny 3 Lite:** Connected `CapabilityService` directly to `EventBus::connectionStateChanged` and added `profileChanged` notification. Updated `ImageTuningViewModel`, `TrackingViewModel`, and `PtzViewModel` to notify `capabilitiesChanged` on device profile changes. Resolved disabled controls (Exposure, White Balance, AI Track, Face autofocus, etc.).
- **Gimbal Hold-to-Move:** Added auto-repeat timers (`repeatDelayTimer: 280ms`, `repeatTimer: 90ms`) to `ArrowBtn` in `PtzPad.qml` with dead-man safety and pointer cancellation (`onCanceled`, `onPressedChanged`, and `onEnabledChanged` all call `stopAutoRepeat() -> cam.ptzVM.stop()`).
- **Preset Migration & Hardware Storage:** In `PresetService.cpp`, implemented automatic migration of legacy presets from `obsbot4linux.json` into `presets.json` scoped to the connected device storage key. Wired `ObsbotSdkBridge::saveHardwarePreset` and `recallHardwarePreset` using `aiAddGimbalPresetR` and `aiTrgGimbalPresetR` for on-device persistence.
- **Verification:** All 7 unit test suites pass (100%), and `./dist/OBSBOT4Linux-x86_64.AppImage --self-test` verified discovery, preset migration, and scheduled startup preset execution against physical hardware.

## [Phase 6: Gesture Control Diagnostics, Tiny 3 Lite Compatibility & 60s Quiet Test UX]
- **Low Traffic Mode Diagnosis:** Confirmed that periodic USB control endpoint polling (2–3s) causes bus traffic saturation on OBSBOT MCU pipelines, suppressing internal DSP/NPU gesture recognition. Low traffic mode duty-cycles status queries (~15s) while keeping video streaming and interactive user actions instant.
- **Tiny 3 Lite Gesture Compatibility:** Discovered via `sdk-probe` that:
  1. `aiSetGestureParaR(Device::DevGestureParaTypeGesture, on)` and `aiSetGestureParaR(Device::DevGestureParaTypeTargetSelection, on)` directly update `gesture_target` in camera NPU status (`AiStatus`).
  2. Legacy `cameraSetGestureControlU` on Tiny 3 Lite was overriding gesture parameters to Meet2/Tiny2Lite auto-frame mode and toggling audio noise reduction (`auto_frame_mode = 0`); guarded it so it is never called on Tiny 3 / Tiny 3 Lite.
  3. AI Tracking mode switch on Tiny 3 / Tiny 3 Lite requires `aiSetWorkModeR(Device::AiMainModeTypeTrack, subMode)` rather than legacy `cameraSetAiModeU`. When AI work mode was inactive (`AiMainModeTypeNormal`), the camera's internal vision pipeline disregarded palm lock gestures.
  4. Updated `ObsbotSdkBridge::setAiMode`, `setFramingTarget`, and `setGestureControl` to correctly use `aiSetWorkModeR` and `aiSetGestureParaR` for Tiny 3 / Tiny 3 Lite models.
- **Gesture Settings Sync:** Connected `TrackingViewModel` to `CameraController` to initialize and persist `gesture` and `gestureLowTraffic` states, synchronizing across `SystemViewModel` and `AppSettings`. Automatically sends `cmdSetGesture` on camera connection if gesture control is saved as enabled.
- **60s Gesture Quiet Test UX:** Added `gestureTestActive` and `gestureTestRemaining` countdown state to `TrackingViewModel` and updated `TrackingPage.qml` with dynamic button status (`"Testing gestures (58s remaining)…"`), auto-disable during test, and instructional guidance (optimal distance 1.0–2.0 m, open palm beside face).


## [Testing]

1. **Unit Testing (`ctest`)**:
   - Create `qt/tests/system_viewmodel_test.cpp` to verify `SystemViewModel` power states, sleep timing index calculations, and setting updates.
   - Run existing tests: `settings_roundtrip`, `state_reconciler`, `mock_camera_device`, `preset_service`.
2. **Container Build & Packaging**:
   - Run `./build-in-docker.sh` ensuring clean compilation and AppImage packaging in isolated environment.
3. **Live Hardware Verification**:
   - Run `./dist/OBSBOT4Linux-x86_64.AppImage --self-test` on the connected OBSBOT Tiny 3 Lite to ensure video device discovery, UVC connection, and clean teardown.

---

## [Phase 7: AI Framing Target Stability & Head Centering (Tiny 3 / Tiny 3 Lite)]
- **Root Cause 1 (Close-up centering on chest):** Close-up mode set `DevControlParaTypeOffsetY` to `-0.15f`. In OBSBOT composition coordinates, negative Y shifts the composition target downwards, causing the camera to tilt down and center the user's chest while cutting off the top of the head. Setting `offsetY = 0.0f` restores neutral face and head centering.
- **Root Cause 2 (Full body tracking disengaging while seated):** Option 0 was mapped to `AiTrackSubModeTypeHumanFullBody` (enum 1), which strictly requires full-body detection (head to toes). When sitting at a desk, lower extremities are occluded by the desk/chair, causing target loss and tracking cutoff. Remapped option 0 to `AiTrackSubModeTypeHumanNormal` (enum 0), which provides stable wide tracking without dropping when seated.
- **Protocol Conflict Elimination & Deduplication:** Removed redundant legacy Tiny 2 UVC command `cameraSetAiModeU` during Tiny 3 tracking activation (relying purely on `aiSetWorkModeR`), and deduplicated `setFramingTarget` to forward directly into `setAiMode`.

---

## [Testing Status]
- **All 7/7 test suites passing 100% in Docker CTest**:
  1. `settings_roundtrip` (PASS)
  2. `state_reconciler` (PASS)
  3. `mock_camera_device` (PASS)
  4. `preset_service` (PASS)
  5. `system_viewmodel` (PASS)
  6. `preview_viewmodel` (PASS)
  7. `tracking_viewmodel` (PASS)

- **Live Hardware Self-Test Verification**:
  - Ran `./dist/OBSBOT4Linux-x86_64.AppImage --self-test` on host with connected OBSBOT Tiny 3 Lite.
  - Device identified: `product=Tiny3Lite SN=RMOWUHI2033OPC fw=6.5.12.1 enum=19`.
  - Clean discovery, telemetry handshake, and graceful teardown confirmed.
- **Standalone AppImage Packaging**:
  - Successfully built via `./build-in-docker.sh` (`dist/OBSBOT4Linux-x86_64.AppImage` and `dist/test/OBSBOT4Linux-test.AppImage`).

---

## Status: Phases 4, 5, 6 & 7 Completed Successfully!
- `SystemViewModel` and `PreviewViewModel` fully operational.
- All remaining QML views migrated (`Viewfinder.qml`, `SettingsPage.qml`, `LogPage.qml`, `StatusPill.qml`, `NavRail.qml`, `Main.qml`).
- AI Tracking framing submodes and head-centering offsets normalized for Tiny 3 / Tiny 3 Lite.

