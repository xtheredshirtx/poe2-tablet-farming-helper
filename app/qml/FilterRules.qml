import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Every group of drops that shares one rule, drawn in its own colours.
Item {
    id: root
    Find { id: search; objectName: "ruleSearch"; width: parent.width - 12; text: FilterStudio.find; placeholderText: "Find an item, a type or a section"; onTextEdited: FilterStudio.find = text }
    Item {
        y: 48; width: parent.width - 12; height: 40
        Words { anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 14; color: FilterStudio.ticked > 0 ? "#e0b27a" : Theme.dim; text: FilterStudio.ticked > 0 ? (FilterStudio.ticked === 1 ? "1 group ticked." : FilterStudio.ticked + " groups ticked.") + " Changes go to all of them." : list.count + " groups. Click one, or tick several to change them together." }
        TextButton { anchors.right: parent.right; height: 40; font.pixelSize: 14; text: FilterStudio.ticked > 0 ? "Untick all" : "Tick all"; visible: list.count > 0; onClicked: FilterStudio.ticked > 0 ? FilterStudio.untick() : FilterStudio.tickShown("") }
    }
    ListView {
        id: list
        anchors { fill: parent; topMargin: 90 }
        clip: true; boundsBehavior: Flickable.StopAtBounds
        model: FilterStudio.shownRules
        bottomMargin: 24
        ScrollBar.vertical: Bar {}
        delegate: Column {
            id: line
            required property int index
            required property int modelData
            readonly property var row: FilterStudio.revision >= 0 ? FilterStudio.ruleRow(modelData) : ({})
            readonly property bool ticked: row.ticked ?? false
            readonly property bool on: ticked || FilterStudio.ticked === 0 && FilterStudio.rule === modelData
            width: list.width - 12
            Words { width: parent.width; visible: line.index === 0 || FilterStudio.ruleRow(FilterStudio.shownRules[line.index - 1]).section !== line.row.section; height: line.index === 0 ? 34 : 46; verticalAlignment: Text.AlignBottom; bottomPadding: 7; elide: Text.ElideRight; text: line.row.section ?? ""; font.pixelSize: 14; color: Theme.dim }
            AbstractButton {
                id: pick
                x: 36; width: parent.width - 36; height: 58
                text: line.row.title ?? ""
                onClicked: FilterStudio.choose(line.modelData)
                AbstractButton {
                    x: -36; width: 36; height: parent.height
                    Accessible.name: "Tick " + pick.text
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: line.ticked
                    onClicked: FilterStudio.tick(line.modelData)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Item { Tick { anchors.centerIn: parent; on: line.ticked } }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle { radius: 8; color: line.on ? "#1ef4f0e6" : pick.hovered || pick.visualFocus ? "#0ef4f0e6" : "transparent" }
                contentItem: Item {
                    opacity: line.row.shown ? 1 : 0.5
                    Rectangle {
                        x: 10; y: 7; height: 26; width: Math.min(parent.width - 120, name.implicitWidth + 20)
                        color: line.row.background ?? "black"; border.width: 1; border.color: line.row.border ?? "transparent"
                        Text { id: name; anchors { left: parent.left; right: parent.right; margins: 10; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: pick.text; font.family: Theme.display; font.pixelSize: 14; color: line.row.text ?? "white" }
                    }
                    Words { x: 10; y: 37; width: parent.width - 20; elide: Text.ElideRight; font.pixelSize: 13; text: line.row.detail || "Any of these"; color: "#98948b" }
                    Row {
                        anchors { right: parent.right; rightMargin: 10 } y: 10; spacing: 10
                        Words { visible: !line.row.shown; text: "hidden"; font.pixelSize: 13; color: Theme.dim }
                        Words { visible: line.row.sounds > 1; text: line.row.sounds + " sounds"; font.pixelSize: 13; color: "#ffb39a" }
                        Words { visible: line.row.sounds === 1; text: "\u266A"; font.pixelSize: 16; color: Theme.dim }
                        Rectangle { visible: !!line.row.beam; anchors.verticalCenter: parent.verticalCenter; width: 10; height: 10; radius: 5; color: Theme.beams[line.row.beam] ?? "#77736b" }
                    }
                }
            }
        }
        Words { visible: list.count === 0; y: 14; text: "No group matches that."; color: Theme.dim }
    }
}
