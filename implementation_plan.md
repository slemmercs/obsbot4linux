# Implementation Plan — Phase 10: Hardware/Local Preset State Alignment, AI Tracking/Framing Persistence & Regression Fixes

## [Overview]
Align preset loading, saving, and recall on OBSBOT Tiny 3 / Tiny 3 Lite between camera hardware flash memory and host application storage (`presets.json` / `obsbot4linux.json`). Ensure preset persistence encompasses PTZ coordinates, zoom ratio, digital FOV, AI tracking state, and framing targets (Full body, Upper body, Close-up). Fix MVVM migration regressions (`ControlPage.qml` call target, `SystemViewModel` duplicate settings persistence, negative FOV placeholder corruption, and preset recall dropping AI tracking).

Hardware probe testing on live hardware confirmed:
- Tiny 3 Remo protocol stores 0-indexed hardware presets (`id = 0, 1, 2`) via `aiAddGimbalPresetR`, `aiUpdGimbalPresetR`, `aiDelGimbalPresetR`, `aiGetGimbalPresetListR`, and `aiGetGimbalPresetInfoWithIdR`.
- Preset arrival behavior is governed by `PresetsAction` via `aiSetPresetsActionR` / `aiGetPresetsActionR`, with `ai_track_type` (`11` = Tiny 3 single tracking, `-1` = off) and `auto_frame` (`1` = full body, `2` = upper body, `3` = close-up, `0` = off).
- FOV is UVC-only and stored in local `presets.json`.

Preset recall sequencing: Move gimbal to saved PTZ + FOV + base zoom first, then engage AI tracking with saved framing target (matching hardware `PresetsAction` behavior).

---

## [Types]

### 1. `Obsbot::CameraPreset` (`qt/src/service/PresetService.h`)
```cpp
struct CameraPreset {
    bool set = false;
    QString name;
    double pitchDeg = 0.0;
    double yawDeg = 0.0;
    double zoomRatio = 1.0;
    int fov = 0;        // 0 = Wide (86°), 1 = Medium (78°), 2 = Narrow (65°)
    bool aiTrack = false;
    int framing = 0;    // 0 = Full body, 1 = Upper body, 2 = Close-up
};
```

### 2. `PresetData` (`qt/src/Settings.h`)
```cpp
struct PresetData {
    bool set = false;
    QString name;
    double pan = 0.0;
    double tilt = 0.0;
    double zoom = 1.0;
    int fov = 0;
    bool aiTrack = false;
    int framing = 0;
};
```

---

## [Files]

### Modified Files
1. `qt/src/Settings.h` & `qt/src/Settings.cpp`
   - Add `aiTrack` and `framing` to `PresetData`; serialize and deserialize with bounds clamping `[0, 2]`.
2. `qt/src/service/PresetService.h` & `qt/src/service/PresetService.cpp`
   - Add `aiTrack` and `framing` to `CameraPreset`.
   - Update `savePreset(...)` signature to accept `bool aiTrack = false` and `int framing = 0`.
   - Add `syncFromHardware(const std::array<CameraPreset, 3> &hwPresets)` to import hardware presets into unset or outdated slots while preserving FOV.
   - Clamp legacy corrupted `fov < 0` to `0` on load.
3. `qt/src/hal/ICameraDevice.h`
   - Update `saveHardwarePreset(int index, double pitchDeg, double yawDeg, double zoomRatio, const QString &name, bool aiTrack, int framing)`.
   - Add `deleteHardwarePreset(int index)`.
   - Add `getHardwarePresets(std::array<CameraPreset, 3> &presets)`.
4. `qt/src/hal/ObsbotSdkBridge.h` & `qt/src/hal/ObsbotSdkBridge.cpp`
   - Correct preset ID mapping to 0-indexed IDs (`0, 1, 2`).
   - Implement `saveHardwarePreset` with `aiAddGimbalPresetR` / `aiUpdGimbalPresetR` and `aiSetPresetsActionR`.
   - Implement `deleteHardwarePreset` via `aiDelGimbalPresetR`.
   - Implement `getHardwarePresets` via `aiGetGimbalPresetListR`, `aiGetGimbalPresetInfoWithIdR`, and `aiGetPresetsActionR`.
5. `qt/src/hal/MockCameraDevice.h` & `qt/src/hal/MockCameraDevice.cpp`
   - Implement `saveHardwarePreset`, `deleteHardwarePreset`, and `getHardwarePresets` mock state storage.
6. `qt/src/CameraWorker.h` & `qt/src/CameraWorker.cpp`
   - Update `cmdPresetCapture(int idx, int currentFov, bool aiTrack, int framing)`: save to hardware and emit `presetCaptured`.
   - Add `cmdPresetClear(int idx)`: call `deleteHardwarePreset(idx)`.
   - Update `cmdPresetGo`: disengage AI to move PTZ, apply `fov` and `zoom`, and if `aiTrack == true`, engage AI tracking with `framing`.
   - In `bindDevice`: read hardware presets on connection and emit `hardwarePresetsRead`.
7. `qt/src/viewmodel/PresetViewModel.h` & `qt/src/viewmodel/PresetViewModel.cpp`
   - Add `Q_INVOKABLE void recallPreset(int index)` alias for `go(index)`.
   - Set state providers for live `fov`, `aiTrack`, and `framing`.
   - Update `save(index)`, `clear(index)`, `recall(index)`, and `presets()` summary.
8. `qt/src/viewmodel/SystemViewModel.cpp`
   - In `SystemViewModel::persist()`, merge against `Settings::load()` to avoid clobbering other settings.
9. `qt/src/CameraController.cpp`
   - Connect `m_presetVM->presetRecalled` to update `m_ptzVM->setFovIndex`, `m_trackingVM->setAiTracking`, and `m_trackingVM->setFramingIndex`.
   - Register meta types and connect `CameraWorker::hardwarePresetsRead` to `PresetService::syncFromHardware`.
10. `qt/qml/ControlPage.qml`
    - Update line 222 to `cam.presetVM.go(modelData.index)`.
11. `qt/tests/preset_service_test.cpp` & `qt/tests/mock_camera_device_test.cpp`
    - Add comprehensive unit tests covering schema persistence, hardware sync, and recall flows.

---

## [Testing Plan]
- Execute `./build-in-docker.sh` to compile cleanly with 0 warnings.
- Run `ctest` inside container covering all test suites.
- Execute hardware self-test against connected OBSBOT Tiny 3 Lite:
  `./dist/test/OBSBOT4Linux-test.AppImage --self-test`

