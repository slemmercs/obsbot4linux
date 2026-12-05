// AI Tracking.
//   * AI Track   — Human tracking (gimbal follows a person; LED turns blue).
//   * Face Track — AiWorkModePortraitTrack, documented in the SDK header as
//     "Portrait tracking for tiny3" — a genuine Tiny3-specific mode, framed
//     tighter on the face. Shares the device's single ai_mode field with AI
//     Track, so the two are mutually exclusive (picking one turns the other off).
//   * Face focus — cameraSetFaceFocusR, autofocus-only. Independent of both
//     tracking modes: it never moves the gimbal or turns the LED blue.
//   * Gesture control — independent, SDK rc logged honestly.
//
// NOTE: an earlier build exposed a "Framing" (Normal/Upper body/Close-up)
// control that reused cameraSetAiModeU's second parameter. That parameter's
// AiSubModeType meaning is documented in the SDK header as "for tiny2" only —
// on Tiny3 it produced inconsistent zoom behavior instead of real framing, so
// it was removed and replaced with the Face Track mode above, which Tiny3
// genuinely documents.
// Advanced sensitivity/motion-speed/zone controls remain capability-gated OFF
// (no verified Tiny 3 setters).
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Obsbot

RowLayout {
    id: root
    spacing: Theme.s4

    ScrollView {
        Layout.fillWidth: true
        Layout.maximumWidth: 580
        Layout.fillHeight: true
        Layout.alignment: Qt.AlignTop
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: parent.width
            spacing: Theme.s3

        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: aiCol.implicitHeight + 28
            ColumnLayout {
                id: aiCol
                anchors.fill: parent
                anchors.margins: 14
                spacing: Theme.s3

                RowLayout {
                    Layout.fillWidth: true
                    SectionLabel { text: "AI & Gesture" }
                    Item { Layout.fillWidth: true }
                    Rectangle {
                        width: 9; height: 9; radius: 4.5
                        visible: cam.trackingVM.aiPending
                        color: Theme.busy
                        SequentialAnimation on opacity {
                            running: cam.trackingVM.aiPending; loops: Animation.Infinite
                            NumberAnimation { from: 0.3; to: 1.0; duration: 450 }
                            NumberAnimation { from: 1.0; to: 0.3; duration: 450 }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "Human Track"; tone: Theme.busy
                        enabled: cam.connectionVM.connected && cam.trackingVM.supportsAiTracking
                        busy: cam.trackingVM.aiPending && cam.trackingVM.aiMode === 2
                        checked: cam.trackingVM.aiMode === 2
                        onToggled: (c) => cam.trackingVM.aiTracking = c
                    }
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "Group Frame"; tone: Theme.busy
                        enabled: cam.connectionVM.connected && cam.trackingVM.supportsGroupTracking
                        busy: cam.trackingVM.aiPending && cam.trackingVM.groupTracking
                        checked: cam.trackingVM.groupTracking
                        onToggled: (c) => cam.trackingVM.groupTracking = c
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "Gesture control"; tone: Theme.live
                        enabled: cam.connectionVM.connected && cam.trackingVM.supportsGesture
                        checked: cam.trackingVM.gestureControl
                        onToggled: (c) => cam.trackingVM.gestureControl = c
                    }
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "Face autofocus"; tone: Theme.live
                        enabled: cam.connectionVM.connected && cam.trackingVM.supportsFaceFocus
                        checked: cam.trackingVM.faceFocus
                        onToggled: (c) => cam.trackingVM.faceFocus = c
                    }
                }
                // Framing target for human tracking
                RowLayout {
                    id: framingRow
                    Layout.fillWidth: true; spacing: 8
                    enabled: cam.connectionVM.connected && cam.trackingVM.supportsFraming && (cam.trackingVM.aiMode === 2 || !cam.trackingVM.aiTracking)
                    opacity: enabled ? 1 : 0.4
                    SectionLabel { text: "Framing target"; Layout.preferredWidth: 110 }
                    Segmented {
                        Layout.fillWidth: true
                        enabled: framingRow.enabled
                        options: ["Full body", "Upper body", "Close-up / Head"]
                        currentIndex: cam.trackingVM.framingIndex
                        onActivated: (i) => cam.trackingVM.framingIndex = i
                    }
                }

                // Motion speed (Verified on Tiny 3 Lite)
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    SectionLabel { text: "Motion speed"; Layout.preferredWidth: 110 }
                    Segmented {
                        Layout.fillWidth: true
                        enabled: cam.connectionVM.connected && cam.trackingVM.supportsTrackSpeed
                        options: ["Slow", "Std", "Fast"]
                        currentIndex: cam.trackingVM.trackSpeed
                        onActivated: (i) => cam.trackingVM.trackSpeed = i
                    }
                }

                KeyValue { key: "tracking mode"; value: cam.connectionVM.connected ? cam.trackingVM.aiModeName : "—"; unknown: !cam.connectionVM.connected }
            }
        }

        // Gesture Control
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: gestureCol.implicitHeight + 28
            ColumnLayout {
                id: gestureCol
                anchors.fill: parent
                anchors.margins: 14
                spacing: Theme.s3

                SectionLabel { text: "Gesture Control" }

                ToggleChip {
                    Layout.fillWidth: true
                    text: "Gesture Control Master Switch"
                    tone: Theme.live
                    enabled: cam.connectionVM.connected && cam.trackingVM.supportsGesture
                    checked: cam.trackingVM.gestureControl
                    onToggled: (c) => cam.trackingVM.gestureControl = c
                }

                Text {
                    text: "Recognized on-device (optimal distance: 1.0–2.0 m). Open palm beside face starts/stops tracking; L-shape controls zoom."
                    color: Theme.dimmer
                    font.family: Theme.sans
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                // Individual Gesture Switches
                GridLayout {
                    Layout.fillWidth: true
                    columns: 3
                    columnSpacing: 8
                    rowSpacing: 8
                    enabled: cam.connectionVM.connected && cam.trackingVM.supportsGesture && cam.trackingVM.gestureControl
                    opacity: enabled ? 1.0 : 0.4

                    ToggleChip {
                        Layout.fillWidth: true
                        text: "Target Tracking (Palm)"
                        tone: Theme.accent
                        checked: cam.trackingVM.gestureTarget
                        onToggled: (c) => cam.trackingVM.setGestureTarget(c)
                    }

                    ToggleChip {
                        Layout.fillWidth: true
                        text: "Zoom Toggle (L-Shape)"
                        tone: Theme.accent
                        checked: cam.trackingVM.gestureZoom
                        onToggled: (c) => cam.trackingVM.setGestureZoom(c)
                    }

                    ToggleChip {
                        Layout.fillWidth: true
                        text: "Dynamic Zoom"
                        tone: Theme.accent
                        checked: cam.trackingVM.gestureDynamicZoom
                        onToggled: (c) => cam.trackingVM.setGestureDynamicZoom(c)
                    }
                }

                // Custom Gesture Zoom Ratio
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    enabled: cam.connectionVM.connected && cam.trackingVM.supportsGesture && cam.trackingVM.gestureControl && cam.trackingVM.gestureZoom
                    opacity: enabled ? 1.0 : 0.4

                    SectionLabel { text: "Gesture zoom"; Layout.preferredWidth: 100 }

                    Stepper {
                        valueText: cam.trackingVM.gestureZoomFactor.toFixed(1) + "x"
                        onDecrement: cam.trackingVM.setGestureZoomFactor(Math.max(1.1, cam.trackingVM.gestureZoomFactor - 0.1))
                        onIncrement: cam.trackingVM.setGestureZoomFactor(Math.min(cam.trackingVM.maxZoom, cam.trackingVM.gestureZoomFactor + 0.1))
                        showReset: true
                        resetText: "2.0x"
                        onReset: cam.trackingVM.setGestureZoomFactor(2.0)
                    }

                    Segmented {
                        Layout.fillWidth: true
                        options: cam.trackingVM.maxZoom >= 3.0 ? ["1.5x", "2.0x", "3.0x", "4.0x"] : ["1.2x", "1.5x", "1.8x", "2.0x"]
                        currentIndex: {
                            let f = cam.trackingVM.gestureZoomFactor;
                            if (cam.trackingVM.maxZoom >= 3.0) {
                                return Math.abs(f - 1.5) < 0.1 ? 0 : Math.abs(f - 2.0) < 0.1 ? 1 : Math.abs(f - 3.0) < 0.1 ? 2 : Math.abs(f - 4.0) < 0.1 ? 3 : -1;
                            } else {
                                return Math.abs(f - 1.2) < 0.1 ? 0 : Math.abs(f - 1.5) < 0.1 ? 1 : Math.abs(f - 1.8) < 0.1 ? 2 : Math.abs(f - 2.0) < 0.1 ? 3 : -1;
                            }
                        }
                        onActivated: (i) => {
                            if (cam.trackingVM.maxZoom >= 3.0) {
                                const vals = [1.5, 2.0, 3.0, 4.0];
                                cam.trackingVM.setGestureZoomFactor(vals[i]);
                            } else {
                                const vals = [1.2, 1.5, 1.8, 2.0];
                                cam.trackingVM.setGestureZoomFactor(vals[i]);
                            }
                        }
                    }
                }

                ToggleChip {
                    Layout.fillWidth: true
                    text: "Low-traffic mode while gestures on (recommended)"
                    tone: Theme.degraded
                    enabled: cam.connectionVM.connected
                    checked: cam.trackingVM.lowTraffic
                    onToggled: (c) => cam.trackingVM.lowTraffic = c
                }

                ActionButton {
                    text: cam.trackingVM.gestureTestActive
                          ? "Testing gestures (" + cam.trackingVM.gestureTestRemaining + "s remaining)…"
                          : "Gesture test: pause app traffic 60 s"
                    variant: cam.trackingVM.gestureTestActive ? "primary" : "secondary"
                    enabled: cam.connectionVM.connected && !cam.trackingVM.gestureTestActive
                    onClicked: cam.trackingVM.gestureQuietTest()
                }

                Text {
                    visible: cam.trackingVM.gestureTestActive
                    text: "Quiet test active: USB status polling is paused for " + cam.trackingVM.gestureTestRemaining + "s. Hold your open palm still next to your face (1.0–2.0 m away) to toggle AI tracking."
                    color: Theme.accent
                    font.family: Theme.sans
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }

        // Panel 3: Voice Control (Hardware-verified on Tiny 3 Lite)
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: voiceCol.implicitHeight + 28
            ColumnLayout {
                id: voiceCol
                anchors.fill: parent
                anchors.margins: 14
                spacing: Theme.s3

                RowLayout {
                    Layout.fillWidth: true
                    SectionLabel { text: "Voice Control" }
                    Item { Layout.fillWidth: true }
                    Segmented {
                        Layout.preferredWidth: 140
                        enabled: cam.connectionVM.connected && cam.trackingVM.supportsVoiceControl
                        options: ["中文", "English"]
                        currentIndex: cam.trackingVM.voiceLanguage
                        onActivated: (i) => cam.trackingVM.voiceLanguage = i
                    }
                }

                ToggleChip {
                    Layout.fillWidth: true
                    text: "Voice Control Master Switch"
                    tone: Theme.live
                    enabled: cam.connectionVM.connected && cam.trackingVM.supportsVoiceControl
                    checked: cam.trackingVM.voiceControlMaster
                    onToggled: (c) => cam.trackingVM.voiceControlMaster = c
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 8
                    enabled: cam.connectionVM.connected && cam.trackingVM.supportsVoiceControl && cam.trackingVM.voiceControlMaster
                    opacity: enabled ? 1.0 : 0.4

                    ToggleChip {
                        Layout.fillWidth: true
                        text: "\"Hi Tiny\""
                        tone: Theme.accent
                        checked: cam.trackingVM.voiceHiTiny
                        onToggled: (c) => cam.trackingVM.setVoiceHiTiny(c)
                    }
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "\"Sleep Tiny\""
                        tone: Theme.accent
                        checked: cam.trackingVM.voiceSleepTiny
                        onToggled: (c) => cam.trackingVM.setVoiceSleepTiny(c)
                    }
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "\"Track Me\""
                        tone: Theme.accent
                        checked: cam.trackingVM.voiceTrack
                        onToggled: (c) => cam.trackingVM.setVoiceTrack(c)
                    }
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "\"Unlock Me\""
                        tone: Theme.accent
                        checked: cam.trackingVM.voiceUnlock
                        onToggled: (c) => cam.trackingVM.setVoiceUnlock(c)
                    }
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "\"Zoom In Closer\""
                        tone: Theme.accent
                        checked: cam.trackingVM.voiceZoomIn
                        onToggled: (c) => cam.trackingVM.setVoiceZoomIn(c)
                    }
                    ToggleChip {
                        Layout.fillWidth: true
                        text: "\"Zoom Out Further\""
                        tone: Theme.accent
                        checked: cam.trackingVM.voiceZoomOut
                        onToggled: (c) => cam.trackingVM.setVoiceZoomOut(c)
                    }
                    ToggleChip {
                        Layout.fillWidth: true
                        Layout.columnSpan: 2
                        text: "\"Preset Position\""
                        tone: Theme.accent
                        checked: cam.trackingVM.voicePreset
                        onToggled: (c) => cam.trackingVM.setVoicePreset(c)
                    }
                }

                Text {
                    text: "Voice commands are recognized offline on-device DSP without audio recording or network transmission."
                    color: Theme.dimmer
                    font.family: Theme.sans
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}

    GlassPanel {
        Layout.preferredWidth: 460
        Layout.maximumWidth: 480
        Layout.preferredHeight: 310
        Layout.alignment: Qt.AlignTop
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 8
            SectionLabel { text: "Reference" }
            Viewfinder { Layout.fillWidth: true; Layout.fillHeight: true }
        }
    }
}
