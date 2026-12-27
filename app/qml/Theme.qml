pragma Singleton
import QtQuick

QtObject {
    readonly property color ink: "#f4f0e6"
    readonly property color soft: "#cdc9bf"
    readonly property color dim: "#a9a59b"
    readonly property color line: "#21f4f0e6"
    readonly property color panel: "#12f4f0e6"
    readonly property color dark: "#121213"
    readonly property string display: "Georgia"
    readonly property string body: "Segoe UI Variable Text"
    readonly property var rarity: ({ Rare: "#f3d96b", Unique: "#e08a4b", Magic: "#9aa8ff", Normal: "#e6e3db", Gem: "#45d3c0", Currency: "#d9bd8b" })
    readonly property var beams: ({
        Red: "#ff4a3d", Yellow: "#f7cf52", Orange: "#ff9040", Green: "#58d873",
        Cyan: "#4fdbe4", Blue: "#5b84ff", Purple: "#b06cff", White: "#e8e9ec"
    })
}
