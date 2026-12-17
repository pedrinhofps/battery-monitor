import QtQuick
import "../bridge"

Item {
    id: root
    required property var device
    readonly property string choice: device.prefs?.icon || "auto"
    readonly property string fallback: device.Kind || "device"
    required property color ink
    readonly property string deviceId: device.Id || ""
    readonly property var style: Monitor.styles[deviceId] || ({})
    readonly property bool solid: style.collection === "solid"
    readonly property string kind: solid ? (style.icon && style.icon !== "auto" ? style.icon : fallback)
                                         : choice === "auto" || choice.endsWith(".png") ? fallback : choice
    readonly property color tint: style.color || ink
    readonly property real side: Math.min(width,height) * Math.max(0.4,Math.min(1, (style.size ?? 100)/100))
    opacity: Math.max(0, Math.min(1, (style.opacity ?? 100)/100))
    Image {
        id: custom
        anchors.centerIn: parent
        width: root.side; height: width
        source: root.solid ? Monitor.solidSource(root.kind,root.tint,Math.max(1,Math.ceil(width*Screen.devicePixelRatio)))
                           : Monitor.source(root.choice)
        fillMode: Image.PreserveAspectFit
    }
    Glyph {
        anchors.centerIn: parent
        width: root.side; height: width
        visible: custom.status !== Image.Ready
        kind: root.kind
        ink: root.tint
    }
}
