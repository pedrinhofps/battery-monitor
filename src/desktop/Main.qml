import "Devices.js" as Devices
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Window {
    id: win
    width: client.simulated ? 946 : 868
    height: 652
    minimumWidth: 480
    minimumHeight: 380
    visible: true
    onClosing: if (client.general.close === "quit") client.stopMonitoring()
    title: client.simulated ? qsTr("Battery Monitor — Demo") : "Battery Monitor " + Qt.application.version
    color: colors.base
    readonly property bool compact: width < 780
    readonly property bool narrow: width < 600
    property int page: initialPage === "widget" ? 1 : initialPage === "notifications" ? 2 : ["settings","customize"].includes(initialPage) ? 3 : 0
    property bool customize: initialPage === "customize"
    function changeTheme(mode) {
        if (initialTheme || !client.revision) colors.mode = mode
        if (client.revision) client.edit(client.revision, "", {theme: mode})
    }
    function warn(message) { warning.text = message; warning.open() }
    ToolTip { id: warning; width: Math.min(implicitWidth, win.width - 32); timeout: 4500; x: (win.width-width)/2; y: win.height-height-24 }
    Connections {
        target: client
        function onFailed(reason) {
            win.warn(reason === "conflict" ? qsTr("Settings changed elsewhere. Try again.") : qsTr("Could not save settings."))
        }
    }
    Tokens { id: colors }
    Rectangle {
        id: rail
        width: win.compact ? 72 : 223
        height: parent.height
        color: colors.side
        Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: colors.line }
        Row {
            x: win.compact ? 18 : 22
            y: 28
            spacing: 10
            Rectangle {
                width: 36; height: 36; radius: 11
                color: "#35b58c"
                Glyph { anchors.centerIn: parent; width: 24; kind: "logo"; ink: "#102d25" }
            }
            Text {
                visible: !win.compact
                anchors.verticalCenter: parent.verticalCenter
                text: "Battery Monitor"
                color: colors.text
                font.pixelSize: 17
                font.bold: true
                font.letterSpacing: -0.45
            }
        }
        Column {
            y: 100
            x: 13
            width: parent.width-26
            spacing: 6
            Repeater {
                model: [qsTr("Devices"),qsTr("KDE widget"),qsTr("Notifications"),qsTr("Settings")]
                delegate: Rectangle {
                    required property int index
                    required property string modelData
                    width: parent.width
                    height: 44
                    radius: 10
                    color: index === win.page ? colors.selected : navHover.hovered ? colors.track : "transparent"
                    Accessible.name: modelData
                    Accessible.role: Accessible.Button
                    activeFocusOnTab: true
                    border.color: activeFocus ? colors.green : "transparent"
                    function activate() { win.page = index; win.customize = false }
                    Keys.onSpacePressed: activate()
                    Keys.onReturnPressed: activate()
                    Keys.onEnterPressed: activate()
                    Accessible.onPressAction: activate()
                    TapHandler { onTapped: parent.activate() }
                    Glyph {
                        anchors.verticalCenter: parent.verticalCenter
                        x: 13
                        width: 20
                        ink: index === win.page ? colors.green : colors.subtle
                        kind: ["devices","widget","bell","settings"][index]
                    }
                    Text {
                        visible: !win.compact
                        x: 44
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData
                        font.pixelSize: 14
                        font.weight: index === win.page ? Font.DemiBold : Font.Normal
                        color: index === win.page ? colors.green : colors.subtle
                    }
                    HoverHandler { id: navHover }
                    ToolTip.visible: win.compact && (navHover.hovered || activeFocus)
                    ToolTip.text: modelData
                }
            }
        }
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 23
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width - (win.compact ? 28 : 40)
            height: 42
            color: colors.base
            radius: 11
            border.color: colors.line
            Row {
                anchors.centerIn: parent
                Repeater {
                    model: win.compact ? [colors.mode] : ["light", "dark", "system"]
                    delegate: AbstractButton {
                        id: theme
                        required property string modelData
                        width: win.compact ? 36 : 58
                        height: 34
                        readonly property string label: modelData === "system" ? qsTr("System theme") :
                                                       modelData === "light" ? qsTr("Light theme") : qsTr("Dark theme")
                        Accessible.name: label
                        ToolTip.visible: hovered || visualFocus
                        ToolTip.text: label
                        onClicked: win.changeTheme(win.compact ? (modelData === "system" ? "light" : modelData === "light" ? "dark" : "system") : modelData)
                        background: Rectangle {
                            radius: 8
                            color: colors.mode === theme.modelData ? colors.selected : theme.hovered ? colors.track : "transparent"
                            border.color: theme.activeFocus ? colors.green : "transparent"
                        }
                        Glyph { anchors.centerIn: parent; width: 18; ink: colors.mode === theme.modelData ? colors.green : colors.muted; kind: theme.modelData }
                    }
                }
            }
        }
    }
    Item {
        anchors.left: rail.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: win.narrow ? 15 : 32
        Text {
            id: title
            width: parent.width - statusRow.width - 12
            elide: Text.ElideRight
            text: win.page === 0 ? qsTr("My devices") : win.page === 1 ? qsTr("KDE widget") : win.page === 2 ? qsTr("Notifications") : qsTr("Settings")
            color: colors.text
            font.pixelSize: win.narrow ? 22 : 29
            font.weight: Font.DemiBold
            font.letterSpacing: -0.7
        }
        Row {
            id: statusRow
            anchors.right: parent.right
            anchors.verticalCenter: title.verticalCenter
            spacing: 8
            Rectangle {
                width: 8; height: 8; radius: 4
                anchors.verticalCenter: parent.verticalCenter
                color: client.status === "ready" ? colors.fill : colors.amber
            }
            Text {
                color: colors.muted
                font.pixelSize: 13
                text: client.status === "loading" ? qsTr("Connecting") : client.status !== "ready" ? qsTr("Offline") :
                      client.simulated ? qsTr("Demo data") : qsTr("Service active")
            }
        }
        ListView {
            id: list
            visible: win.page === 0
            anchors.top: title.bottom
            anchors.topMargin: win.narrow ? 16 : 25
            anchors.bottom: parent.bottom
            width: parent.width
            spacing: colors.gap
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            activeFocusOnTab: count > 0
            keyNavigationEnabled: true
            model: Devices.groups(client.cards)
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: DeviceCard {
                required property var modelData
                dataMap: modelData
                tones: colors
                border.color: list.activeFocus && ListView.isCurrentItem ? colors.green : colors.line
                width: list.width - (list.contentHeight > list.height ? 12 : 0)
            }
        }
        Loader {
            anchors.fill: list
            active: win.page > 1 && !!client.revision
            sourceComponent: Preferences { tones: colors; windowRoot: win }
        }
        Loader {
            anchors.fill: list
            active: win.page === 1
            sourceComponent: WidgetPage {
                tones: colors
                onCustomize: { win.page = 3; win.customize = true }
            }
        }
        Column {
            anchors.centerIn: list
            width: Math.min(390,list.width)
            spacing: 12
            visible: win.page !== 1 && (!client.revision || list.visible) && list.count === 0
            Rectangle {
                width: 66; height: 66; radius: 21
                color: colors.card
                anchors.horizontalCenter: parent.horizontalCenter
                Glyph { anchors.centerIn: parent; width: 32; ink: colors.muted; kind: client.status === "offline" ? "offline" : "battery" }
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                font.pixelSize: 20
                font.weight: Font.DemiBold
                color: colors.text
                text: client.status === "offline" ? qsTr("Service unavailable") :
                      client.status === "loading" ? qsTr("Loading devices…") : qsTr("No battery readings")
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: colors.muted
                font.pixelSize: 14
                text: client.status === "offline" ? qsTr("Start the Battery Monitor service. This window will reconnect automatically.") :
                      client.status === "loading" ? "" : client.reason === "sleeping" ? qsTr("Your device is sleeping.") :
                      client.reason === "error" ? qsTr("No reply from the device. Monitoring will continue.") :
                      client.reason === "absent" ? qsTr("No compatible device is connected.") :
                      qsTr("Devices appear here when a battery reading is available.")
            }
            Button {
                visible: client.status === "offline" && !client.simulated
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Start monitoring")
                onClicked: if (!client.startMonitoring()) win.warn(qsTr("Could not start the service."))
            }
        }
    }
}
