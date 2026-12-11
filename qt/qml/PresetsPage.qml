// Presets — manage the three app-local saved positions. Names are editable
// inline; positions persist via PresetService and survive a restart.
// "Save current position" fills the next empty slot.
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Obsbot

Item {
    id: root

    ColumnLayout {
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width, 720)
        spacing: Theme.s3

        RowLayout {
            Layout.fillWidth: true
            SectionLabel { text: "Presets" }
            Item { Layout.fillWidth: true }
            ActionButton {
                text: "+ Save current position"
                variant: "primary"
                enabled: cam.connectionVM.connected
                onClicked: cam.presetVM.saveCurrentToNextEmpty()
            }
        }

        Repeater {
            model: cam.presetVM.presets
            delegate: GlassPanel {
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 64
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12

                    Rectangle {
                        Layout.preferredWidth: 40; Layout.preferredHeight: 40
                        radius: Theme.rControl
                        color: modelData.set ? Theme.accentTint : Qt.rgba(1, 1, 1, 0.03)
                        border.width: 1
                        border.color: modelData.set ? Theme.accentRing : Theme.border
                        Text {
                            anchors.centerIn: parent
                            text: "P" + (modelData.index + 1)
                            color: modelData.set ? Theme.accentSoft : Theme.dim
                            font.family: Theme.mono; font.pixelSize: 13
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            TextField {
                                id: nameField
                                Layout.fillWidth: true
                                text: modelData.name
                                enabled: modelData.set
                                color: modelData.set ? Theme.fg : Theme.dimmer
                                font.family: Theme.mono
                                font.pixelSize: 13
                                font.bold: modelData.set
                                selectByMouse: true
                                placeholderText: modelData.set ? "Name preset..." : ("Preset " + (modelData.index + 1) + " (Empty)")
                                placeholderTextColor: Theme.dimmer
                                leftPadding: 6
                                rightPadding: 6
                                topPadding: 4
                                bottomPadding: 4
                                background: Rectangle {
                                    radius: Theme.rChip
                                    color: nameField.activeFocus ? Theme.panelHot : (nameField.hovered && modelData.set ? Theme.panel : "transparent")
                                    border.width: 1
                                    border.color: nameField.activeFocus ? Theme.accentRing : (nameField.hovered && modelData.set ? Theme.borderHover : "transparent")
                                }
                                onAccepted: {
                                    focus = false
                                    cam.presetVM.rename(modelData.index, text)
                                }
                                onEditingFinished: cam.presetVM.rename(modelData.index, text)
                            }
                            Text {
                                visible: modelData.set && (nameField.hovered || nameField.activeFocus)
                                text: "✎"
                                color: nameField.activeFocus ? Theme.accent : Theme.dimmer
                                font.pixelSize: 12
                                Layout.alignment: Qt.AlignVCenter
                            }
                        }
                        Text {
                            Layout.leftMargin: 6
                            text: modelData.summary
                            color: Theme.dimmer
                            font.family: Theme.mono
                            font.pixelSize: 11
                        }
                    }

                    ActionButton { text: "Go"; variant: "secondary"; enabled: cam.connectionVM.connected && modelData.set; onClicked: cam.presetVM.go(modelData.index) }
                    ActionButton { text: modelData.set ? "Overwrite" : "Save"; variant: "secondary"; enabled: cam.connectionVM.connected; onClicked: cam.presetVM.save(modelData.index) }
                    ActionButton { text: "Clear"; variant: "ghost"; enabled: modelData.set; onClicked: cam.presetVM.clear(modelData.index) }
                }
            }
        }
    }
}
