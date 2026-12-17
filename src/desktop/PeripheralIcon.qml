import QtQuick

Item {
    id: root
    required property string choice
    required property string fallback
    required property color ink
    property string deviceId: ""
    readonly property var style: icons.styles[deviceId] || ({})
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
        source: root.solid ? icons.solidSource(root.kind,root.tint,Math.max(1,Math.ceil(width*Screen.devicePixelRatio)))
                           : icons.source(root.choice)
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
