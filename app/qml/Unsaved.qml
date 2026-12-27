import QtQuick
import QtQuick.Controls.Basic

// Asked before filter changes would be lost.
Popup {
    id: root
    property string action
    property var go: () => {}
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 420; padding: 24
    modal: true
    background: Rectangle { color: "#19191b"; radius: 12; border.width: 1; border.color: Theme.line }
    Overlay.modal: Rectangle { color: "#99000000" }
    contentItem: Column {
        spacing: 8
        Text { text: "Your filter changes are not saved"; font.family: Theme.display; font.pixelSize: 22; color: Theme.ink }
        Words { width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.18; bottomPadding: 10; text: FilterStudio.ours ? "Saving updates \"" + FilterStudio.name + "\" and keeps the version before it as a backup." : "Saving makes a new file and leaves \"" + FilterStudio.name + "\" as it was."; color: Theme.dim }
        TextButton { width: parent.width; primary: true; text: FilterStudio.ours ? "Save first" : "Save as a new filter first"; onClicked: { FilterStudio.save(); if (!FilterStudio.edited) { root.close(); root.go() } } }
        TextButton { width: parent.width; text: root.action + " without saving"; onClicked: { root.close(); root.go() } }
        TextButton { width: parent.width; text: "Keep editing"; onClicked: root.close() }
    }
}
