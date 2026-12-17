import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as K
import "../bridge"
import "Devices.js" as Devices

ColumnLayout {
    id: popup
    required property var cards
    required property string emptyMessage
    required property bool pt
    signal configure()
    spacing: K.Units.smallSpacing
    Layout.minimumWidth: 16 * K.Units.gridUnit
    Layout.preferredWidth: 21 * K.Units.gridUnit
    Layout.minimumHeight: 10 * K.Units.gridUnit
    Layout.preferredHeight: Math.min(26 * K.Units.gridUnit, Math.max(Layout.minimumHeight,
        list.contentHeight + footer.implicitHeight + 4 * K.Units.gridUnit))
    K.Heading {
        Layout.margins: K.Units.smallSpacing
        level: 3
        text: "Battery Monitor"
    }
    K.Separator { Layout.fillWidth: true }
    ListView {
        id: list
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: Devices.groups(popup.cards)
        Controls.ScrollBar.vertical: Controls.ScrollBar {}
        activeFocusOnTab: count > 0
        keyNavigationEnabled: true
        highlight: Rectangle {
            visible: list.activeFocus
            color: Qt.alpha(K.Theme.highlightColor, 0.14)
            radius: K.Units.smallSpacing
        }
        Controls.Label {
            anchors.centerIn: parent
            visible: !list.count
            width: parent.width - 16
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            text: popup.emptyMessage
        }
        delegate: RowLayout {
            id: row
            required property var modelData
            readonly property bool grouped: !!modelData.Parts
            width: list.width - K.Units.smallSpacing * 3
            spacing: K.Units.smallSpacing * 2
            DeviceIcon {
                Layout.alignment: row.grouped ? Qt.AlignTop : Qt.AlignVCenter
                Layout.topMargin: row.grouped ? K.Units.smallSpacing * 2 : 0
                Layout.leftMargin: K.Units.smallSpacing
                Layout.preferredWidth: K.Units.iconSizes.medium
                Layout.preferredHeight: K.Units.iconSizes.medium
                device: row.modelData
                ink: K.Theme.textColor
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.topMargin: K.Units.smallSpacing * 2
                Layout.bottomMargin: K.Units.smallSpacing * 2
                spacing: K.Units.smallSpacing
                RowLayout {
                    Controls.Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: row.modelData.Name
                        elide: Text.ElideRight
                        font.bold: true
                        HoverHandler { id: hover }
                        Controls.ToolTip.visible: truncated && hover.hovered
                        Controls.ToolTip.text: text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                    }
                    Controls.Label { visible: !row.grouped; text: row.grouped ? "" : Devices.percent(row.modelData); font.bold: true }
                }
                Meter { Layout.fillWidth: true; visible: !row.grouped && row.modelData.Availability !== "unavailable"; implicitHeight: 5; device: row.modelData }
                Controls.Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font: K.Theme.smallFont
                    text: row.grouped ? "Bluetooth" : Devices.detail(row.modelData, popup.pt)
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: K.Units.smallSpacing
                    visible: row.grouped
                    uniformCellSizes: true
                    spacing: K.Units.smallSpacing * 2
                    Repeater {
                        model: row.modelData.Parts || []
                        delegate: ColumnLayout {
                            id: part
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.alignment: Qt.AlignTop
                            spacing: 3
                            Controls.Label {
                                Layout.fillWidth: true
                                text: Devices.partName(part.modelData, popup.pt)
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font: K.Theme.smallFont
                            }
                            RowLayout {
                                spacing: 2
                                Controls.Label {
                                    text: Devices.percent(part.modelData)
                                    font.bold: true
                                }
                                Glyph {
                                    opacity: part.modelData.Availability === "current" && Devices.displayCharge(part.modelData) === "charging" ? 1 : 0
                                    kind: "logo"; Layout.preferredWidth: 13; Layout.preferredHeight: 13
                                    ink: K.Theme.textColor
                                }
                            }
                            Meter {
                                Layout.fillWidth: true
                                implicitHeight: 5
                                device: part.modelData
                            }
                            Controls.Label {
                                Layout.fillWidth: true
                                font: K.Theme.smallFont
                                wrapMode: Text.WordWrap
                                visible: text.length > 0
                                text: Devices.status(part.modelData, popup.pt)
                            }
                        }
                    }
                }
            }
        }
    }
    K.Separator { Layout.fillWidth: true }
    Controls.Label {
        id: error
        visible: false
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: popup.pt ? "Não foi possível abrir o aplicativo." : "Could not open the application."
    }
    RowLayout {
        id: footer
        Layout.margins: K.Units.smallSpacing
        Controls.Button {
            Layout.fillWidth: true
            text: popup.pt ? "Abrir Battery Monitor" : "Open Battery Monitor"
            icon.name: "window-new"
            onClicked: error.visible = !Monitor.openDesktop()
        }
        Controls.ToolButton {
            icon.name: "configure"
            Accessible.name: popup.pt ? "Configurar widget" : "Configure widget"
            Controls.ToolTip.text: Accessible.name
            Controls.ToolTip.visible: hovered || visualFocus
            onClicked: popup.configure()
        }
    }
}
