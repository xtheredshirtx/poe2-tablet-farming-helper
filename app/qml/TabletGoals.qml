import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Ready-made searches for one way of farming, and the person's own.
ListView {
    id: root
    property color accent
    signal opened()
    clip: true; boundsBehavior: Flickable.StopAtBounds
    model: Tablets.goals
    ScrollBar.vertical: Bar {}
    delegate: Column {
        id: goal
        required property int index
        required property var modelData
        readonly property string part: modelData.mine ? "Your own" : modelData.any ? "For any map" : "For " + Tablets.current.name + "s"
        readonly property bool on: Tablets.goal === index
        readonly property var before: index > 0 ? Tablets.goals[index - 1] : undefined
        width: root.width - 12
        Words { visible: goal.index === 0 || goal.before && (goal.before.mine !== goal.modelData.mine || goal.before.any !== goal.modelData.any); height: 38; verticalAlignment: Text.AlignBottom; bottomPadding: 8; text: goal.part; font.pixelSize: 14; color: Theme.dim }
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        AbstractButton {
            id: pick
            width: parent.width
            topPadding: 11; bottomPadding: goal.on ? 4 : 11; leftPadding: 10; rightPadding: 10
            text: goal.modelData.name
            onClicked: Tablets.useGoal(goal.index)
            Accessible.role: Accessible.RadioButton
            Accessible.checked: goal.on
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            background: Rectangle { color: goal.on ? "#14f4f0e6" : pick.hovered || pick.visualFocus ? "#0cf4f0e6" : "transparent" }
            contentItem: Column {
                spacing: 3
                Words { width: parent.width; text: pick.text; font.pixelSize: 16; font.weight: Font.DemiBold; color: goal.on ? root.accent : Theme.ink }
                Words { visible: text !== ""; width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.12; font.pixelSize: 14; text: goal.modelData.about; color: Theme.dim }
                Words { visible: goal.on; width: parent.width; topPadding: 5; wrapMode: Text.WordWrap; lineHeight: 1.25; font.pixelSize: 14; text: goal.modelData.rolls.join("\n"); color: Theme.soft }
            }
        }
        Rectangle {
            visible: goal.on
            width: parent.width; height: 44; color: "#14f4f0e6"
            Row {
                TextButton { text: "Change the rolls"; font.weight: Font.DemiBold; font.pixelSize: 14; onClicked: root.opened() }
                TextButton { visible: goal.modelData.mine; text: "Delete"; font.pixelSize: 14; onClicked: Tablets.removeGoal(goal.index) }
            }
        }
    }
}
