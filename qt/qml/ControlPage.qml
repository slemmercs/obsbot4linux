// Live Control — pinned viewfinder + transport on the left; a status panel and
// an independently-scrolling controls panel on the right (only the right column
// scrolls; the viewfinder is always visible, per the product requirement).
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Obsbot

RowLayout {
    id: root
    spacing: Theme.s4

    // ---------------- LEFT: viewfinder (pinned) + transport ----------------
    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumWidth: 360
        spacing: Theme.s3

        Viewfinder {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: 58
            RowLayout {
                anchors.fill: parent
                anchors.margins: 11
                spacing: 8
                ActionButton {
                    text: "Wake"; variant: "secondary"; action: "wake"
                    enabled: cam.connectionVM.connected
                    active: cam.connectionVM.connected && !cam.connectionVM.sleeping; tone: Theme.live
                    onClicked: cam.connectionVM.wake()
                }
                ActionButton {
                    text: "Sleep"; variant: "secondary"; action: "sleep"
                    enabled: cam.connectionVM.connected
                    active: cam.connectionVM.connected && cam.connectionVM.sleeping; tone: Theme.degraded
                    onClicked: cam.connectionVM.sleep()
                }
                ActionButton {
                    text: "Center"; variant: "secondary"; action: "center"
                    enabled: cam.connectionVM.connected
                    onClicked: cam.ptzVM.center()
                }
                Item { Layout.fillWidth: true }
                SectionLabel { text: "Zoom"; Layout.alignment: Qt.AlignVCenter }
                Stepper {
                    enabled: cam.connectionVM.connected
                    valueText: cam.ptzVM.zoomValid ? cam.ptzVM.zoom.toFixed(2) + "x" : "—"
                    decAction: "zoom out"; incAction: "zoom in"
                    showReset: true
                    onDecrement: cam.ptzVM.zoomOut()
                    onIncrement: cam.ptzVM.zoomIn()
                    onReset: cam.ptzVM.zoomReset()
                }
            }
        }
    }

    // ---------------- RIGHT: status + controls (scrolls) ----------------
    ColumnLayout {
        Layout.preferredWidth: 300
        Layout.maximumWidth: 320
        Layout.fillHeight: true
        spacing: Theme.s3

        GlassPanel {
            Layout.fillWidth: true
            implicitHeight: statusCol.implicitHeight + 28
            ColumnLayout {
                id: statusCol
                anchors.fill: parent
                anchors.margins: 14
                spacing: 6
                SectionLabel { text: "Status" }
                KeyValue { key: "product"; value: cam.connectionVM.connected ? cam.connectionVM.modelName + " (enum " + cam.connectionVM.enumId + ")" : "—"; unknown: !cam.connectionVM.connected }
                KeyValue { key: "SN"; value: cam.connectionVM.connected ? cam.connectionVM.serialNumber : "—"; unknown: !cam.connectionVM.connected }
                KeyValue { key: "firmware"; value: cam.connectionVM.connected ? cam.connectionVM.firmwareVersion : "—"; unknown: !cam.connectionVM.connected }
                KeyValue { key: "mode"; value: cam.connectionVM.connected ? cam.connectionVM.connectionMode : "—"; unknown: !cam.connectionVM.connected }
                KeyValue {
                    key: "run state"
                    value: cam.connectionVM.connected ? (cam.connectionVM.runState === 1 ? "Active" : cam.connectionVM.runState === 2 ? "Sleep" : "Unknown") : "—"
                    valueColor: cam.connectionVM.runState === 1 ? Theme.live : cam.connectionVM.runState === 2 ? Theme.degraded : Theme.dimmer
                    unknown: !cam.connectionVM.connected
                }
                KeyValue { key: "zoom"; value: cam.ptzVM.zoomValid ? cam.ptzVM.zoom.toFixed(2) + "x  (1.0–2.0)" : "—"; unknown: !cam.ptzVM.zoomValid }
                KeyValue { key: "AI / track"; value: cam.connectionVM.connected ? cam.trackingVM.aiModeName : "—"; unknown: !cam.connectionVM.connected }
                KeyValue { key: "video fps"; value: (cam.connectionVM.connected && cam.systemVM.streamFps > 0) ? cam.systemVM.streamFps + " fps" : "—"; unknown: !(cam.connectionVM.connected && cam.systemVM.streamFps > 0) }
                KeyValue { key: "preview res"; value: cam.previewVM.previewRes; valueColor: Theme.accentSoft }
            }
        }

        GlassPanel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Flickable {
                id: controlsFlick
                anchors.fill: parent
                anchors.margins: 14
                contentHeight: ctrlCol.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {
                    id: ctrlScroll
                    policy: ScrollBar.AsNeeded
                    // Auto-hide: only visible while actively scrolling or hovered.
                    opacity: (controlsFlick.moving || ctrlScroll.pressed || ctrlScroll.hovered) ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: 250 } }
                }
                ColumnLayout {
                    id: ctrlCol
                    // leave room on the right so controls never sit under the scrollbar
                    width: controlsFlick.width - 10
                    spacing: Theme.s3

                    SectionLabel { text: "Controls" }
                    PtzPad { Layout.alignment: Qt.AlignHCenter; enabled: cam.connectionVM.connected }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        SectionLabel { text: "Step"; Layout.preferredWidth: 46 }
                        Segmented {
                            Layout.fillWidth: true
                            options: ["2°", "5°", "10°"]
                            currentIndex: cam.ptzVM.moveStepDeg === 2 ? 0 : cam.ptzVM.moveStepDeg === 10 ? 2 : 1
                            onActivated: (i) => cam.ptzVM.moveStepDeg = (i === 0 ? 2 : i === 2 ? 10 : 5)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        SectionLabel { text: "Speed"; Layout.preferredWidth: 46 }
                        Segmented {
                            Layout.fillWidth: true
                            options: ["Slow", "Medium"]
                            currentIndex: cam.ptzVM.speedMode
                            onActivated: (i) => cam.ptzVM.speedMode = i
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        SectionLabel { text: "FOV"; Layout.preferredWidth: 46 }
                        Segmented {
                            Layout.fillWidth: true
                            enabled: cam.connectionVM.connected && cam.ptzVM.supportsFov
                            options: ["Wide", "Med", "Narrow"]
                            currentIndex: cam.ptzVM.fovIndex
                            onActivated: (i) => cam.ptzVM.fovIndex = i
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        ToggleChip {
                            Layout.fillWidth: true
                            text: "AI Track"; tone: Theme.busy
                            enabled: cam.connectionVM.connected && cam.trackingVM.supportsAiTracking
                            busy: cam.trackingVM.aiPending
                            checked: cam.trackingVM.aiTracking
                            onToggled: (c) => cam.trackingVM.aiTracking = c
                        }
                        ToggleChip {
                            Layout.fillWidth: true
                            text: "Face autofocus"; tone: Theme.live
                            enabled: cam.connectionVM.connected && cam.trackingVM.supportsFaceFocus
                            busy: cam.trackingVM.aiPending
                            checked: cam.trackingVM.faceFocus
                            onToggled: (c) => cam.trackingVM.faceFocus = c
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        SectionLabel { text: "Framing"; Layout.preferredWidth: 46 }
                        Segmented {
                            Layout.fillWidth: true
                            enabled: cam.connectionVM.connected && cam.trackingVM.supportsFraming
                            options: ["Full", "Upper", "Close-up"]
                            currentIndex: cam.trackingVM.framingIndex
                            onActivated: (i) => cam.trackingVM.framingIndex = i
                        }
                    }

                    // Preview resolution — label on its own line so the four wide
                    // options get the full panel width (a side label overlapped
                    // them). Sets the UVC mode both the embedded preview and the
                    // ffplay fallback request from the camera.
                    SectionLabel { text: "Preview resolution" }
                    Segmented {
                        Layout.fillWidth: true
                        options: ["1080p30", "1080p60", "720p60", "4K30"]
                        currentIndex: cam.previewVM.previewResIndex
                        onActivated: (i) => cam.previewVM.previewResIndex = i
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

                    // Quick preset recall. Save/rename/clear live on the Presets page.
                    SectionLabel { text: "Presets" }
                    Repeater {
                        model: cam.presetVM.presets
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                text: "P" + (modelData.index + 1)
                                color: modelData.set ? Theme.accentSoft : Theme.dim
                                font.family: Theme.mono; font.pixelSize: 12
                                Layout.preferredWidth: 20
                            }
                            Text {
                                text: modelData.set ? modelData.summary : "empty"
                                color: Theme.dim
                                font.family: Theme.mono; font.pixelSize: 11
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            ActionButton { text: "Go"; variant: "secondary"; enabled: cam.connectionVM.connected && modelData.set; onClicked: cam.presetVM.recallPreset(modelData.index) }
                        }
                    }
                }
            }
        }
    }
}
