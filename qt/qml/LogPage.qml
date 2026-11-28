// Activity Log — wide mono log panel + a compact STATUS panel, per the handoff.
import QtQuick
import QtQuick.Layouts
import Obsbot

RowLayout {
    id: root
    property var logModel
    spacing: Theme.s4

    GlassPanel {
        Layout.fillWidth: true
        Layout.fillHeight: true
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: Theme.s2
            RowLayout {
                Layout.fillWidth: true
                SectionLabel { text: "Activity Log" }
                Item { Layout.fillWidth: true }
                // Copy the whole log as plain text (each line is also mouse-
                // selectable in place).
                ActionButton {
                    text: "Copy"
                    variant: "ghost"
                    onClicked: {
                        var out = ""
                        for (var i = 0; i < root.logModel.count; ++i) {
                            var e = root.logModel.get(i)
                            out += e.ts + " " + e.kind.toUpperCase() + "  " + e.msg + "\n"
                        }
                        cam.systemVM.copyToClipboard(out)
                    }
                }
                ActionButton { text: "Rescan"; variant: "ghost"; onClicked: cam.connectionVM.rescan() }
            }
            LogView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                logModel: root.logModel
            }
        }
    }

    GlassPanel {
        Layout.preferredWidth: 300
        Layout.maximumWidth: 320
        Layout.fillHeight: true
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 6
            SectionLabel { text: "Status" }
            KeyValue { key: "product"; value: cam.connectionVM.connected ? cam.connectionVM.modelName : "—"; unknown: !cam.connectionVM.connected }
            KeyValue { key: "SN"; value: cam.connectionVM.connected ? cam.connectionVM.serialNumber : "—"; unknown: !cam.connectionVM.connected }
            KeyValue { key: "firmware"; value: cam.connectionVM.connected ? cam.connectionVM.firmwareVersion : "—"; unknown: !cam.connectionVM.connected }
            KeyValue { key: "mode"; value: cam.connectionVM.connected ? cam.connectionVM.connectionMode : "—"; unknown: !cam.connectionVM.connected }
            KeyValue {
                key: "run state"
                value: cam.connectionVM.connected ? (cam.connectionVM.runState === 1 ? "Active" : cam.connectionVM.runState === 2 ? "Sleep" : "Unknown") : "—"
                valueColor: cam.connectionVM.runState === 1 ? Theme.live : cam.connectionVM.runState === 2 ? Theme.degraded : Theme.dimmer
                unknown: !cam.connectionVM.connected
            }
            KeyValue { key: "zoom"; value: cam.ptzVM.zoomValid ? cam.ptzVM.zoom.toFixed(2) + "x" : "—"; unknown: !cam.ptzVM.zoomValid }
            KeyValue { key: "AI / track"; value: cam.connectionVM.connected ? (cam.trackingVM.aiTracking ? "Human tracking" : "Off") : "—"; unknown: !cam.connectionVM.connected }
            KeyValue { key: "video fps"; value: (cam.connectionVM.connected && cam.systemVM.streamFps > 0) ? cam.systemVM.streamFps + " fps" : "—"; unknown: !(cam.connectionVM.connected && cam.systemVM.streamFps > 0) }
            KeyValue { key: "resolution"; value: cam.connectionVM.connected ? "not reported by SDK" : "—"; unknown: true }
            Item { Layout.fillHeight: true }
        }
    }
}
