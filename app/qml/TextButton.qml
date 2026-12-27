import QtQuick
import QtQuick.Controls.Basic

Button {
    id: root
    property bool primary: false
    font.family: Theme.body
    font.pixelSize: 15
    font.weight: primary ? Font.DemiBold : Font.Normal
    implicitHeight: primary ? 50 : 44
    opacity: enabled ? 1 : 0.45
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    contentItem: Text {
        text: root.text
        font: root.font
        color: root.primary ? Theme.dark : Theme.soft
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: 8
        color: root.primary ? (root.hovered ? "#ffffff" : Theme.ink) : (root.hovered ? "#18f4f0e6" : "transparent")
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.ink
    }
}
