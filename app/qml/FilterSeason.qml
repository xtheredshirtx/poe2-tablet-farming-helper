import QtQuick
import QtQuick.Controls.Basic

// Moves the user's look onto a new season's filter.
Flickable {
    id: root
    readonly property var others: FilterStudio.files.filter(f => f !== FilterStudio.name)
    property var parts: [true, true, true, false]
    contentHeight: steps.height + 24
    clip: true; boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: Bar {}

    component Step: Column {
        property string number
        property string title
        property string help
        default property alias content: inside.data
        width: steps.width
        Text { text: parent.title; font.family: Theme.display; font.pixelSize: 21; color: Theme.ink }
        Words { width: parent.width; topPadding: 4; bottomPadding: 10; wrapMode: Text.WordWrap; lineHeight: 1.18; text: parent.help; color: Theme.dim }
        Column { id: inside; width: parent.width }
        Item { width: 1; height: 28 }
    }

    Column {
        id: steps
        width: Math.min(620, root.width - 16)
        Step {
            title: "Open the new season's filter"
            help: "Choose it from the list on the left. Its rules, items and tiers stay exactly as its author made them."
            Words { text: "Open now: " + FilterStudio.name; font.weight: Font.DemiBold; color: "#7fe3b4" }
        }
        Step {
            title: "Choose the filter with your look"
            help: "Usually the one you played with last season."
            Drop { id: from; objectName: "seasonFrom"; width: Math.min(420, parent.width); name: "Filter with your look"; names: root.others }
        }
        Step {
            title: "Choose what to bring"
            help: "Each part replaces the new filter's own, so nothing ends up doubled. Rules you made for single items come along too."
            Repeater {
                model: ["Sounds", "Colours and label sizes", "Beams and map icons", "What is shown and hidden"]
                AbstractButton {
                    id: part
                    required property int index
                    required property string modelData
                    width: 360; height: 38
                    text: modelData
                    onClicked: { const p = root.parts.slice(); p[index] = !p[index]; root.parts = p }
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: root.parts[index]
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Row { spacing: 12
                        Tick { anchors.verticalCenter: parent.verticalCenter; on: root.parts[part.index] }
                        Words { anchors.verticalCenter: parent.verticalCenter; text: part.text; color: part.hovered || part.visualFocus ? Theme.ink : Theme.soft } }
                }
            }
        }
        TextButton { width: 260; primary: true; text: "Bring my look over"; enabled: from.currentIndex >= 0 && root.others.length > 0 && root.parts.some(p => p); onClicked: FilterStudio.bringLook(from.currentText, ...root.parts) }
        Item { width: 1; height: 18 }
        Repeater {
            model: FilterStudio.season
            Item {
                id: result
                required property var modelData
                width: Math.min(420, steps.width); height: 40
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Words { anchors.verticalCenter: parent.verticalCenter; text: result.modelData[0]; color: Theme.dim }
                Words { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: result.modelData[1]; font.weight: Font.DemiBold }
            }
        }
    }
}
