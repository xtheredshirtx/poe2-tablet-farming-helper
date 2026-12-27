import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property bool lively: true
    readonly property var facts: Expedition.facts
    readonly property var picks: Expedition.picks
    readonly property var best: picks[0]
    readonly property var glows: ({ S: [1, .7, .18], A: [.2, .9, .55], B: [.22, .6, 1], C: [.5, .55, .62], D: [.45, .42, .42] })
    readonly property var inks: ({ S: "#ffd27a", A: "#7fe3b4", B: "#9cc4ff", C: "#a9a59b", D: "#8d897f" })
    readonly property real gap: width - 390 - panel.width - 40

    Stone {
        anchors.fill: parent
        lively: root.lively
        shape: "remnant"
        // The better the rumour, the more runes light up.
        sockets: root.best ? 5 - "SABCD".indexOf(root.best.rank) : 5
        glow: root.best ? root.glows[root.best.rank] : [.2, .68, .95]
        centre: 390 + root.gap / 2
        rise: 0.09
        zoom: 0.54
    }

    Flickable {
        x: 40; y: 112; width: 346; height: parent.height - y
        contentHeight: story.height + 30; clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: Bar {}
        Column {
            id: story
            width: 326
            Text { text: "Expedition"; font.family: Theme.display; font.pixelSize: 50; font.letterSpacing: -1.4; color: Theme.ink }
            Item { width: 1; height: 18 }
            Repeater {
                model: [
                    ["On normal maps", [root.facts.normal]],
                    ["In Grand Expeditions", [root.facts.grand]],
                    ["Tips", root.facts.tips],
                    ["Not certain", [root.facts.unsure]],
                    ["Official changes", root.facts.changes]
                ]
                Column {
                    id: part
                    required property var modelData
                    width: story.width
                    bottomPadding: 14
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                    Words { text: part.modelData[0]; topPadding: 12; bottomPadding: 1; font.weight: Font.DemiBold }
                    Repeater {
                        model: part.modelData[1]
                        Words { required property string modelData; width: story.width; topPadding: 3; bottomPadding: 3; text: modelData; wrapMode: Text.WordWrap; lineHeight: 1.18; color: Theme.dim }
                    }
                }
            }
        }
    }

    Column {
        width: Math.min(380, root.gap - 30)
        x: 390 + (root.gap - width) / 2
        anchors { bottom: parent.bottom; bottomMargin: 34 }
        Words { width: parent.width; visible: !root.best; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; lineHeight: 1.2; font.pixelSize: 16; text: "Click the rumours your Logbook shows, up to three, to see which one to take."; color: Theme.soft }
        Words { width: parent.width; visible: !!root.best; horizontalAlignment: Text.AlignHCenter; text: root.picks.length < 2 ? "Your rumour" : root.picks[1].rank === root.best.rank ? "Ranked equal best, so take whichever suits you" : "Take this one"; color: Theme.dim }
        Text { width: parent.width; visible: !!root.best; topPadding: 4; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: root.best?.rumour ?? ""; font.family: Theme.display; font.pixelSize: 27; color: Theme.ink }
        Words { width: parent.width; visible: !!root.best; topPadding: 6; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; lineHeight: 1.18; text: root.best ? root.best.gives + ". " + root.best.note : ""; color: Theme.soft }
        Item { width: 1; height: 10; visible: root.picks.length > 1 }
        Repeater {
            model: root.picks.slice(1)
            Item {
                id: other
                required property var modelData
                width: parent.width; height: 32
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Words { anchors { left: parent.left; right: letter.left; rightMargin: 10; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: other.modelData.rumour; color: Theme.dim }
                Words { id: letter; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: other.modelData.rank; font.weight: Font.DemiBold; color: root.inks[other.modelData.rank] }
            }
        }
        TextButton { width: parent.width; visible: !!root.best; text: "Clear"; onClicked: Expedition.clear() }
    }

    Item {
        id: panel
        anchors { right: parent.right; rightMargin: 28; top: parent.top; topMargin: 108; bottom: parent.bottom }
        width: Math.min(490, Math.max(420, root.width * 0.34))

        Choice {
            id: view
            objectName: "expeditionSection"
            width: parent.width - 12
            name: "What to show"
            options: ["Rumours", "Runes and Sagas", "Tablets"]
            onPicked: i => index = i
        }

        ListView {
            id: rumours
            anchors { fill: parent; topMargin: 56 }
            visible: view.index === 0
            clip: true; boundsBehavior: Flickable.StopAtBounds
            model: Expedition.rumours
            bottomMargin: 24
            ScrollBar.vertical: Bar {}
            footer: Words { width: rumours.width - 12; topPadding: 16; wrapMode: Text.WordWrap; font.pixelSize: 13; text: root.facts.rankedBy; color: "#98948b" }
            delegate: Column {
                id: line
                required property int index
                required property var modelData
                readonly property bool on: Expedition.revision >= 0 && Expedition.picked(index)
                width: rumours.width - 12
                Rectangle { width: parent.width; height: 1; color: Theme.line; visible: line.index > 0 }
                AbstractButton {
                    id: choose
                    width: parent.width
                    topPadding: 9; bottomPadding: 10
                    enabled: line.on || root.picks.length < 3
                    opacity: enabled ? 1 : 0.45
                    text: line.modelData.rumour
                    onClicked: Expedition.toggle(line.index)
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: line.on
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { color: choose.hovered || choose.visualFocus ? "#0cf4f0e6" : "transparent" }
                    contentItem: RowLayout {
                        spacing: 12
                        Tick { Layout.alignment: Qt.AlignTop; Layout.topMargin: 2; on: line.on; accent: root.inks[line.modelData.rank] }
                        Column {
                            Layout.fillWidth: true
                            spacing: 2
                            Words { width: parent.width; elide: Text.ElideRight; text: line.modelData.rumour; font.weight: Font.DemiBold; color: line.on ? Theme.ink : Theme.soft }
                            Words { width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 14; text: line.modelData.map + ". " + line.modelData.gives + "."; color: Theme.dim }
                        }
                        Words { Layout.alignment: Qt.AlignTop; text: line.modelData.rank; font.weight: Font.DemiBold; font.pixelSize: 16; color: root.inks[line.modelData.rank] }
                    }
                }
            }
        }

        Flickable {
            anchors { fill: parent; topMargin: 56 }
            visible: view.index > 0
            contentHeight: (view.index === 1 ? runes : setups).height + 24
            clip: true; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: Bar {}

            Column {
                id: runes
                visible: view.index === 1
                width: panel.width - 12
                Words { text: "Chain runes in this order"; topPadding: 6; bottomPadding: 8; font.weight: Font.DemiBold }
                Repeater {
                    model: root.facts.runes
                    Item {
                        id: rune
                        required property int index
                        required property string modelData
                        width: runes.width; height: 40
                        Rectangle { width: parent.width; height: 1; color: Theme.line }
                        Words { anchors.verticalCenter: parent.verticalCenter; text: rune.index + 1; font.weight: Font.DemiBold; color: "#8fd6f2" }
                        Words { x: 30; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 30; elide: Text.ElideRight; text: rune.modelData; color: Theme.soft }
                    }
                }
                Words { width: parent.width; topPadding: 4; wrapMode: Text.WordWrap; lineHeight: 1.18; text: root.facts.runeRule; color: Theme.dim }
                Words { text: "Watch out for"; topPadding: 26; bottomPadding: 4; font.weight: Font.DemiBold; color: "#ff9c86" }
                Repeater {
                    model: root.facts.avoid
                    Words { required property string modelData; width: runes.width; topPadding: 4; bottomPadding: 4; wrapMode: Text.WordWrap; lineHeight: 1.18; text: modelData; color: Theme.dim }
                }
                Words { text: "Sagas"; topPadding: 26; bottomPadding: 8; font.weight: Font.DemiBold }
                Repeater {
                    model: root.facts.sagas
                    Item {
                        id: saga
                        required property var modelData
                        width: runes.width; height: 62
                        Rectangle { width: parent.width; height: 1; color: Theme.line }
                        Words { y: 10; text: saga.modelData.name; color: Theme.soft; font.weight: Font.DemiBold }
                        Words { y: 32; width: parent.width - 30; elide: Text.ElideRight; font.pixelSize: 14; text: saga.modelData.does + ". " + saga.modelData.rule; color: Theme.dim }
                        Words { anchors.right: parent.right; y: 10; text: saga.modelData.rank; font.weight: Font.DemiBold; font.pixelSize: 16; color: root.inks[saga.modelData.rank] }
                    }
                }
                Words { width: parent.width; topPadding: 6; wrapMode: Text.WordWrap; font.pixelSize: 13; text: root.facts.rankedBy; color: "#98948b" }
            }

            Column {
                id: setups
                visible: view.index === 2
                width: panel.width - 12
                Repeater {
                    model: Expedition.setups
                    Column {
                        id: setup
                        required property int index
                        required property var modelData
                        width: setups.width
                        Rectangle { width: parent.width; height: 1; color: Theme.line; visible: setup.index > 0 }
                        Text { width: parent.width; topPadding: 16; wrapMode: Text.WordWrap; text: setup.modelData.goal; font.family: Theme.display; font.pixelSize: 21; color: Theme.ink }
                        Words { topPadding: 5; bottomPadding: 6; text: setup.modelData.tablet + " with at least two of"; color: Theme.dim }
                        Repeater {
                            model: setup.modelData.rolls
                            Words { required property string modelData; width: setups.width; topPadding: 3; bottomPadding: 3; wrapMode: Text.WordWrap; text: modelData; color: "#b9cfe8" }
                        }
                        TextButton { leftPadding: 0; font.weight: Font.DemiBold; text: Expedition.busy ? "Searching..." : "Search trade"; enabled: !Expedition.busy; onClicked: Expedition.search(setup.index) }
                    }
                }
                Words { width: parent.width; visible: !Expedition.busy && text !== ""; bottomPadding: 12; wrapMode: Text.WordWrap; text: Expedition.message; color: Theme.ink }
                Words { width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 13; text: "Setups come from player guides. For your own rolls and minimums, use the Tablets page."; color: "#98948b" }
            }
        }
    }
}
