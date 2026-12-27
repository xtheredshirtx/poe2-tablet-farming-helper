import QtQuick
import QtQuick.Controls.Basic

// A drop-down list. `names` are the lines shown.
ComboBox {
    id: root
    property var names: []
    property string name
    model: names
    implicitHeight: 44
    Accessible.name: name
    font.family: Theme.body; font.pixelSize: 15
    contentItem: Words { leftPadding: 14; rightPadding: 30; text: root.displayText; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
    indicator: Words { x: root.width - 26; anchors.verticalCenter: parent.verticalCenter; text: "\u25BE"; color: Theme.dim; font.pixelSize: 14 }
    background: Rectangle { radius: 8; color: root.hovered ? "#1cf4f0e6" : Theme.panel; border.width: root.visualFocus ? 2 : 0; border.color: Theme.ink }
    delegate: ItemDelegate {
        id: entry
        required property string modelData
        required property int index
        width: ListView.view ? ListView.view.width : root.width; height: 40
        highlighted: root.highlightedIndex === index
        contentItem: Words { text: entry.modelData; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { color: entry.highlighted ? "#2a2a2c" : "transparent" }
    }
    popup: Popup {
        y: root.height + 4; width: Math.max(root.width, 280); padding: 4
        implicitHeight: Math.min(330, contentItem.implicitHeight + 8)
        contentItem: ListView { clip: true; implicitHeight: contentHeight; model: root.popup.visible ? root.delegateModel : null; ScrollBar.vertical: Bar {} }
        background: Rectangle { color: "#1a1a1c"; radius: 8; border.width: 1; border.color: Theme.line }
    }
}
