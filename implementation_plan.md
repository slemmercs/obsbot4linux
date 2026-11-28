# Implementation Plan

## [Overview]
Refactor the OBSBOT Linux control application from monolithic controllers into a generalistic, multi-model Event-Driven Layered Hexagonal (Ports & Adapters) Architecture paired with MVVM on the Qt 6/QML presentation layer.

The architecture is entirely capability-driven: physical and virtual cameras are represented through normalized domain contracts (`ICameraDevice`, `DeviceProfile`, `CapabilityMap`) that support the full spectrum of OBSBOT hardware (Tiny 3, Tiny 3 Lite, Tiny 2/2 Lite, Meet, Tail series, and future models) without conditional branching in presentation logic.

The system features a robust, timestamped `StateReconciler` that eliminates optimistic UI vs. slow physical motion race conditions, handles out-of-band external triggers (lens tilt-to-sleep, remote controls, gestures), coalesces rapid user input, distinguishes transient state rejections from permanent unsupported calls with self-healing runtime capability downgrading, and namespaces presets by `model + serial`. 100% automated CI testability is achieved via `MockCameraDevice` and deterministic time injection.

---

## [Types]

### 1. Capability & Device Profile Contracts (`qt/src/domain/DeviceProfile.h`)
```cpp
namespace Obsbot {

enum class ProductFamily {
    Unknown = 0,
    TinySeries,
    MeetSeries,
    TailSeries
};

enum class ControlKey {
    Pan,
    Tilt,
    Zoom,
    FieldOfView,
    RunStatus,
    AiTrackingMode,
    TrackingFraming,
    TrackingSpeed,
    TrackingZone,
    FaceAutofocus,
    GestureControl,
    VoiceControl,
    Brightness,
    Contrast,
    Saturation,
    Sharpness,
    WhiteBalanceMode,
    WhiteBalanceTemp,
    ExposureMode,
    ExposureCompensation,
    HdrMode,
    AutoSleepTimer,
    MicDuringSleep,
    PresetRecall
};

struct NumericRange {
    double min = 0.0;
    double max = 0.0;
    double step = 1.0;
    double defaultValue = 0.0;
};

struct DeviceProfile {
    ProductFamily family = ProductFamily::Unknown;
    QString modelName;
    int rawEnumId = -1;
    
    // Core physical capabilities
    bool supportsGimbal = false;       // False for Meet series (fixed mount)
    bool supportsPanTilt = false;
    bool supportsZoom = true;
    bool supportsFov = true;
    
    // AI capabilities
    bool supportsAiTracking = false;
    bool supportsFramingTargets = false;
    bool supportsFaceAutofocus = false;
    bool supportsGestureControl = false;
    bool supportsVoiceControl = false;
    
    // Image & Exposure capabilities
    bool supportsImageTuning = true;
    bool supportsWhiteBalance = true;
    bool supportsManualWbTemp = true;
    bool supportsExposureCompensation = false;
    bool supportsHdr = false;
    
    // Power & Audio
    bool supportsSleepState = true;
    bool supportsAutoSleep = true;
    bool supportsMicDuringSleep = true;
    
    // Physical travel and optical ranges
    NumericRange panRangeDeg{-130.0, 130.0, 1.0, 0.0};
    NumericRange tiltRangeDeg{-60.0, 32.0, 1.0, 0.0};
    NumericRange zoomRange{1.0, 2.0, 0.1, 1.0};
    NumericRange wbTempRange{2800.0, 7500.0, 50.0, 5000.0};
    int maxHardwarePresets = 3;
};

// Dynamic runtime capability map with self-healing downgrading
using CapabilityMap = QMap<ControlKey, bool>;

} // namespace Obsbot
```

### 2. State Reconciliation & Intent Lifecycle (`qt/src/domain/ReconciliationTypes.h`)
```cpp
namespace Obsbot {

enum class IntentStatus {
    Idle,       // Confirmed state matches camera
    Pending,    // Dispatched, waiting for initial ACK / grace window
    Slow,       // In-flight physical move or convergence (gimbal motion, preset travel)
    RolledBack  // Command rejected, state reverted to last confirmed
};

enum class FailureKind {
    None,
    Unsupported,    // Permanent SDK/firmware rejection; triggers capability downgrade
    StateRejected,  // Transient rejection (e.g. command issued while camera is asleep)
    TimedOut,       // Hard deadline exceeded without convergence
    TransportError  // USB/SDK communication drop
};

using ControlValue = QVariant;

struct PendingIntent {
    uint64_t seq = 0;
    ControlKey key = ControlKey::RunStatus;
    ControlValue desiredValue;
    ControlValue confirmedValue;
    std::chrono::steady_clock::time_point issuedAt;
    std::chrono::steady_clock::time_point graceDeadline; // Transition from Pending -> Slow
    std::chrono::steady_clock::time_point hardDeadline;  // Hard timeout rollback
    IntentStatus status = IntentStatus::Idle;
    FailureKind failureKind = FailureKind::None;
    QString failureReason;
};

struct ReconcileSnapshot {
    ControlKey key;
    ControlValue displayValue;
    ControlValue confirmedValue;
    IntentStatus status = IntentStatus::Idle;
    bool isSupported = true;
    FailureKind lastFailure = FailureKind::None;
    QString lastErrorMsg;
};

} // namespace Obsbot
```

### 3. Normalized Domain Telemetry (`qt/src/domain/DeviceTypes.h`)
```cpp
namespace Obsbot {

enum class ConnectionState {
    Disconnected = 0,
    Discovering = 1,
    Connected = 2
};

enum class RunStatus {
    Unknown = 0,
    Awake = 1,
    Asleep = 2
};

struct DeviceIdentity {
    QString modelName;
    QString serialNumber;
    QString firmwareVersion;
    QString connectionMode; // "UVC", "Network"
    int rawEnumId = -1;
    
    QString storageKey() const {
        return QStringLiteral("%1_%2").arg(modelName, serialNumber);
    }
};

struct DeviceTelemetry {
    RunStatus runState = RunStatus::Unknown;
    int rawAiMode = 0;
    int rawAiSubMode = 0;
    double panDeg = 0.0;
    double tiltDeg = 0.0;
    double zoomRatio = 1.0;
    bool zoomValid = false;
    bool faceAutofocus = false;
    bool hdrActive = false;
    bool hdrSupported = false;
    int streamFps = 0;
    int micDuringSleep = -1;
    int autoSleepSeconds = -1;
    std::chrono::steady_clock::time_point timestamp;
};

} // namespace Obsbot
```

---

## [Files]

### New Files
1. `qt/src/domain/DeviceProfile.h`
2. `qt/src/domain/ReconciliationTypes.h`
3. `qt/src/domain/DeviceTypes.h`
4. `qt/src/domain/DeviceProfileRegistry.h` & `qt/src/domain/DeviceProfileRegistry.cpp`
5. `qt/src/hal/ICameraDevice.h`
6. `qt/src/hal/ObsbotSdkBridge.h` & `qt/src/hal/ObsbotSdkBridge.cpp`
7. `qt/src/hal/MockCameraDevice.h` & `qt/src/hal/MockCameraDevice.cpp`
8. `qt/src/hal/V4l2DeviceResolver.h` & `qt/src/hal/V4l2DeviceResolver.cpp`
9. `qt/src/service/EventBus.h` & `qt/src/service/EventBus.cpp`
10. `qt/src/service/StateReconciler.h` & `qt/src/service/StateReconciler.cpp`
11. `qt/src/service/PresetService.h` & `qt/src/service/PresetService.cpp`
12. `qt/src/service/CapabilityService.h` & `qt/src/service/CapabilityService.cpp`
13. `qt/src/viewmodel/ConnectionViewModel.h` & `qt/src/viewmodel/ConnectionViewModel.cpp`
14. `qt/src/viewmodel/PtzViewModel.h` & `qt/src/viewmodel/PtzViewModel.cpp`
15. `qt/src/viewmodel/TrackingViewModel.h` & `qt/src/viewmodel/TrackingViewModel.cpp`
16. `qt/src/viewmodel/ImageTuningViewModel.h` & `qt/src/viewmodel/ImageTuningViewModel.cpp`
17. `qt/src/viewmodel/PresetViewModel.h` & `qt/src/viewmodel/PresetViewModel.cpp`
18. `qt/src/viewmodel/PreviewViewModel.h` & `qt/src/viewmodel/PreviewViewModel.cpp`
19. `qt/tests/state_reconciler_test.cpp`
20. `qt/tests/mock_camera_device_test.cpp`
21. `qt/tests/preset_service_test.cpp`

### Existing Files to Modify
1. `qt/src/CameraWorker.h` & `qt/src/CameraWorker.cpp`
2. `qt/src/CameraController.h` & `qt/src/CameraController.cpp`
3. `qt/src/PreviewEngine.h` & `qt/src/PreviewEngine.cpp`
4. `qt/CMakeLists.txt`

---

## [Implementation Order] — Token-Saving Micro-Tasks

The plan is divided into 7 distinct, sequential Micro-Tasks. Each micro-task is small, self-contained, immediately testable, and produces a clean checkpoint.

### ── Micro-Task 1: Domain Models & Capability Profile Registry
- **Scope:** Define pure C++ headers with zero external dependencies.
- **Actions:**
  1. Create `qt/src/domain/DeviceProfile.h`, `qt/src/domain/ReconciliationTypes.h`, and `qt/src/domain/DeviceTypes.h`.
  2. Implement `qt/src/domain/DeviceProfileRegistry.h` and `qt/src/domain/DeviceProfileRegistry.cpp` defining profiles for Tiny 3, Tiny 3 Lite, Tiny 2, Meet, and Generic Fallback.
  3. Register in `qt/CMakeLists.txt`.
- **Validation:** Compiles cleanly with CMake in Docker; zero warnings.

### ── Micro-Task 2: StateReconciler Engine & Deterministic Unit Tests
- **Scope:** Implement the pure C++ state reconciliation engine with monotonic sequence tracking and clock injection.
- **Actions:**
  1. Create `qt/src/service/StateReconciler.h` and `qt/src/service/StateReconciler.cpp`.
     - Supports `onUserIntent()`, `onCommandCompleted()`, `onTelemetry()`, and `onTick()`.
     - Handles intent superseding, stale telemetry suppression, rapid scrubbing coalescing, and `Unsupported` downgrade emission.
  2. Create `qt/tests/state_reconciler_test.cpp` covering:
     - Monotonic sequence ordering.
     - Stale telemetry filtering (older timestamps dropped).
     - Transition `Pending` -> `Slow` -> `Idle` for physical gimbal moves.
     - Rollback on `Unsupported` and `StateRejected` errors.
     - Out-of-band external updates (lens tilt-to-sleep).
  3. Add test target to `qt/CMakeLists.txt`.
- **Validation:** Run `state_reconciler_test` in Docker via `ctest` — 100% pass.

### ── Micro-Task 3: Hardware Abstraction Layer (HAL) & Mock Camera Test
- **Scope:** Isolate vendor SDK behind `ICameraDevice` and provide an in-memory mock for headless testing.
- **Actions:**
  1. Create `qt/src/hal/ICameraDevice.h` (pure virtual port).
  2. Create `qt/src/hal/MockCameraDevice.h` and `qt/src/hal/MockCameraDevice.cpp` (simulates camera hardware, PTZ motion, AI modes, and error codes).
  3. Create `qt/src/hal/ObsbotSdkBridge.h` and `qt/src/hal/ObsbotSdkBridge.cpp` (concrete adapter wrapping `libdev`).
  4. Create `qt/src/hal/V4l2DeviceResolver.h` and `qt/src/hal/V4l2DeviceResolver.cpp` (extracts dynamic V4L2 node resolution).
  5. Create `qt/tests/mock_camera_device_test.cpp` testing command dispatch and deadman safety stops.
- **Validation:** Run `mock_camera_device_test` in Docker via `ctest` — 100% pass.

### ── Micro-Task 4: Domain Services (Presets, Capabilities, EventBus)
- **Scope:** Decouple presets and learned capabilities into standalone domain services with multi-camera namespacing.
- **Actions:**
  1. Create `qt/src/service/EventBus.h` and `qt/src/service/EventBus.cpp` for asynchronous message routing.
  2. Create `qt/src/service/CapabilityService.h` and `qt/src/service/CapabilityService.cpp` for runtime capability persistence.
  3. Create `qt/src/service/PresetService.h` and `qt/src/service/PresetService.cpp` with `model_serial` namespacing and post-wake delay logic.
  4. Create `qt/tests/preset_service_test.cpp`.
- **Validation:** Run `preset_service_test` in Docker via `ctest` — 100% pass.

### ── Micro-Task 5: Refactor CameraWorker
- **Scope:** Decouple `CameraWorker` from direct SDK calls by executing through `ICameraDevice` and emitting via `EventBus`.
- **Actions:**
  1. Refactor `qt/src/CameraWorker.h` and `qt/src/CameraWorker.cpp` to use `ICameraDevice`.
  2. Forward device status pushes as normalized `DeviceTelemetry` structs to `EventBus`.
  3. Retain existing worker signals for backwards compatibility.
- **Validation:** App and existing tests compile cleanly in Docker without regressions.

### ── Micro-Task 6: Specialized ViewModels
- **Scope:** Extract focused, single-responsibility ViewModels (<150 lines each) on the GUI thread.
- **Actions:**
  1. Create `qt/src/viewmodel/ConnectionViewModel.h/.cpp`.
  2. Create `qt/src/viewmodel/PtzViewModel.h/.cpp`.
  3. Create `qt/src/viewmodel/TrackingViewModel.h/.cpp`.
  4. Create `qt/src/viewmodel/ImageTuningViewModel.h/.cpp`.
  5. Create `qt/src/viewmodel/PresetViewModel.h/.cpp`.
  6. Create `qt/src/viewmodel/PreviewViewModel.h/.cpp`.
  7. Connect ViewModels to `StateReconciler` and `CapabilityService`.
- **Validation:** All ViewModel classes compile and link cleanly in Docker.

### ── Micro-Task 7: Facade Wiring, Full CI Suite & Live Hardware Verification
- **Scope:** Wire `CameraController` as a backward-compatible Facade delegating to ViewModels, test all QML views, and verify on hardware.
- **Actions:**
  1. Update `qt/src/CameraController.h` and `qt/src/CameraController.cpp` to delegate to child ViewModels while retaining all existing `Q_PROPERTY`s and slots.
  2. Run the complete test suite in Docker:
     - `settings_roundtrip_test`
     - `state_reconciler_test`
     - `mock_camera_device_test`
     - `preset_service_test`
  3. Build production AppImage via `./qt/packaging/build-in-docker.sh`.
  4. Execute `locc --self-test` on host hardware with connected Tiny 3 Lite.
- **Validation:** All tests pass; AppImage builds; `--self-test` passes on hardware.

---

## Status: All 7 Micro-Tasks Completed Successfully!
- **Branch**: `refactor/event-driven-hexagonal-mvvm`
- **Tests**: 4/4 suites passing (`settings_roundtrip`, `state_reconciler`, `mock_camera_device`, `preset_service`) in Docker via CTest.
- **Packaging**: Self-contained AppImage built with Qt 6 + libdev.so deployed.
- **Hardware**: Verified against connected OBSBOT Tiny 3 Lite (SN RMOWUHI2033OPC, FW 6.5.11.1, enum 19).

