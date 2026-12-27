import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property bool lively: true
    readonly property var total: Waystones.total
    readonly property real gap: width - 390 - panel.width - 40

    Stone {
        anchors.fill: parent
        lively: root.lively
        shape: "waystone"; sockets: root.total.count
        // Blue while safe, red once something you wanted to skip is on it.
        glow: root.total.risky > 0 ? [1.0, 0.2, 0.1] : [0.3, 0.62, 1.0]
        centre: 390 + root.gap / 2
        zoom: Math.min(0.58, root.gap * 0.84 / (0.68 * height))
        rise: 0.075
    }

    ColumnLayout {
        id: sidebar
        x: 40; y: 112; width: 330; height: parent.height - y - 24
        spacing: 0
        Text { text: "Waystones"; font.family: Theme.display; font.pixelSize: 50; font.letterSpacing: -1.4; color: Theme.ink }
        Words { text: "What are you after?"; font.weight: Font.DemiBold; topPadding: 16; bottomPadding: 8 }
        Choice { Layout.fillWidth: true; name: "What are you after?"; options: Waystones.goals; index: Waystones.goal; onPicked: i => Waystones.goal = i }
        Words { text: "Waystone tier"; font.weight: Font.DemiBold; topPadding: 16; bottomPadding: 8 }
        Choice { Layout.fillWidth: true; name: "Waystone tier"; options: Waystones.tiers; index: Waystones.tier; onPicked: i => Waystones.tier = i }
        Words { text: "What hurts your build?"; font.weight: Font.DemiBold; topPadding: 20 }
        Words { Layout.fillWidth: true; text: "Cross these out and they move to the skip list."; font.pixelSize: 14; color: Theme.dim; topPadding: 2; bottomPadding: 6; wrapMode: Text.WordWrap }
        ListView {
            id: dangers
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: Waystones.dangers.length
            ScrollBar.vertical: Bar {}
            delegate: AbstractButton {
                id: danger
                required property int index
                readonly property var entry: Waystones.dangers[index]
                width: dangers.width - 12; height: 34
                text: entry.label
                onClicked: Waystones.toggleDanger(entry.tag)
                Accessible.role: Accessible.CheckBox
                Accessible.checked: entry.avoid
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle { color: danger.hovered || danger.visualFocus ? "#0cf4f0e6" : "transparent" }
                contentItem: Row {
                    spacing: 12
                    Tick { anchors.verticalCenter: parent.verticalCenter; on: danger.entry.avoid; cross: true; accent: "#ff9c86" }
                    Words { anchors.verticalCenter: parent.verticalCenter; text: danger.text; color: danger.entry.avoid ? Theme.ink : Theme.soft }
                }
            }
        }
    }

    Column {
        width: Math.min(360, root.gap - 24)
        x: 390 + (root.gap - width) / 2
        anchors { bottom: parent.bottom; bottomMargin: 26 }
        Words {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
            text: root.total.count === 0 ? "Click modifiers to put them on this Waystone." : (root.total.count === 1 ? "1 modifier" : root.total.count + " modifiers") + (root.total.risky > 0 ? ", " + root.total.risky + " you wanted to skip" : "")
            font.weight: Font.DemiBold; font.pixelSize: 16; bottomPadding: 12
        }
        Repeater {
            model: root.total.lines.filter(l => l[1] > 0)
            Item {
                id: sum
                required property var modelData
                width: parent.width; height: 32
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Words { anchors.verticalCenter: parent.verticalCenter; text: sum.modelData[0]; color: Theme.dim }
                Words { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: "+" + sum.modelData[1] + "%"; font.weight: Font.DemiBold }
            }
        }
        Item {
            visible: root.total.count > 0
            width: parent.width; height: 32
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            Words { anchors.verticalCenter: parent.verticalCenter; text: "Tablets you can add"; color: Theme.dim }
            Words { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: root.total.tablets; font.weight: Font.DemiBold }
        }
        TextButton { width: parent.width; visible: root.total.count > 0; text: "Clear this Waystone"; onClicked: Waystones.clear() }
    }

    ListView {
        id: panel
        anchors { right: parent.right; rightMargin: 28; top: parent.top; topMargin: 108; bottom: parent.bottom }
        width: Math.min(490, Math.max(420, root.width * 0.34))
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: Waystones.rowCount
        bottomMargin: 24
        ScrollBar.vertical: Bar {}
        footer: Column {
            width: panel.width - 12
            Words { width: parent.width; topPadding: 26; text: "Since 1.0"; font.weight: Font.DemiBold }
            Repeater {
                model: Waystones.notes
                Words { required property string modelData; width: panel.width - 12; topPadding: 8; wrapMode: Text.WordWrap; lineHeight: 1.18; text: modelData; color: Theme.dim }
            }
            Words { width: parent.width; topPadding: 14; wrapMode: Text.WordWrap; font.pixelSize: 13; color: "#98948b"; text: "Rolls come from PoE2DB. Totals simply add the modifiers together. The number of tablets comes from a player guide." }
        }
        delegate: Column {
            id: line
            required property int index
            readonly property var entry: Waystones.revision >= 0 ? Waystones.row(index) : ({})
            readonly property bool first: index === 0 || Waystones.row(index - 1).skip !== entry.skip
            width: panel.width - 12
            Words { visible: line.first; height: line.index === 0 ? 34 : 56; verticalAlignment: Text.AlignBottom; bottomPadding: 8; font.weight: Font.DemiBold; text: line.entry.skip ? "Skip, or craft away" : "Good for you, best first"; color: line.entry.skip ? "#ff9c86" : Theme.ink }
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            AbstractButton {
                id: choose
                width: parent.width
                topPadding: 9; bottomPadding: 10
                enabled: line.entry.picked || !line.entry.full
                opacity: enabled ? 1 : 0.45
                text: line.entry.harm
                onClicked: Waystones.toggle(line.index)
                Accessible.role: Accessible.CheckBox
                Accessible.checked: line.entry.picked
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle { color: choose.hovered || choose.visualFocus ? "#0cf4f0e6" : "transparent" }
                contentItem: RowLayout {
                    spacing: 12
                    Tick { Layout.alignment: Qt.AlignTop; Layout.topMargin: 1; on: line.entry.picked; accent: line.entry.skip ? "#ff9c86" : "#9cc4ff" }
                    Column {
                        Layout.fillWidth: true
                        spacing: 2
                        Words { width: parent.width; wrapMode: Text.WordWrap; text: line.entry.gives; font.weight: Font.DemiBold; color: line.entry.skip ? Theme.dim : Theme.ink }
                        Words { width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 14; text: line.entry.harm; color: Theme.dim }
                    }
                    Words { Layout.alignment: Qt.AlignTop; text: line.entry.slot; font.pixelSize: 13; color: "#98948b" }
                }
            }
        }
    }
}
