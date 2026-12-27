import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Tablet must have at least  1 2 3 4"
RowLayout {
    id: root
    property int value: 1
    property int most: 4
    property int count: 4
    property string label: "Tablet must have at least"
    signal picked(int value)
    Words { Layout.fillWidth: true; text: root.label }
    Repeater {
        model: root.count
        AbstractButton {
            id: many
            required property int index
            readonly property bool on: root.value === index + 1
            text: index + 1
            enabled: index < root.most
            opacity: enabled ? 1 : 0.35
            implicitWidth: 34; implicitHeight: 34
            Accessible.name: "At least " + text
            onClicked: root.picked(index + 1)
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            contentItem: Words { text: many.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; font.weight: Font.DemiBold; color: many.on ? Theme.dark : Theme.soft }
            background: Rectangle { radius: 7; color: many.on ? Theme.ink : (many.hovered ? "#20f4f0e6" : Theme.panel); border.width: many.visualFocus ? 2 : 0; border.color: "white" }
        }
    }
}
