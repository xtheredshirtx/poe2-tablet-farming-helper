import QtQuick
import QtQuick.Controls.Basic

ScrollBar {
    id: root
    padding: 2
    contentItem: Rectangle { implicitWidth: 5; implicitHeight: 40; radius: 3; color: root.pressed ? "#99f4f0e6" : root.hovered ? "#66f4f0e6" : "#33f4f0e6"; opacity: root.size < 1 ? 1 : 0 }
}
