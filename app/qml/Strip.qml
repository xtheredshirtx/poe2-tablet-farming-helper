import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes

// The row of choices along the bottom, with one line of notes under it.
Rectangle {
    id: root
    property var items: []
    property int index: 0
    property string note
    property string credit
    signal picked(int index)
    height: 126; color: "#800c0c0d"
    Rectangle { width: parent.width; height: 1; color: Theme.line }
    Row {
        id: row
        x: 16; width: parent.width - 32; height: 86
        Repeater {
            model: root.items
            AbstractButton {
                id: pick
                required property int index
                required property var modelData
                readonly property bool on: root.index === index
                readonly property bool narrow: width < 190
                width: row.width / root.items.length; height: 86
                text: modelData.name
                onClicked: root.picked(index)
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle {
                    color: pick.hovered || pick.visualFocus ? "#0cf4f0e6" : "transparent"
                    Rectangle { x: 24; width: parent.width - 40; height: 1; color: pick.on ? pick.modelData.accent : "transparent" }
                }
                contentItem: Item {
                    Shape {
                        x: 36; y: 34; preferredRendererType: Shape.CurveRenderer
                        ShapePath { strokeColor: pick.on ? pick.modelData.accent : "#8d897f"; strokeWidth: 1.4; fillColor: "transparent"; PathSvg { path: pick.modelData.icon } }
                    }
                    Words { x: 60; y: 20; width: parent.width - 62; elide: Text.ElideRight; text: pick.narrow && pick.modelData.short ? pick.modelData.short : pick.modelData.name; font.weight: Font.DemiBold; color: pick.on ? Theme.ink : Theme.soft }
                    Words { x: 60; y: 42; width: parent.width - 62; elide: Text.ElideRight; text: pick.modelData.sub; font.pixelSize: 14; color: Theme.dim }
                }
            }
        }
    }
    Rectangle { y: 86; width: parent.width; height: 1; color: "#12f4f0e6" }
    Words { x: 40; y: 97; text: root.note; font.pixelSize: 13; color: "#98948b" }
    Words { anchors { right: parent.right; rightMargin: 40 } y: 97; text: root.credit; font.pixelSize: 13; color: "#98948b" }
}
