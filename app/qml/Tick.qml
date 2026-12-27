import QtQuick

// The square of a check box; the row around it handles clicks.
Rectangle {
    property bool on: false
    property bool cross: false
    property color accent: Theme.ink
    width: 18; height: 18; radius: 4
    color: on ? accent : "transparent"
    border.width: on ? 0 : 1.5; border.color: "#8d897f"
    Rectangle { visible: parent.on; x: 4.2; y: 9; width: parent.cross ? 0 : 5.5; height: 2; rotation: 45; color: Theme.dark }
    Rectangle { visible: parent.on && !parent.cross; x: 6.6; y: 7.6; width: 9; height: 2; rotation: -52; color: Theme.dark }
    Rectangle { visible: parent.on && parent.cross; anchors.centerIn: parent; width: 11; height: 2; rotation: 45; color: Theme.dark }
    Rectangle { visible: parent.on && parent.cross; anchors.centerIn: parent; width: 11; height: 2; rotation: -45; color: Theme.dark }
}
