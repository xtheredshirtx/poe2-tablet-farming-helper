import QtQuick
import QtQuick.Controls.Basic

// A row of options with one chosen.
Rectangle {
    id: root
    property var options: []
    property int index: 0
    property string name
    signal picked(int index)
    implicitHeight: 44
    radius: 8; color: Theme.panel
    Accessible.role: Accessible.Grouping
    Accessible.name: name

    Row {
        id: row
        anchors.fill: parent; anchors.margins: 3
        Repeater {
            model: root.options
            AbstractButton {
                id: option
                required property int index
                required property string modelData
                readonly property bool on: root.index === index
                width: row.width / root.options.length; height: row.height
                text: modelData
                Accessible.role: Accessible.RadioButton
                Accessible.checked: on
                onClicked: root.picked(index)
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                contentItem: Words { text: option.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; font.weight: Font.DemiBold; color: option.on ? Theme.dark : Theme.soft }
                background: Rectangle { radius: 6; color: option.on ? Theme.ink : option.hovered ? "#14f4f0e6" : "transparent"; border.width: option.visualFocus ? 2 : 0; border.color: "white" }
            }
        }
    }
}
