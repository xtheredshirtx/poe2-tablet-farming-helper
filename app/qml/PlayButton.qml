import QtQuick
import QtQuick.Controls.Basic

AbstractButton {
    id: root
    implicitWidth: 38; implicitHeight: 38
    opacity: enabled ? 1 : 0.4
    Accessible.name: "Play this sound"
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: Rectangle { radius: height / 2; color: root.hovered ? "#20f4f0e6" : "transparent"; border.width: root.visualFocus ? 2 : 1; border.color: "#66f4f0e6" }
    contentItem: Text { text: "\u25B6"; leftPadding: 3; color: Theme.ink; font.pixelSize: 15; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
}
