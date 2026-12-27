import QtQuick

Item {
    id: root
    property bool lively: true
    readonly property var farm: Farms.current

    Stone { anchors.fill: parent; lively: root.lively; glyph: root.farm.glyph; glow: root.farm.glow; zoom: Math.min(0.8, (height - 126) * 0.00104 + 0.02) }

    Column {
        x: 40; y: 112; width: 350
        Text { width: parent.width; text: root.farm.title; wrapMode: Text.WordWrap; font.family: Theme.display; font.pixelSize: 58; font.letterSpacing: -1.6; lineHeight: 0.92; color: Theme.ink }
        Item { width: 1; height: 20 }
        Text { width: 330; text: root.farm.plan; wrapMode: Text.WordWrap; font.family: Theme.body; font.pixelSize: 16; lineHeight: 1.25; color: Theme.soft }
        Item { width: 1; height: 30 }
        Repeater {
            model: root.farm.facts
            Item {
                id: fact
                required property var modelData
                width: 290; height: 44
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Text { anchors.verticalCenter: parent.verticalCenter; text: fact.modelData[0]; font.family: Theme.body; font.pixelSize: 15; color: Theme.dim }
                Text { anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: 190; horizontalAlignment: Text.AlignRight; elide: Text.ElideRight; text: fact.modelData[1]; font.family: Theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; color: Theme.ink }
            }
        }
    }

    Column {
        anchors { right: parent.right; rightMargin: 40 }
        y: 118; width: 330
        Text { text: root.farm.tablet + (root.farm.perMap > 1 ? ", " + ["", "", "two", "three"][root.farm.perMap] + " per map" : ""); font.family: Theme.body; font.pixelSize: 16; font.weight: Font.DemiBold; color: Theme.ink }
        Text { text: "Drag to set the lowest roll you will accept."; font.family: Theme.body; font.pixelSize: 14; color: Theme.dim; topPadding: 3; bottomPadding: 18 }
        Repeater {
            model: 4
            Roll {
                required property int index
                readonly property var roll: Farms.rolls[index]
                width: 330; height: 62
                label: roll.label
                from: roll.low; to: roll.high; value: roll.value
                shown: roll.value === roll.high ? roll.high + roll.unit + " only" : roll.value + roll.unit + " to " + roll.high + roll.unit
                accent: root.farm.accent; fillEnd: true
                onPicked: v => Farms.setRoll(index, v)
            }
        }
        Counter { width: 330; height: 48; value: Farms.needed; onPicked: n => Farms.needed = n }
        Item { width: 1; height: 12 }
        TextButton { width: 330; primary: true; text: Farms.busy ? "Searching..." : "Search trade"; enabled: !Farms.busy; onClicked: Farms.searchTrade() }
        TextButton { width: 330; text: "Copy as a checklist"; onClicked: Farms.copyChecklist() }
        Text { width: 330; text: Farms.message; visible: text !== "" && !Farms.busy; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; font.family: Theme.body; font.pixelSize: 14; color: Theme.soft }
    }

    Strip {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        items: Farms.list; index: Farms.index
        note: Farms.footnote; credit: Farms.estimates
        onPicked: i => Farms.index = i
    }
}
