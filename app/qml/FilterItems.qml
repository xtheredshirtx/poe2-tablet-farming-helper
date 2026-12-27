import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Every item the filter names, drawn as it drops, with its sound. Changes can be
// for one item, several ticked ones or a whole kind.
Item {
    id: root
    readonly property bool narrow: width < 560

    RowLayout {
        id: tools
        width: parent.width - 12; spacing: 8
        Find { id: search; Layout.fillWidth: true; Layout.minimumWidth: 120; text: FilterStudio.find; placeholderText: "Find an item"; onTextEdited: FilterStudio.find = text }
        Drop { Layout.preferredWidth: root.narrow ? 116 : 210; name: "Kind of item"; names: FilterStudio.kinds; currentIndex: FilterStudio.kind; onActivated: i => FilterStudio.kind = i }
        Drop { Layout.preferredWidth: root.narrow ? 116 : 150; name: "Which ones"; names: ["Everything", "With a sound", "Silent", "Hidden", "Changed alone"]; currentIndex: FilterStudio.only; onActivated: i => FilterStudio.only = i }
    }
    Item {
        id: bar
        y: 48; width: parent.width - 12; height: 40
        Words { anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 14; color: FilterStudio.ticked > 0 ? "#e0b27a" : Theme.dim; text: FilterStudio.ticked > 0 ? (FilterStudio.ticked === 1 ? "1 item ticked" : FilterStudio.ticked + " items ticked") + (root.narrow ? "" : ". Changes go to all of them.") : list.count + (list.count === 1 ? " item" : !root.narrow ? " items. Tick several to change them together." : " items") }
        Row {
            anchors.right: parent.right
            TextButton { height: 40; font.pixelSize: 14; visible: FilterStudio.ticked === 0 || !root.narrow; text: FilterStudio.byWorth ? "Sort by name" : "Sort by value"; onClicked: FilterStudio.byWorth = !FilterStudio.byWorth }
            TextButton { height: 40; font.pixelSize: 14; text: "Tick all"; visible: FilterStudio.ticked === 0 && list.count > 0; onClicked: FilterStudio.tickShown("") }
            TextButton { height: 40; font.pixelSize: 14; text: "Untick all"; visible: FilterStudio.ticked > 0; onClicked: FilterStudio.untick() }
        }
    }
    ListView {
        id: list
        anchors { fill: parent; topMargin: 90 }
        clip: true; boundsBehavior: Flickable.StopAtBounds
        model: FilterStudio.shownItems
        bottomMargin: 24
        reuseItems: true
        ScrollBar.vertical: Bar {}
        delegate: Column {
            id: line
            required property int index
            required property int modelData
            readonly property var row: FilterStudio.revision >= 0 ? FilterStudio.itemRow(modelData) : ({})
            readonly property bool on: row.ticked || FilterStudio.ticked === 0 && FilterStudio.selected.name === row.name && FilterStudio.selected.kind === row.kind
            width: list.width - 12
            Item {
                visible: line.index === 0 || FilterStudio.itemRow(FilterStudio.shownItems[line.index - 1]).kind !== line.row.kind
                width: parent.width; height: line.index === 0 ? 34 : 48
                Words { anchors { left: parent.left; bottom: parent.bottom; bottomMargin: 7 } text: line.row.kind ?? ""; font.weight: Font.DemiBold }
                TextButton { anchors { right: parent.right; bottom: parent.bottom; bottomMargin: -4 } implicitHeight: 34; font.pixelSize: 14; text: "Tick this group"; onClicked: FilterStudio.tickShown(line.row.kind) }
            }
            Item {
                width: parent.width; height: 44
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Rectangle { anchors { fill: parent; topMargin: 1 } radius: 7; color: drop.containsDrag ? "#33e0b27a" : line.on ? "#1ef4f0e6" : pick.hovered || pick.visualFocus ? "#0ef4f0e6" : "transparent" }
                AbstractButton {
                    id: box
                    width: 40; height: parent.height
                    Accessible.name: "Tick " + (line.row.name ?? "")
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: line.row.ticked ?? false
                    onClicked: FilterStudio.tick(line.modelData)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Item { Tick { anchors.centerIn: parent; on: line.row.ticked ?? false } }
                }
                AbstractButton {
                    id: pick
                    anchors { left: box.right; right: sound.left; top: parent.top; bottom: parent.bottom }
                    text: line.row.name ?? ""
                    onClicked: FilterStudio.choose(line.modelData)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Item {
                        opacity: line.row.shown ? 1 : 0.45
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            height: 27; width: Math.min(parent.width - (root.narrow && line.row.shown ? 10 : 78), label.implicitWidth + 22)
                            color: line.row.background ?? "black"; border.width: 1; border.color: line.row.border ?? "transparent"
                            Text { id: label; anchors { left: parent.left; right: parent.right; margins: 11; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: pick.text; font.family: Theme.display; font.pixelSize: 14; color: line.row.text ?? "white" }
                        }
                        Words { anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } font.pixelSize: 13; text: !line.row.shown ? "hidden" : root.narrow ? "" : line.row.priceText ?? ""; color: Theme.dim }
                    }
                }
                AbstractButton {
                    id: sound
                    anchors { right: play.left; rightMargin: 4; verticalCenter: parent.verticalCenter }
                    width: root.narrow ? 104 : Math.min(230, root.width * 0.34); height: 34
                    text: line.row.sound ? line.row.sound.replace(/\.(mp3|wav|ogg)$/i, "") : "Add a sound"
                    onClicked: { if (!line.row.ticked) FilterStudio.choose(line.modelData); picker.open() }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    Accessible.name: "Sound of " + pick.text + ": " + text
                    background: Rectangle { radius: 7; color: sound.hovered || sound.visualFocus ? "#26f4f0e6" : line.row.sound ? "#12f4f0e6" : "transparent" }
                    contentItem: Words { leftPadding: 10; rightPadding: 10; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter; font.pixelSize: 14; text: sound.text; color: line.row.sound ? Theme.soft : "#98948b" }
                }
                PlayButton { id: play; anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } implicitWidth: 32; implicitHeight: 32; opacity: line.row.sound ? 1 : 0; enabled: !!line.row.sound; onClicked: FilterStudio.playFile(line.row.sound, line.row.volume) }
                DropArea {
                    id: drop
                    anchors.fill: parent
                    onEntered: event => event.accepted = event.hasUrls
                    onDropped: event => {
                        const file = FilterStudio.addSounds(event.urls)
                        if (file === "") return
                        if (!line.row.ticked) FilterStudio.choose(line.modelData)
                        FilterStudio.setSound(file)
                    }
                }
            }
        }
        Words { visible: list.count === 0; y: 14; width: parent.width; wrapMode: Text.WordWrap; text: "Nothing matches. Some drops, such as most gear, are handled by type instead of name. Look for those under Groups."; color: Theme.dim }
    }
    SoundPicker { id: picker; objectName: "itemPicker"; heading: FilterStudio.selected.name ?? ""; onChosen: file => { FilterStudio.setSound(file); if (file !== "") FilterStudio.playSound() } }
}
