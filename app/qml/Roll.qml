import QtQuick
import QtQuick.Controls.Basic

// A label, a value and a slider. `fillEnd` lights the part right of the handle.
Item {
    id: root
    property string label
    property string shown
    property alias from: slider.from
    property alias to: slider.to
    property real value
    property color accent: Theme.ink
    property bool fillEnd: false
    signal started()
    property real step: 1
    signal picked(real value)
    implicitHeight: 56
    opacity: enabled ? 1 : 0.4

    Text { id: name; text: root.label; font.family: Theme.body; font.pixelSize: 15; color: Theme.ink; elide: Text.ElideRight; anchors { left: parent.left; right: amount.left; rightMargin: 12 } }
    Text { id: amount; anchors.right: parent.right; text: root.shown; font.family: Theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; font.features: { "tnum": 1 } color: Theme.ink }
    Slider {
        id: slider
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 32
        padding: 0
        stepSize: root.step
        snapMode: Slider.SnapAlways
        value: root.value
        Accessible.name: root.label
        onPressedChanged: if (pressed) root.started()
        onMoved: root.picked(root.step < 1 ? value : Math.round(value))
        background: Rectangle {
            y: 15; width: slider.width; height: 2; color: "#33f4f0e6"
            Rectangle {
                height: 2; color: root.accent
                x: root.fillEnd ? slider.visualPosition * parent.width : 0
                width: (root.fillEnd ? 1 - slider.visualPosition : slider.visualPosition) * parent.width
            }
        }
        handle: Rectangle {
            x: slider.visualPosition * (slider.width - width); y: 6
            width: 12; height: 20; radius: 2; color: Theme.ink
            border.width: slider.visualFocus ? 0 : 0
            Rectangle { anchors.fill: parent; anchors.margins: -4; z: -1; radius: 5; color: slider.visualFocus ? Theme.ink : Theme.dark }
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }
}
