import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs

// Choose one of the sounds beside the filter or in its subfolders, or add one
// from anywhere on the PC.
Popup {
    id: root
    property bool allowNone: true
    property string heading
    signal chosen(string file)
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 520; height: Math.min(600, parent ? parent.height - 80 : 600)
    modal: true; padding: 20
    onOpened: { search.clear(); search.forceActiveFocus() }
    background: Rectangle { color: "#19191b"; radius: 12; border.width: 1; border.color: Theme.line }
    Overlay.modal: Rectangle { color: "#99000000" }
    contentItem: Item {
        Text { id: head; width: parent.width - 190; elide: Text.ElideRight; text: root.heading !== "" ? "Sound for " + root.heading : "Choose a sound"; font.family: Theme.display; font.pixelSize: 22; color: Theme.ink }
        TextButton { anchors { right: parent.right; top: parent.top; topMargin: -8 } text: "Add from your PC..."; font.weight: Font.DemiBold; onClicked: files.open() }
        FileDialog {
            id: files
            title: "Add sounds"
            fileMode: FileDialog.OpenFiles
            nameFilters: ["Sounds (*.mp3 *.wav *.ogg)"]
            onAccepted: { const file = FilterStudio.addSounds(selectedFiles); if (file !== "") { root.chosen(file); root.close() } }
        }
        Find { id: search; y: 40; width: parent.width; placeholderText: "Find a sound" }
        ListView {
            id: list
            readonly property var found: FilterStudio.soundFiles.filter(f => f.toLowerCase().includes(search.text.trim().toLowerCase()))
            anchors { fill: parent; topMargin: 94 }
            clip: true; boundsBehavior: Flickable.StopAtBounds
            model: root.allowNone && search.text === "" ? ["", ...found] : found
            ScrollBar.vertical: Bar {}
            delegate: Item {
                id: entry
                required property string modelData
                width: list.width - 12; height: 44
                AbstractButton {
                    id: pick
                    anchors { fill: parent; rightMargin: entry.modelData === "" ? 0 : 48 }
                    text: entry.modelData === "" ? "No sound" : entry.modelData
                    onClicked: { root.chosen(entry.modelData); root.close() }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Words { leftPadding: 10; text: pick.text; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 6; color: pick.hovered || pick.visualFocus ? "#2c2c2f" : "transparent" }
                }
                PlayButton { visible: entry.modelData !== ""; anchors { right: parent.right; verticalCenter: parent.verticalCenter } onClicked: FilterStudio.playFile(entry.modelData) }
            }
            Words { visible: list.count === 0; y: 10; width: parent.width; wrapMode: Text.WordWrap; text: search.text === "" ? "No sounds yet. Add an mp3, wav or ogg file from your PC." : "No sound matches that."; color: Theme.dim }
        }
    }
}
