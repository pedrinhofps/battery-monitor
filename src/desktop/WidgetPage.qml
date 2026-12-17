import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

ScrollView {
    id: page
    required property Tokens tones
    signal customize()
    clip: true
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    component Copy: Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.pixelSize: 14
        color: page.tones.muted
    }
    ColumnLayout {
        width: page.availableWidth - 14
        spacing: 16
        Copy {
            text: widgetFound ? qsTr("Plasma 6 widget found") : qsTr("Widget not found in the Plasma data folders.")
            color: widgetFound ? page.tones.green : page.tones.amber
            font.weight: Font.DemiBold
        }
        Repeater {
            model: [qsTr("Inline in panel"), qsTr("Icon with popup")]
            delegate: Rectangle {
                id: tile
                required property int index
                required property string modelData
                Layout.fillWidth: true
                implicitHeight: contents.implicitHeight + 32
                color: page.tones.card
                radius: page.tones.radius
                border.color: page.tones.line
                ColumnLayout {
                    id: contents
                    x: 16; y: 16; width: parent.width - 32; spacing: 9
                    Copy { text: tile.modelData; font.pixelSize: 17; font.weight: Font.DemiBold; color: page.tones.text }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 40
                        color: page.tones.base
                        radius: 9
                        Row {
                            anchors.centerIn: parent
                            spacing: 14
                            Repeater {
                                model: tile.index ? ["battery"] : ["headset", "mouse"]
                                delegate: Row {
                                    required property string modelData
                                    required property int index
                                    spacing: 5
                                    Glyph { width: 22; kind: parent.modelData; ink: page.tones.text }
                                    Text {
                                        visible: !tile.index
                                        text: parent.index ? "35%" : "84%"
                                        font.pixelSize: 15
                                        anchors.verticalCenter: parent.verticalCenter
                                        color: page.tones.text
                                    }
                                }
                            }
                        }
                    }
                    Copy { text: tile.index ? qsTr("Click the battery icon to see names, charge levels and connection details.") :
                        qsTr("Show selected devices with icons, percentages or bars. Preview uses sample data.") }
                }
            }
        }
        Copy { text: qsTr("Enter panel edit mode, choose Add Widgets and search for Battery Monitor. Right-click the widget to configure its layout and device order.") }
        Button {
            enabled: !!client.revision
            text: qsTr("Customize devices")
            onClicked: page.customize()
            palette.buttonText: page.tones.green
            background: Rectangle {
                implicitHeight: 38
                radius: 9
                color: page.tones.selected
                border.color: parent.visualFocus ? page.tones.green : "transparent"
            }
        }
    }
}
