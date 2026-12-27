import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// One side of an item's modifiers; click a line to see every tier.
Item {
    id: root
    property string title
    property string note: "None for this item."
    property var rows: []
    property int openId: -1

    Words { id: head; text: root.title; font.weight: Font.DemiBold; font.pixelSize: 16 }
    Words { anchors { right: parent.right; rightMargin: 12; baseline: head.baseline } text: root.rows.length > 0 ? root.rows.length : ""; color: Theme.dim }
    Words { visible: root.rows.length === 0; y: 40; width: parent.width - 12; wrapMode: Text.WordWrap; text: root.note; color: Theme.dim }
    ListView {
        id: list
        anchors { fill: parent; topMargin: 32 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.rows
        bottomMargin: 20
        ScrollBar.vertical: Bar {}
        delegate: Column {
            id: line
            required property var modelData
            readonly property bool open: root.openId === modelData.id
            width: list.width - 12
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            AbstractButton {
                id: head2
                width: parent.width
                topPadding: 9; bottomPadding: 9
                text: line.modelData.text
                Accessible.description: line.open ? "Shown in full" : "Click for every tier"
                onClicked: root.openId = line.open ? -1 : line.modelData.id
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle { color: head2.hovered || head2.visualFocus ? "#0cf4f0e6" : "transparent" }
                contentItem: RowLayout {
                    spacing: 14
                    Column {
                        Layout.fillWidth: true
                        spacing: 2
                        Words { width: parent.width; wrapMode: Text.WordWrap; text: line.modelData.text; color: line.open ? Theme.ink : Theme.soft; font.weight: line.open ? Font.DemiBold : Font.Normal }
                        Words { width: parent.width; visible: text !== ""; elide: Text.ElideRight; font.pixelSize: 13; text: line.modelData.tags; color: "#98948b" }
                    }
                    // How common it is next to the most common one here.
                    Rectangle {
                        visible: line.modelData.share > 0
                        Layout.preferredWidth: 56; Layout.preferredHeight: 3; radius: 2; color: "#1ff4f0e6"
                        Rectangle { height: 3; radius: 2; width: Math.max(2, parent.width * line.modelData.share); color: "#e0b27a" }
                    }
                }
            }
            Repeater {
                model: line.open ? line.modelData.tiers : []
                Item {
                    id: tier
                    required property var modelData
                    width: line.width; height: Math.max(26, words.height + 8)
                    opacity: modelData.can ? 1 : 0.5
                    Words { id: words; x: 16; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 190; wrapMode: Text.WordWrap; font.pixelSize: 14; text: tier.modelData.text; color: Theme.soft }
                    Words { anchors { right: parent.right; verticalCenter: parent.verticalCenter } font.pixelSize: 13; text: tier.modelData.why !== "" ? tier.modelData.why : "level " + tier.modelData.level + (line.modelData.share > 0 ? ", weight " + tier.modelData.weight : ""); color: Theme.dim }
                }
            }
            Item { width: 1; height: line.open ? 10 : 0 }
        }
    }
}
