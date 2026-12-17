import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kcmutils as KCM
import org.kde.kirigami as K
import "../bridge"
import "Devices.js" as Devices

KCM.SimpleKCM {
    id: page
    property bool cfg_popupOnly
    property bool cfg_showIcons
    property bool cfg_showPercent
    property bool cfg_showBars
    property bool cfg_dense
    property bool cfg_manual
    property var cfg_selectedIds: []
    property var cfg_customOrder: []
    readonly property bool pt: Monitor.language.startsWith("pt")
    readonly property var devices: Devices.choices(Monitor.known, cfg_customOrder)
    function move(index, offset) {
        const ids = devices.map(d => d.id)
        ids.splice(index + offset, 0, ids.splice(index, 1)[0])
        cfg_customOrder = ids
    }
    ColumnLayout {
        spacing: K.Units.smallSpacing
        K.Heading { level: 3; text: page.pt ? "Exibição" : "Display" }
        Controls.ComboBox {
            model: page.pt ? ["Direto no painel", "Ícone com lista expansível"] : ["Inline in panel", "Icon with popup"]
            Accessible.name: page.pt ? "Exibição" : "Display"
            currentIndex: page.cfg_popupOnly ? 1 : 0
            onActivated: page.cfg_popupOnly = currentIndex === 1
        }
        Flow {
            Layout.fillWidth: true
            enabled: !page.cfg_popupOnly
            Controls.CheckBox {
                text: page.pt ? "Ícones" : "Icons"
                checked: page.cfg_showIcons
                onToggled: page.cfg_showIcons = checked
            }
            Controls.CheckBox {
                text: page.pt ? "Porcentagens" : "Percentages"
                checked: page.cfg_showPercent
                onToggled: page.cfg_showPercent = checked
            }
            Controls.CheckBox {
                text: page.pt ? "Barras" : "Bars"
                checked: page.cfg_showBars
                onToggled: page.cfg_showBars = checked
            }
            Controls.CheckBox {
                text: page.pt ? "Espaçamento reduzido" : "Compact spacing"
                checked: page.cfg_dense
                onToggled: page.cfg_dense = checked
            }
        }
        K.Separator { Layout.fillWidth: true }
        K.Heading { level: 3; text: page.pt ? "Dispositivos" : "Devices" }
        Controls.CheckBox {
            text: page.pt ? "Selecionar manualmente" : "Select manually"
            checked: page.cfg_manual
            onToggled: page.cfg_manual = checked
        }
        Controls.Label {
            visible: !page.devices.length
            text: page.pt ? "Nenhum dispositivo conhecido disponível." : "No known devices available."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Repeater {
            model: page.devices
            delegate: ColumnLayout {
                id: group
                required property int index
                required property var modelData
                Layout.fillWidth: true
                Repeater {
                    model: [group.modelData].concat(group.modelData.children)
                    delegate: RowLayout {
                        id: row
                        required property int index
                        required property var modelData
                        readonly property string label: modelData.name || (modelData.Component ?
                            Devices.partName(modelData, page.pt) : modelData.original)
                        Layout.fillWidth: true
                        Layout.leftMargin: index ? K.Units.gridUnit * 1.5 : 0
                        Controls.CheckBox {
                            enabled: page.cfg_manual
                            Accessible.name: row.label
                            checked: !page.cfg_manual || page.cfg_selectedIds.includes(group.modelData.id) ||
                                page.cfg_selectedIds.includes(row.modelData.id)
                            onToggled: page.cfg_selectedIds = Devices.toggle(page.cfg_selectedIds,
                                group.modelData, row.modelData.id, checked)
                        }
                        Controls.Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: row.label
                            elide: Text.ElideRight
                        }
                        Controls.ToolButton {
                            visible: !row.index
                            icon.name: "go-up"
                            enabled: group.index > 0
                            Accessible.name: page.pt ? "Mover para cima" : "Move up"
                            Controls.ToolTip.visible: hovered || visualFocus
                            Controls.ToolTip.text: Accessible.name
                            onClicked: page.move(group.index, -1)
                        }
                        Controls.ToolButton {
                            visible: !row.index
                            icon.name: "go-down"
                            enabled: group.index < page.devices.length - 1
                            Accessible.name: page.pt ? "Mover para baixo" : "Move down"
                            Controls.ToolTip.visible: hovered || visualFocus
                            Controls.ToolTip.text: Accessible.name
                            onClicked: page.move(group.index, 1)
                        }
                    }
                }
            }
        }
        Controls.Button {
            enabled: page.cfg_customOrder.length > 0
            text: page.pt ? "Usar ordem global" : "Use global order"
            onClicked: page.cfg_customOrder = []
        }
        Controls.Button {
            text: page.pt ? "Restaurar padrões" : "Restore defaults"
            icon.name: "edit-reset"
            onClicked: {
                page.cfg_showIcons = page.cfg_showPercent = true
                page.cfg_popupOnly = page.cfg_showBars = page.cfg_dense = page.cfg_manual = false
                page.cfg_selectedIds = []
                page.cfg_customOrder = []
            }
        }
    }
}
