import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Dialogs

ScrollView {
    id: view
    required property Tokens tones
    required property var windowRoot
    readonly property bool alerts: windowRoot.page === 2
    readonly property bool individual: alerts || windowRoot.customize
    readonly property var entries: alerts ? client.known.filter(d => !d.group) :
        client.known.filter(d => !d.parent).concat(client.known.filter(d => !!d.parent))
    readonly property int topCount: entries.filter(d => !d.parent).length
    property string selected: ""
    readonly property var iconStyle: icons.styles[device.id || ""] || ({})
    readonly property bool solid: iconStyle.collection === "solid"
    function styleEdit(patch) {
        if (!icons.setStyle(device.id, patch ? Object.assign({}, iconStyle, patch) : {}))
            windowRoot.warn(qsTr("Could not save icon appearance."))
    }
    Component.onCompleted: selected = device.id || ""
    readonly property int position: Math.max(0, view.entries.findIndex(item => item.id === selected))
    readonly property var device: view.entries[position] || ({})
    readonly property var general: client.general
    function edit(patch) { client.edit(client.revision, device.id, patch) }
    function globalEdit(patch) { client.edit(client.revision, "", patch) }
    clip: true
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    palette.window: tones.card
    palette.windowText: tones.text
    palette.text: tones.text
    palette.base: tones.base
    palette.button: tones.track
    palette.buttonText: tones.text
    palette.highlight: tones.green
    palette.highlightedText: tones.base
    palette.placeholderText: tones.muted
    palette.dark: tones.muted
    palette.brightText: tones.green
    component ActionButton: Button {
        id: action
        font.pixelSize: 14
        ToolTip.visible: (hovered || visualFocus) && !!Accessible.name && text !== Accessible.name
        ToolTip.text: Accessible.name
        horizontalPadding: 13
        opacity: enabled ? 1 : 0.45
        background: Rectangle {
            implicitWidth: 40; implicitHeight: 38; radius: 9
            color: action.highlighted ? view.tones.selected : action.hovered ? view.tones.track : view.tones.card
            border.color: action.visualFocus ? view.tones.green : view.tones.line
        }
    }
    component Choice: ComboBox {
        id: choice
        font.pixelSize: 14
        background: Rectangle {
            implicitWidth: Math.min(226,view.width * 0.55); implicitHeight: 40; radius: 9
            color: view.tones.card
            border.color: choice.activeFocus ? view.tones.green : view.tones.line
        }
    }
    component Panel: ColumnLayout {
        Layout.fillWidth: true
        spacing: 12
    }
    component Caption: Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: view.tones.muted
        font.pixelSize: 14
        textFormat: Text.PlainText
    }
    component Input: TextField {
        id: input
        font.pixelSize: 14
        background: Rectangle {
            implicitHeight: 40; implicitWidth: 145; radius: 9
            color: view.tones.card
            border.color: input.activeFocus ? view.tones.green : view.tones.line
        }
    }
    component Option: RowLayout {
        required property string title
        default property alias childrenList: field.data
        Layout.fillWidth: true
        Caption { id: caption; text: parent.title }
        RowLayout {
            id: field
            Component.onCompleted: if (children.length === 1) children[0].Accessible.name = Qt.binding(() => caption.text)
        }
    }
    component Toggle: Switch {
        id: toggle
        font.pixelSize: 14
        indicator: Rectangle {
            implicitWidth: 40; implicitHeight: 22; radius: 11
            y: (toggle.height-height)/2; x: toggle.leftPadding
            color: toggle.checked ? view.tones.fill : view.tones.track
            border.color: toggle.visualFocus ? view.tones.text : "transparent"
            Rectangle {
                width: 16; height: 16; radius: 8; y: 3
                x: toggle.checked ? 21 : 3
                color: toggle.checked ? "#ffffff" : view.tones.muted
            }
        }
        required property string key
        property bool perDevice: false
        Layout.fillWidth: true
        checked: key === "autostart" && !client.simulated ? client.autostartActive :
                     !!(perDevice ? view.device : view.general)[key]
        onClicked: {
            let patch = {}
            patch[key] = checked
            if (perDevice) view.edit(patch)
            else view.globalEdit(patch)
        }
    }
    ColumnLayout {
        width: view.availableWidth - 14
        spacing: 16
        RowLayout {
            visible: !view.alerts
            ActionButton { text: qsTr("General"); highlighted: !view.individual; onClicked: view.windowRoot.customize = false }
            ActionButton { text: qsTr("Customize devices"); highlighted: view.individual; onClicked: view.windowRoot.customize = true }
        }
        Panel {
            visible: !view.individual
            Option {
                title: qsTr("Theme")
                Choice {
                    model: [qsTr("Automatic"),qsTr("Light"),qsTr("Dark")]
                    currentIndex: ["system","light","dark"].indexOf(view.tones.mode)
                    onActivated: view.windowRoot.changeTheme(["system","light","dark"][currentIndex])
                }
            }
            Option {
                title: qsTr("Language")
                Choice {
                    model: ["English","Português (Brasil)"]
                    currentIndex: client.language.startsWith("pt") ? 1 : 0
                    onActivated: view.globalEdit({language: currentIndex ? "pt_BR" : "en"})
                }
            }
            Option {
                title: qsTr("On close")
                Choice {
                    model: [qsTr("Keep monitoring"),qsTr("Hide to tray"),qsTr("Stop monitoring")]
                    currentIndex: ["continue","hide","quit"].indexOf(view.general.close)
                    onActivated: view.globalEdit({close:["continue","hide","quit"][currentIndex]})
                }
            }
            Caption {
                text: view.general.close === "quit" ? qsTr("Closing stops monitoring for all clients.") :
                      qsTr("Reopen Battery Monitor from the launcher or run battery-monitor again.")
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: view.tones.line }
            Toggle { key: "autostart"; text: qsTr("Start monitoring at login") }
            Toggle { key: "tray"; text: qsTr("Always show tray icon") }
            Toggle { key: "showDisconnected"; text: qsTr("Show disconnected devices") }
        }
        Caption { visible: view.individual && !view.device.id; text: qsTr("Devices appear after their first battery reading.") }
        Panel {
            visible: view.individual && !!view.device.id
            RowLayout {
                Choice {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 80
                    model: view.entries.map((item,i) => (i+1) + "  ·  " + (item.name || item.original || item.id))
                    Accessible.name: qsTr("Device")
                    currentIndex: view.position
                    onActivated: view.selected = view.entries[currentIndex].id
                }
                ActionButton { visible: !view.alerts && !view.device.parent; text: "↑"; Accessible.name: qsTr("Move up"); enabled: view.position > 0
                    onClicked: { view.selected = view.device.id; view.edit({move: -1}) } }
                ActionButton { visible: !view.alerts && !view.device.parent; text: "↓"; Accessible.name: qsTr("Move down"); enabled: view.position+1 < view.topCount
                    onClicked: { view.selected = view.device.id; view.edit({move: 1}) } }
            }
            Panel {
                visible: !view.alerts
                DeviceCard {
                    Layout.fillWidth: true
                    tones: view.tones
                    dataMap: ({Name: nickname.text || view.device.original, Kind: view.device.group || view.device.parent ? "earbuds" : view.device.kind,
                        Transport: view.device.transport, Fault:"none", Level: view.device.group ? undefined : 68,
                        Parts: view.device.group ? [{Component:"left",Level:68,Availability:"current"},{Component:"right",Level:68,Availability:"current"}] : [],
                        prefs: Object.assign({},view.device,{color: hex.validColor ? hex.text : view.device.color || "#32b48e"})})
                }
                Caption { text: qsTr("Preview at 68% · %1").arg(view.device.original || "") }
                Option {
                    title: qsTr("Display name")
                    Input {
                        id: nickname
                        Layout.preferredWidth: Math.min(240,view.width * 0.5)
                        maximumLength: 80
                        placeholderText: view.device.original || ""
                        text: view.device.name || ""
                        onEditingFinished: if (view.device.id && text.trim() !== view.device.name) view.edit({name:text.trim()})
                    }
                }
                Option {
                    visible: !view.device.parent
                    title: qsTr("Icon collection")
                    Choice {
                        model: [qsTr("Outline"), qsTr("Solid")]
                        currentIndex: view.solid ? 1 : 0
                        onActivated: view.styleEdit({collection: currentIndex ? "solid" : "outline"})
                    }
                }
                Flow {
                    visible: !view.device.parent
                    Layout.fillWidth: true
                    spacing: 5
                    Repeater {
                        model: view.solid ? ["auto","mouse","headset","keyboard","earbuds","controller","microphone","speaker","battery"]
                                          : ["auto","mouse","headset","keyboard","gamepad","phone","speaker","device"]
                        delegate: ActionButton {
                            id: iconButton
                            required property string modelData
                            required property int index
                            width: 38; height: 36
                            highlighted: (view.solid ? view.iconStyle.icon || "auto" : view.device.icon) === modelData
                            Accessible.name: ({auto:qsTr("Automatic"),mouse:qsTr("Mouse"),headset:qsTr("Headset"),
                                keyboard:qsTr("Keyboard"),gamepad:qsTr("Gamepad"),controller:qsTr("Gamepad"),
                                earbuds:qsTr("Earbuds"),microphone:qsTr("Microphone"),phone:qsTr("Phone"),
                                speaker:qsTr("Speaker"),device:qsTr("Battery"),battery:qsTr("Battery")})[modelData]
                            readonly property color tint: highlighted ? view.tones.green : view.tones.text
                            Glyph { anchors.centerIn: parent; width: 20; visible: !view.solid || iconButton.index === 0
                                kind: iconButton.index === 0 ? "settings" : iconButton.modelData; ink: iconButton.tint }
                            Image { anchors.centerIn: parent; width: 22; height: width
                                source: view.solid && iconButton.index ? icons.solidSource(iconButton.modelData,iconButton.tint,44) : "" }
                            onClicked: view.solid ? view.styleEdit({icon:modelData}) : view.edit({icon:modelData})
                        }
                    }
                    ActionButton { visible: !view.solid; text: qsTr("Import PNG / SVG"); onClicked: picker.open() }
                }
                Option {
                    visible: !view.device.parent && (view.solid || !(view.device.icon || "").endsWith(".png"))
                    title: qsTr("Icon color")
                    Input {
                        id: iconHex
                        maximumLength: 7
                        Layout.preferredWidth: 105
                        placeholderText: qsTr("Automatic")
                        text: view.iconStyle.color || ""
                        onEditingFinished: {
                            if (text === "" || /^#[0-9a-fA-F]{6}$/.test(text)) {
                                if (text !== (view.iconStyle.color || "")) view.styleEdit({color:text})
                            } else view.windowRoot.warn(qsTr("Enter a color such as #32B48E."))
                            text = Qt.binding(() => view.iconStyle.color || "")
                        }
                    }
                }
                Option {
                    visible: !view.device.parent
                    title: qsTr("Icon opacity (%)")
                    SpinBox { from: 0; to: 100; editable: true; value: view.iconStyle.opacity ?? 100
                        onValueModified: view.styleEdit({opacity:value}) }
                }
                Option {
                    visible: !view.device.parent
                    title: qsTr("Icon size (%)")
                    SpinBox { from: 40; to: 100; editable: true; value: view.iconStyle.size ?? 100
                        onValueModified: view.styleEdit({size:value}) }
                }
                ActionButton { visible: !view.device.parent; text: qsTr("Restore icon appearance")
                    onClicked: view.styleEdit(null) }
                Option {
                    visible: !view.device.group
                    title: qsTr("Bar color")
                    Choice {
                        model: [qsTr("Thresholds"),qsTr("Gradient"),qsTr("Fixed")]
                        currentIndex: ["threshold","gradient","fixed"].indexOf(view.device.mode)
                        onActivated: view.edit({mode:["threshold","gradient","fixed"][currentIndex]})
                    }
                }
                Option {
                    visible: !view.device.group && view.device.mode === "fixed"
                    title: qsTr("Color (#RRGGBB)")
                    Input {
                        id: hex
                        readonly property bool validColor: /^#[0-9a-fA-F]{6}$/.test(text)
                        text: view.device.color || "#32b48e"
                        maximumLength: 7
                        onEditingFinished: {
                            if (!validColor) {
                                text = Qt.binding(() => view.device.color || "#32b48e")
                                view.windowRoot.warn(qsTr("Enter a color such as #32B48E."))
                            } else if (text !== view.device.color) view.edit({color:text})
                        }
                        color: validColor ? view.tones.text : view.tones.red
                    }
                }
                Option {
                    title: qsTr("When disconnected")
                    Choice {
                        model: [qsTr("Use general setting"),qsTr("Show"),qsTr("Hide")]
                        currentIndex: ["inherit","show","hide"].indexOf(view.device.visibility)
                        onActivated: view.edit({visibility:["inherit","show","hide"][currentIndex]})
                    }
                }
                Toggle {
                    visible: view.device.id === "usb:373b:12cc:0503:01"
                    perDevice: true
                    key: "keepLast"
                    text: qsTr("Keep last reading during timeouts")
                }
                ActionButton { text: qsTr("Restore device defaults"); onClicked: { view.styleEdit(null); view.edit({reset:true}) } }
            }
            Panel {
                visible: view.alerts
                RowLayout {
                    Toggle { perDevice: true; key: "notifyLow"; text: qsTr("Low battery") }
                    SpinBox { from: (view.device.critical ?? 5)+1; to: 100; value: view.device.low ?? 15
                        editable: true; onValueModified: view.edit({low:value}); Accessible.name: qsTr("Low battery") }
                    Label { text: "%" }
                }
                RowLayout {
                    Toggle { perDevice: true; key: "notifyCritical"; text: qsTr("Critical battery") }
                    SpinBox { from: 0; to: (view.device.low ?? 15)-1; value: view.device.critical ?? 5
                        editable: true; onValueModified: view.edit({critical:value}); Accessible.name: qsTr("Critical battery") }
                    Label { text: "%" }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: view.tones.line }
                Toggle { visible: !(view.device.id || "").includes("/"); perDevice: true; key: "connected"; text: qsTr("Connected") }
                Toggle { visible: !(view.device.id || "").includes("/"); perDevice: true; key: "disconnected"; text: qsTr("Disconnected") }
                Toggle { visible: !(view.device.id || "").includes("/"); perDevice: true; key: "full"; text: qsTr("Fully charged") }
                Caption { text: qsTr("Full charge requires explicit confirmation from the device. The first reading is silent.") }
            }
        }
    }
    FileDialog {
        id: picker
        nameFilters: ["PNG / SVG (*.png *.svg *.PNG *.SVG)"]
        onAccepted: {
            const file = icons.importFile(selectedFile)
            if (file) view.edit({icon:file})
            else view.windowRoot.warn(qsTr("Use a static PNG or simple SVG up to 1 MiB and 2048 px."))
        }
    }
}
