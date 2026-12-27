import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// What the item has. Ticked lines are what a similar one must have too.
ListView {
    id: list
    property color accent
    // Buttons instead of typing: the popup over the game never takes the keyboard.
    property bool buttons: false
    clip: true; boundsBehavior: Flickable.StopAtBounds
    model: PriceCheck.rows
    bottomMargin: 24
    ScrollBar.vertical: Bar {}
    Connections { target: PriceCheck; function onItemChanged() { list.positionViewAtBeginning() } }
    delegate: Column {
        id: line
        required property int index
        readonly property var stat: PriceCheck.revision >= 0 ? PriceCheck.row(index) : ({})
        width: list.width - 12
        Words { visible: line.index === 0 || PriceCheck.row(line.index - 1).part !== line.stat.part; height: line.index === 0 ? 34 : 48; verticalAlignment: Text.AlignBottom; bottomPadding: 8; text: line.stat.part ?? ""; font.weight: Font.DemiBold }
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Item {
            width: parent.width; height: Math.max(42, words.implicitHeight + 18)
            opacity: line.stat.possible ? 1 : 0.55
            AbstractButton {
                id: choose
                anchors { fill: parent; rightMargin: least.visible ? least.width + 8 : steps.visible ? steps.width + 8 : 0 }
                enabled: line.stat.possible ?? false
                text: line.stat.text ?? ""
                onClicked: PriceCheck.toggle(line.index)
                Accessible.role: Accessible.CheckBox
                Accessible.checked: line.stat.on ?? false
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle { color: choose.hovered || choose.visualFocus ? "#0cf4f0e6" : "transparent" }
                contentItem: Item {
                    Tick { visible: line.stat.possible ?? false; y: 12; on: line.stat.on ?? false; accent: list.accent }
                    Words { id: words; x: 30; width: parent.width - 30 - (note.visible ? note.implicitWidth + 14 : 0); anchors.verticalCenter: parent.verticalCenter; wrapMode: Text.WordWrap; text: choose.text; color: line.stat.on ? Theme.ink : Theme.soft }
                    Words { id: note; visible: text !== ""; anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter } text: line.stat.note ?? ""; font.pixelSize: 13; color: "#98948b" }
                }
            }
            TextField {
                id: least
                visible: !list.buttons && ((line.stat.on && line.stat.number) ?? false)
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                width: 88; height: 32
                leftPadding: 10; rightPadding: 10
                horizontalAlignment: TextInput.AlignRight
                font.family: Theme.body; font.pixelSize: 15; font.weight: Font.DemiBold
                color: Theme.ink; selectByMouse: true
                validator: RegularExpressionValidator { regularExpression: /-?\d{0,6}([.,]\d{0,2})?/ }
                Accessible.name: "Lowest " + choose.text
                background: Rectangle { radius: 7; color: least.hovered ? "#1cf4f0e6" : Theme.panel; border.width: least.activeFocus ? 1.5 : 0; border.color: Theme.ink }
                readonly property real wanted: line.stat.least ?? 0
                onWantedChanged: if (!activeFocus) text = String(wanted)
                Component.onCompleted: text = String(wanted)
                onEditingFinished: text = String(wanted)
                onTextEdited: PriceCheck.setLeast(line.index, Number(text.replace(",", ".")) || 0)
            }
            Row {
                id: steps
                visible: list.buttons && ((line.stat.on && line.stat.number) ?? false)
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                component Step: AbstractButton {
                    id: step
                    width: 26; height: 30; autoRepeat: true
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Words { text: step.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; font.pixelSize: 17; color: step.hovered ? Theme.ink : Theme.dim }
                    background: Rectangle { radius: 6; color: step.hovered ? "#20f4f0e6" : "transparent" }
                }
                Step { text: "\u2212"; Accessible.name: "Lower"; onClicked: PriceCheck.nudge(line.index, -1) }
                Words { width: Math.max(38, implicitWidth); height: 30; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; font.weight: Font.DemiBold; text: line.stat.least ?? "" }
                Step { text: "+"; Accessible.name: "Higher"; onClicked: PriceCheck.nudge(line.index, 1) }
            }
        }
    }
}
