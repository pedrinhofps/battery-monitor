import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as K
import "Devices.js" as Devices

Controls.AbstractButton {
    id: panel
    property bool pt: false
    required property var cards
    required property var config
    required property bool vertical
    required property string status
    readonly property var sets: Devices.groups(cards)
    readonly property bool single: config.popupOnly || !cards.length ||
        !(config.showIcons || config.showPercent || config.showBars)
    readonly property real thickness: Math.max(1, vertical ? width : height)
    readonly property real iconSize: Math.min(K.Units.iconSizes.medium, thickness * 0.78)
    readonly property real gap: config.dense ? 5 : K.Units.smallSpacing * 3
    implicitWidth: vertical ? K.Units.iconSizes.medium : single ? iconSize + 4 : grid.implicitWidth + 4
    implicitHeight: !vertical ? K.Units.iconSizes.medium : single ? iconSize + 4 : grid.implicitHeight + 4
    Layout.minimumWidth: vertical ? 0 : implicitWidth
    Layout.minimumHeight: vertical ? implicitHeight : 0
    Layout.maximumWidth: vertical ? Infinity : implicitWidth
    Layout.maximumHeight: vertical ? implicitHeight : Infinity
    padding: 0
    background: Rectangle {
        radius: K.Units.smallSpacing
        color: panel.hovered ? Qt.alpha(K.Theme.textColor, 0.09) : "transparent"
        border.color: panel.visualFocus ? K.Theme.highlightColor : "transparent"
    }
    contentItem: Item {
        Glyph {
            anchors.centerIn: parent
            visible: panel.single
            width: panel.iconSize
            kind: panel.status === "offline" ? "offline" : !panel.cards.length ? "devices" : "battery"
            ink: K.Theme.textColor
        }
        Grid {
            id: grid
            anchors.centerIn: parent
            horizontalItemAlignment: Grid.AlignHCenter
            verticalItemAlignment: Grid.AlignVCenter
            spacing: panel.gap
            columns: panel.vertical ? 1 : Math.max(1, panel.sets.length)
            Repeater {
                model: panel.single ? [] : panel.sets
                delegate: Grid {
                    id: cluster
                    required property var modelData
                    readonly property bool grouped: !!modelData.Parts
                    columns: panel.vertical ? 1 : 4
                    spacing: panel.config.dense ? 3 : 6
                    horizontalItemAlignment: Grid.AlignHCenter
                    verticalItemAlignment: Grid.AlignVCenter
                    DeviceIcon {
                        visible: cluster.grouped && panel.config.showIcons
                        width: panel.iconSize
                        height: width
                        device: cluster.modelData
                        ink: K.Theme.textColor
                    }
                    Repeater {
                        model: cluster.modelData.Parts || [cluster.modelData]
                        delegate: Column {
                            id: cell
                            required property var modelData
                            readonly property string initial: Devices.initial(modelData, panel.pt)
                            readonly property bool stale: modelData.Availability === "stale"
                            readonly property bool charging: modelData.Availability === "current" && Devices.displayCharge(modelData) === "charging"
                            readonly property bool barOnly: !panel.config.showIcons && !panel.config.showPercent
                            readonly property real span: panel.vertical ? Math.max(1, panel.thickness - 3) :
                                Math.max(row.implicitWidth, barOnly ? panel.iconSize * 1.5 : 0)
                            spacing: 1
                            width: span
                            Grid {
                                id: row
                                anchors.horizontalCenter: parent.horizontalCenter
                                columns: panel.vertical ? 1 : 3
                                horizontalItemAlignment: Grid.AlignHCenter
                                verticalItemAlignment: Grid.AlignVCenter
                                spacing: panel.vertical ? 1 : 3
                                DeviceIcon {
                                    visible: panel.config.showIcons && !cluster.grouped
                                    width: panel.iconSize
                                    height: width
                                    device: cell.modelData
                                    ink: K.Theme.textColor
                                }
                                Row {
                                    visible: !!cell.initial && !cell.barOnly
                                    spacing: 1
                                    Controls.Label {
                                        text: cell.initial
                                        font.bold: true
                                        font.pixelSize: Math.max(9, Math.min(11, panel.iconSize * 0.55))
                                        color: Qt.alpha(K.Theme.textColor, 0.78)
                                    }
                                    Glyph {
                                        visible: panel.vertical && cell.charging
                                        kind: "logo"; width: 12; ink: K.Theme.textColor
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                }
                                Controls.Label {
                                    visible: panel.config.showPercent
                                    text: Devices.percent(cell.modelData)
                                    font.bold: true
                                    font.pixelSize: Math.max(8, Math.min(K.Theme.defaultFont.pixelSize > 0 ? K.Theme.defaultFont.pixelSize : 14,
                                        panel.vertical ? cell.span / 3.2 : panel.thickness * 0.54))
                                    width: panel.vertical ? cell.span : implicitWidth
                                    horizontalAlignment: Text.AlignHCenter
                                    fontSizeMode: Text.HorizontalFit
                                    minimumPixelSize: 6
                                    color: K.Theme.textColor
                                }
                                Glyph {
                                    visible: (cell.charging && !(panel.vertical && cell.initial && !cell.barOnly)) || (cell.stale && !panel.config.showPercent) ||
                                        (cell.modelData.Availability === "unavailable" && !panel.config.showPercent)
                                    kind: cell.charging ? "logo" : cell.stale ? "clock" : "offline"
                                    width: Math.min(14, panel.iconSize * 0.62)
                                    ink: K.Theme.textColor
                                }
                            }
                            Meter {
                                visible: panel.config.showBars && cell.modelData.Availability !== "unavailable"
                                device: cell.modelData
                                width: cell.span
                                height: cell.barOnly ? 5 : 3
                            }
                        }
                    }
                }
            }
        }
    }
}
