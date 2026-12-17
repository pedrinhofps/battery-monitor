import org.kde.plasma.configuration
import "../bridge"

ConfigModel {
    ConfigCategory {
        name: Monitor.language.startsWith("pt") ? "Painel e dispositivos" : "Panel and devices"
        icon: "preferences-desktop-display"
        source: "ConfigGeneral.qml"
    }
}
