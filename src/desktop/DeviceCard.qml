import "Devices.js" as Devices
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic as Controls

Rectangle {
    id: card
    required property var dataMap
    required property Tokens tones
    readonly property var charge: Devices.displayCharge(dataMap)
    readonly property bool stale: dataMap.Availability === "stale"
    readonly property var prefs: dataMap.prefs || ({})
    readonly property bool unavailable: dataMap.Availability === "unavailable"
    readonly property int pct: dataMap.Level ?? 0
    readonly property bool low: pct <= (prefs.low ?? 15)
    readonly property bool critical: pct <= (prefs.critical ?? 5)
    readonly property color barColor: stale ? tones.muted : prefs.mode === "fixed" ? prefs.color :
        prefs.mode === "gradient" ? Qt.hsla(pct / 300, 0.66, tones.dark ? 0.59 : 0.4, 1) : low ? tone : tones.fill
    readonly property color tone: stale || unavailable ? tones.muted : critical ? tones.red : low ? tones.amber : tones.green
    readonly property bool small: width < 505
    readonly property var parts: dataMap.Parts || []
    readonly property bool grouped: parts.length > 0
    height: grouped ? content.implicitHeight + (small ? 30 : 44) : (small ? 131 : 114) + (stale ? 21 : 0)
    radius: tones.radius
    color: tones.card
    border.width: 1
    border.color: tones.line
    RowLayout {
        id: content
        anchors.fill: parent
        anchors.margins: card.small ? 15 : card.tones.inset
        spacing: card.small ? 13 : 18
        Rectangle {
            Layout.preferredWidth: card.small ? 42 : 52
            Layout.preferredHeight: width
            Layout.alignment: card.grouped ? Qt.AlignTop : Qt.AlignVCenter
            radius: 14
            color: card.tones.dark ? "#2e3139" : "#eef1f6"
            PeripheralIcon { anchors.centerIn: parent; width: card.small ? 26 : 32; height: width
                deviceId: card.dataMap.Id || card.prefs.id || ""; choice: card.prefs.icon || "auto"; fallback: card.dataMap.Kind || "device"; ink: card.tones.text }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    text: card.dataMap.Name || qsTr("Peripheral")
                    textFormat: Text.PlainText
                    font.pixelSize: card.small ? 16 : 18
                    font.weight: Font.DemiBold
                    color: card.tones.text
                    elide: Text.ElideRight
                    HoverHandler { id: nameHover }
                    Controls.ToolTip.visible: truncated && nameHover.hovered
                    Controls.ToolTip.text: text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                }
                Glyph { visible: card.charge === "charging" && !card.stale && !card.unavailable; kind: "logo"; ink: card.tone; width: 19 }
                Text {
                    visible: !card.grouped
                    text: card.unavailable ? "—" : (card.stale ? qsTr("Last") + "  " : "") + card.pct + "%"
                    font.pixelSize: card.stale ? 16 : 22
                    font.weight: Font.DemiBold
                    color: card.tone
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 5
                Glyph { width: 15; kind: card.dataMap.Transport === "system" ? "device" : card.dataMap.Transport; ink: card.tones.muted }
                Text {
                    Layout.fillWidth: true
                    color: card.tones.muted
                    font.pixelSize: 13
                    wrapMode: Text.WordWrap
                    text: {
                        const d = card.dataMap
                        let parts = [d.Transport === "wireless" ? qsTr("2.4 GHz wireless") : d.Transport === "usb" ? "USB" : d.Transport === "bluetooth" ? "Bluetooth" : qsTr("System")]
                        if (card.unavailable && d.Connection !== "sleeping" && (!d.Fault || d.Fault === "none")) {
                            parts.push(d.Connection === "absent" ? qsTr("Disconnected") : qsTr("Unavailable"))
                            return parts.join("  ·  ")
                        }
                        if (d.Connection === "sleeping") parts.push(qsTr("Sleeping"))
                        else if (d.Fault && d.Fault !== "none") parts.push(d.Fault === "timeout" ? qsTr("Timeout") : qsTr("Communication error"))
                        else if (!card.stale && !card.unavailable && card.charge === "charging") parts.push(qsTr("Charging"))
                        else if (!card.stale && card.charge === "not_charging") parts.push(qsTr("Not charging"))
                        else if (!card.stale && card.charge === "full") parts.push(qsTr("Fully charged"))
                        return parts.join("  ·  ")
                    }
                }
                Text {
                    visible: !card.grouped && !card.unavailable && !card.stale && card.low
                    text: card.critical ? qsTr("Critical") : qsTr("Low")
                    color: card.tone
                    font.pixelSize: 13
                    font.weight: Font.Medium
                }
            }
            Text {
                visible: card.stale
                text: qsTr("Outdated · %1 s ago").arg(Math.max(0, Math.floor((client.nowMs - (card.dataMap.LastValidMs || client.nowMs)) / 1000)))
                font.pixelSize: 13
                color: card.tones.amber
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: card.small ? 7 : 11
                visible: card.grouped
                spacing: card.small ? 12 : 24
                uniformCellSizes: true
                Repeater {
                    model: card.parts
                    delegate: ColumnLayout {
                        id: part
                        required property var modelData
                        readonly property var prefs: modelData.prefs || ({})
                        readonly property bool live: modelData.Availability === "current"
                        readonly property var charge: Devices.displayCharge(dataMap)
    readonly property bool stale: modelData.Availability === "stale"
                        readonly property bool low: live && modelData.Level <= (prefs.low ?? 15)
                        readonly property bool critical: live && modelData.Level <= (prefs.critical ?? 5)
                        readonly property color tone: !live ? card.tones.muted :
                            critical ? card.tones.red : low ? card.tones.amber : card.tones.green
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.alignment: Qt.AlignTop
                        spacing: 4
                        Text {
                            Layout.fillWidth: true
                            text: Devices.partName(part.modelData, client.language.startsWith("pt"))
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: card.tones.muted
                            font.pixelSize: 13
                        }
                        RowLayout {
                            spacing: 2
                            Text {
                                text: Devices.percent(part.modelData)
                                color: part.tone
                                font.pixelSize: card.small ? 18 : 21
                                font.weight: Font.DemiBold
                            }
                            Glyph {
                                visible: part.live && Devices.displayCharge(part.modelData) === "charging"
                                width: 15; kind: "logo"; ink: part.tone
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 3
                            height: 5; radius: 3
                            color: card.tones.track
                            Rectangle {
                                width: parent.width * (part.modelData.Level ?? 0) / 100
                                height: parent.height; radius: 3
                                color: !part.live ? card.tones.muted : part.prefs.mode === "fixed" ? part.prefs.color :
                                    part.prefs.mode === "gradient" ? Qt.hsla(part.modelData.Level / 300, 0.66, card.tones.dark ? 0.59 : 0.4, 1) :
                                    part.low ? part.tone : card.tones.fill
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: !part.live || part.low
                            wrapMode: Text.WordWrap
                            color: part.stale ? card.tones.amber : part.tone
                            font.pixelSize: 12
                            text: part.stale ? qsTr("Outdated · %1 s ago").arg(Math.max(0, Math.floor((client.nowMs - part.modelData.LastValidMs) / 1000))) :
                                !part.live ? qsTr("Unavailable") : part.critical ? qsTr("Critical") : qsTr("Low")
                        }
                    }
                }
            }
            Rectangle {
                Layout.fillWidth: true
                visible: !card.grouped && !card.unavailable
                Layout.topMargin: card.stale ? 1 : 7
                height: 6
                radius: 3
                color: card.tones.track
                Rectangle {
                    height: parent.height
                    width: parent.width * card.pct / 100
                    radius: 3
                    color: card.barColor
                    border.color: card.tones.muted; border.width: card.prefs.mode === "fixed" ? 1 : 0
                    Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutQuad } }
                }
            }
        }
    }
}
