import QtQuick

QtObject {
    property string mode: initialTheme || client.general.theme || "system"
    readonly property bool dark: mode === "dark" || (mode !== "light" && Qt.styleHints.colorScheme !== Qt.Light)
    readonly property color base: dark ? "#141519" : "#f5f6f8"
    readonly property color side: dark ? "#191b20" : "#ffffff"
    readonly property color card: dark ? "#202228" : "#ffffff"
    readonly property color line: dark ? "#2c2f36" : "#dfe3e9"
    readonly property color track: dark ? "#363941" : "#e8ebee"
    readonly property color text: dark ? "#f4f5f7" : "#191f2a"
    readonly property color muted: dark ? "#acb2be" : "#555f70"
    readonly property color subtle: dark ? "#939ba9" : "#677183"
    readonly property color green: dark ? "#56d4a9" : "#087856"
    readonly property color fill: dark ? "#39bc91" : "#15976f"
    readonly property color selected: dark ? "#203831" : "#e2f5ee"
    readonly property color amber: dark ? "#f0b75e" : "#965a00"
    readonly property color red: dark ? "#ff8086" : "#c02f42"
    readonly property int radius: 15
    readonly property int gap: 12
    readonly property int inset: 22
}
