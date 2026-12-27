import QtQuick
import QtQuick.Controls.Basic

TextField {
    id: root
    implicitHeight: 44
    leftPadding: 14; rightPadding: 14
    font.family: Theme.body; font.pixelSize: 15
    color: Theme.ink; placeholderTextColor: Theme.dim
    selectionColor: "#66f4f0e6"
    selectByMouse: true
    Accessible.name: placeholderText
    background: Rectangle { radius: 8; color: root.hovered ? "#1cf4f0e6" : Theme.panel; border.width: root.activeFocus ? 1.5 : 0; border.color: Theme.ink }
    Keys.onEscapePressed: clear()
}
