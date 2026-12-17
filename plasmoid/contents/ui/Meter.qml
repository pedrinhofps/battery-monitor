import QtQuick
import org.kde.kirigami as K

Rectangle {
    id: meter
    required property var device
    readonly property var prefs: device.prefs || ({})
    readonly property int level: device.Level ?? 0
    readonly property bool dark: K.Theme.backgroundColor.hslLightness < 0.5
    readonly property color tone: device.Availability !== "current" ? K.Theme.disabledTextColor :
        prefs.mode === "fixed" ? prefs.color :
        prefs.mode === "gradient" ? Qt.hsla(level / 300, 0.66, dark ? 0.59 : 0.4, 1) :
        level <= (prefs.critical ?? 5) ? K.Theme.negativeTextColor :
        level <= (prefs.low ?? 15) ? K.Theme.neutralTextColor : K.Theme.positiveTextColor
    color: Qt.alpha(K.Theme.textColor, 0.18)
    radius: height / 2
    Rectangle {
        width: parent.width * meter.level / 100
        height: parent.height
        radius: parent.radius
        color: meter.tone
        border.width: meter.prefs.mode === "fixed" ? 1 : 0
        border.color: Qt.alpha(K.Theme.textColor, 0.45)
    }
}
