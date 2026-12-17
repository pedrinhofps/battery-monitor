import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import "../bridge"
import "Devices.js" as Devices

PlasmoidItem {
    id: root
    readonly property bool pt: Monitor.language.startsWith("pt")
    readonly property var shown: Devices.selected(Monitor.cards, Plasmoid.configuration)
    readonly property string message: Monitor.status === "offline" ?
        (pt ? "Serviço indisponível" : "Service unavailable") : Monitor.status === "loading" ?
        (pt ? "Carregando…" : "Loading…") : Plasmoid.configuration.manual && !Plasmoid.configuration.selectedIds.length ?
        (pt ? "Nenhum dispositivo selecionado" : "No devices selected") :
        (pt ? "Nenhuma leitura disponível" : "No readings available")
    preferredRepresentation: Plasmoid.formFactor === PlasmaCore.Types.Planar ? fullRepresentation : compactRepresentation
    toolTipMainText: "Battery Monitor"
    toolTipTextFormat: Text.PlainText
    toolTipSubText: shown.length ? Devices.tooltip(shown, pt) : message
    compactRepresentation: Panel {
        pt: root.pt
        cards: root.shown
        status: Monitor.status
        config: Plasmoid.configuration
        vertical: Plasmoid.formFactor === PlasmaCore.Types.Vertical
        Accessible.name: root.toolTipMainText + " " + root.toolTipSubText
        onClicked: root.expanded = !root.expanded
    }
    fullRepresentation: PopupView {
        cards: root.shown
        pt: root.pt
        emptyMessage: root.message
        onConfigure: Plasmoid.internalAction("configure")?.trigger()
    }
}
