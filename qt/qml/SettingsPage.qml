// Settings — app & camera behavior that isn't a live control: startup/AI
// preset automation, power/sleep management, and experimental options.
// (These panels accumulated on the Presets page until Rex rightly called it
// out — Presets now holds only the presets themselves.)
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Obsbot

Item {
    id: root

    Flickable {
        id: settingsFlick
        anchors.fill: parent
        contentHeight: settingsCol.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            id: settingsScroll
            policy: ScrollBar.AsNeeded
            opacity: (settingsFlick.moving || settingsScroll.pressed || settingsScroll.hovered) ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 250 } }
        }

        ColumnLayout {
            id: settingsCol
            anchors.top: parent.top
            anchors.topMargin: 4
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(settingsFlick.width - 24, 720)
            spacing: Theme.s3

            SectionLabel { text: "Automation" }

        // Auto-start live video preview on connect
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: previewAutoRow.implicitHeight + 24
            RowLayout {
                id: previewAutoRow
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text { text: "Auto-start preview on connect"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                    Text {
                        text: "Automatically start the live video feed whenever the camera is connected and awake."
                        color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                        wrapMode: Text.WordWrap; Layout.fillWidth: true
                    }
                }
                ToggleChip {
                    text: cam.previewVM.previewAutoStart ? "On" : "Off"
                    tone: Theme.live
                    checked: cam.previewVM.previewAutoStart
                    onToggled: (c) => cam.previewVM.previewAutoStart = c
                }
            }
        }

        // Load a preset automatically on startup (explicit opt-in).
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: startupCol.implicitHeight + 24
            ColumnLayout {
                id: startupCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text { text: "Load preset on startup"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                Text {
                    text: "Move to this preset automatically when the camera connects or wakes from sleep. Only slots you've saved can be chosen."
                    color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Segmented {
                    Layout.alignment: Qt.AlignLeft
                    options: ["None", "P1", "P2", "P3"]
                    currentIndex: cam.presetVM.startupPreset
                    onActivated: (i) => cam.presetVM.startupPreset = i
                }
            }
        }

        // Go to a chosen preset automatically when AI Track is turned off.
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: returnCol.implicitHeight + 24
            ColumnLayout {
                id: returnCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text { text: "After AI off, go to"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                Text {
                    text: "When you turn AI Track off, move to this preset automatically. Off by default. Only slots you've saved can be chosen."
                    color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Segmented {
                    Layout.alignment: Qt.AlignLeft
                    options: ["None", "P1", "P2", "P3"]
                    currentIndex: cam.presetVM.aiReturnPreset
                    onActivated: (i) => cam.presetVM.aiReturnPreset = i
                }
            }
        }

        SectionLabel { text: "Field of View (FOV)" }

        // Field of View crop factors for fixed-lens models (Tiny 3 Lite)
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: fovCol.implicitHeight + 24
            ColumnLayout {
                id: fovCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10

                Text { text: "Field of view crop factors"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                Text {
                    text: "Because the Tiny 3 Lite uses a fixed focal length lens, Medium and Narrow FOV are achieved via digital sensor crop. Adjust these crop multipliers to match your desk distance and framing preference (defaults: Med 1.15x, Narrow 1.25x)."
                    color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Text { text: "Medium FOV"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13; Layout.preferredWidth: 100 }
                    Stepper {
                        valueText: cam.systemVM.fovMedZoom.toFixed(2) + "x"
                        showReset: true
                        resetText: "1.15x"
                        onDecrement: cam.systemVM.fovMedZoom = Math.max(1.05, Math.round((cam.systemVM.fovMedZoom - 0.05) * 100) / 100)
                        onIncrement: cam.systemVM.fovMedZoom = Math.min(cam.systemVM.fovNarrowZoom - 0.05, Math.round((cam.systemVM.fovMedZoom + 0.05) * 100) / 100)
                        onReset: cam.systemVM.fovMedZoom = 1.15
                    }
                    Text {
                        text: "(wider framing)"
                        color: Theme.dimmer; font.family: Theme.mono; font.pixelSize: 11
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Text { text: "Narrow FOV"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13; Layout.preferredWidth: 100 }
                    Stepper {
                        valueText: cam.systemVM.fovNarrowZoom.toFixed(2) + "x"
                        showReset: true
                        resetText: "1.25x"
                        onDecrement: cam.systemVM.fovNarrowZoom = Math.max(cam.systemVM.fovMedZoom + 0.05, Math.round((cam.systemVM.fovNarrowZoom - 0.05) * 100) / 100)
                        onIncrement: cam.systemVM.fovNarrowZoom = Math.min(2.00, Math.round((cam.systemVM.fovNarrowZoom + 0.05) * 100) / 100)
                        onReset: cam.systemVM.fovNarrowZoom = 1.25
                    }
                    Text {
                        text: "(closer framing)"
                        color: Theme.dimmer; font.family: Theme.mono; font.pixelSize: 11
                    }
                }
            }
        }

        SectionLabel { text: "Power & sleep" }

        // Put the camera to sleep automatically when the app is closed.
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: sleepRow.implicitHeight + 24
            RowLayout {
                id: sleepRow
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text { text: "Sleep camera on exit"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                    Text {
                        text: "Put the camera to sleep automatically when you close the app."
                        color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                        wrapMode: Text.WordWrap; Layout.fillWidth: true
                    }
                }
                ToggleChip {
                    text: cam.systemVM.sleepOnExit ? "On" : "Off"
                    tone: Theme.degraded
                    checked: cam.systemVM.sleepOnExit
                    onToggled: (c) => cam.systemVM.sleepOnExit = c
                }
            }
        }

        // Auto-sleep timer (issue #9). "Device" = don't manage.
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: autoSleepCol.implicitHeight + 24
            ColumnLayout {
                id: autoSleepCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text { text: "Auto sleep"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                Text {
                    text: "How long the camera idles before sleeping on its own. \"Never\" disables auto-sleep. "
                        + "\"Device\" means this app won't change the camera's current setting (it does not restore "
                        + "a previous one)."
                    color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Segmented {
                    Layout.alignment: Qt.AlignLeft
                    options: ["Device", "Never", "2 min", "5 min", "10 min", "20 min"]
                    currentIndex: cam.systemVM.autoSleepIndex
                    onActivated: (i) => cam.systemVM.autoSleepIndex = i
                }
                // Live device readback — full-width row so it never squeezes
                // against the selector (Rex's "fix the text" screenshot).
                KeyValue {
                    Layout.fillWidth: true
                    keyWidth: 118
                    key: "device reports"
                    value: cam.systemVM.autoSleepDevice > 0 ? ("sleeps after " + Math.round(cam.systemVM.autoSleepDevice / 60) + " min")
                         : cam.systemVM.autoSleepDevice === 0 ? "never auto-sleeps" : "—"
                    unknown: cam.systemVM.autoSleepDevice < 0
                }
            }
        }

        // Microphone during sleep (issue #10).
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: micSleepCol.implicitHeight + 24
            ColumnLayout {
                id: micSleepCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text { text: "Microphone during sleep"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                Text {
                    text: "The camera mutes its microphones while asleep by default — mic-only calls go silent when it "
                        + "dozes off. \"On\" keeps the mic live during sleep. \"Device\" means this app won't "
                        + "change the camera's current setting (it does not restore a previous one)."
                    color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Segmented {
                    Layout.alignment: Qt.AlignLeft
                    options: ["Device", "Muted", "On"]
                    currentIndex: cam.systemVM.micSleepIndex
                    onActivated: (i) => cam.systemVM.micSleepIndex = i
                }
                KeyValue {
                    Layout.fillWidth: true
                    keyWidth: 118
                    key: "device reports"
                    value: cam.systemVM.micSleepDevice === 1 ? "mic on in sleep"
                         : cam.systemVM.micSleepDevice === 0 ? "mic muted in sleep" : "—"
                    unknown: cam.systemVM.micSleepDevice < 0
                }
            }
        }

        // Microphone pickup beamforming mode
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: audioCol.implicitHeight + 24
            visible: cam.systemVM.supportsAudioModes
            ColumnLayout {
                id: audioCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text { text: "Microphone pickup pattern"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                Text {
                    text: "Configure microphone directional focus: Omnidirectional captures room ambience, Stereo preserves soundstage, and Voice Focus isolates front speech."
                    color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Segmented {
                    Layout.alignment: Qt.AlignLeft
                    options: ["Omnidirectional", "Stereo", "Voice Focus"]
                    currentIndex: cam.systemVM.audioMode
                    onActivated: (i) => cam.systemVM.audioMode = i
                }
            }
        }

        SectionLabel { text: "Status Indicator (LED)" }

        // Physical status LED and stealth mode
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: ledCol.implicitHeight + 24
            visible: cam.systemVM.supportsLedControl
            ColumnLayout {
                id: ledCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text { text: "Front status LED"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                        Text {
                            text: "Toggle status ring off for stealth recording, or select indicator brightness."
                            color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                            wrapMode: Text.WordWrap; Layout.fillWidth: true
                        }
                    }
                    ToggleChip {
                        text: cam.systemVM.ledEnabled ? "On" : "Stealth"
                        tone: Theme.live
                        checked: cam.systemVM.ledEnabled
                        onToggled: (c) => cam.systemVM.ledEnabled = c
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    visible: cam.systemVM.supportsLedBrightness && cam.systemVM.ledEnabled
                    Text { text: "Brightness"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13; Layout.preferredWidth: 96 }
                    Segmented {
                        Layout.fillWidth: true
                        options: ["1 (Low)", "2 (Med)", "3 (High)"]
                        currentIndex: Math.max(0, Math.min(2, cam.systemVM.ledBrightness - 1))
                        onActivated: (i) => cam.systemVM.ledBrightness = i + 1
                    }
                }
            }
        }

        SectionLabel { text: "Device maintenance" }

        // Factory and application settings reset
        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: resetCol.implicitHeight + 24
            ColumnLayout {
                id: resetCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                property bool confirming: false

                Text { text: "Reset settings to default"; color: Theme.fg; font.family: Theme.mono; font.pixelSize: 13 }
                Text {
                    text: "Resets the camera hardware and application settings back to factory defaults. "
                        + "This centers the gimbal, resets zoom, turns off AI tracking, and clears composition offsets."
                    color: Theme.dimmer; font.family: Theme.sans; font.pixelSize: 12
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                RowLayout {
                    spacing: 8
                    ActionButton {
                        visible: !resetCol.confirming
                        text: "Reset to default"
                        variant: "secondary"
                        tone: Theme.offline
                        enabled: cam.connectionVM.connected
                        onClicked: resetCol.confirming = true
                    }
                    ActionButton {
                        visible: resetCol.confirming
                        text: "Confirm: Reset all"
                        variant: "primary"
                        tone: Theme.offline
                        enabled: cam.connectionVM.connected
                        onClicked: {
                            resetCol.confirming = false;
                            cam.systemVM.resetToDefaults();
                        }
                    }
                    ActionButton {
                        visible: resetCol.confirming
                        text: "Cancel"
                        variant: "ghost"
                        onClicked: resetCol.confirming = false
                    }
                }
            }
        }
    }
}
}
