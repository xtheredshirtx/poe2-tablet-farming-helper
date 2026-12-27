import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property bool lively: true
    readonly property var tablet: Tablets.current
    readonly property var plan: tablet.plan
    readonly property real gap: width - 390 - panel.width - 40

    Stone {
        anchors.fill: parent
        lively: root.lively
        glyph: root.tablet.glyph; glow: root.tablet.glow
        centre: 390 + root.gap / 2
        zoom: Math.min(0.72, root.gap * 0.86 / (0.555 * height))
    }

    Flickable {
        x: 40; y: 108; width: 350; height: parent.height - y - 140
        contentHeight: story.height; clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: Bar {}
        Column {
            id: story
            width: 326
            Text { width: parent.width; text: root.tablet.short + "\nTablet"; font.family: Theme.display; font.pixelSize: 50; font.letterSpacing: -1.4; lineHeight: 0.92; color: Theme.ink }
            Words { width: parent.width; text: root.tablet.does; wrapMode: Text.WordWrap; font.pixelSize: 16; lineHeight: 1.2; color: Theme.soft; topPadding: 16; bottomPadding: 16 }
            Repeater {
                model: [
                    ["Start cheap", root.plan.budget_setup],
                    ["Go bigger", root.plan.high_investment_setup],
                    ["Several on one map", root.tablet.stacking.join("\n")],
                    ["You get", root.plan.rewards],
                    ["Avoid", root.plan.avoid.join(". ") + "."],
                    ["Good to know", (root.plan.warnings ?? []).join("\n")]
                ].filter(e => e[1] !== "")
                Column {
                    id: part
                    required property var modelData
                    width: story.width
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                    Words { text: part.modelData[0]; topPadding: 12; font.weight: Font.DemiBold }
                    Words { width: parent.width; text: part.modelData[1]; wrapMode: Text.WordWrap; lineHeight: 1.18; topPadding: 3; bottomPadding: 14; color: Theme.dim }
                }
            }
            Words { width: parent.width; text: "Advice comes from player guides, so treat it as opinion."; wrapMode: Text.WordWrap; font.pixelSize: 13; color: "#98948b" }
        }
    }

    Item {
        id: panel
        anchors { right: parent.right; rightMargin: 40; top: parent.top; topMargin: 108; bottom: parent.bottom; bottomMargin: 138 }
        width: Math.min(500, Math.max(430, root.width * 0.34))

        Choice {
            id: view
            objectName: "tabletSection"
            width: parent.width
            name: "What to show"
            options: ["Farming", "All rolls", "Unique tablets"]
            onPicked: i => index = i
        }
        Connections { target: Tablets; function onChanged() { rolls.positionViewAtBeginning() } }

        ListView {
            id: rolls
            anchors { top: view.bottom; topMargin: 8; left: parent.left; right: parent.right; bottom: buy.top; bottomMargin: 8 }
            visible: view.index === 1
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: Tablets.rowCount
            ScrollBar.vertical: Bar {}
            delegate: Item {
                id: line
                required property int index
                readonly property var roll: Tablets.revision >= 0 ? Tablets.row(index) : ({})
                readonly property bool first: index === 0 || Tablets.row(index - 1).section !== roll.section
                readonly property bool risky: roll.rating === "Avoid"
                width: rolls.width - 12
                height: body.height

                Column {
                    id: body
                    width: parent.width
                    Words { visible: line.first; height: 40; verticalAlignment: Text.AlignBottom; bottomPadding: 8; text: line.roll.section; font.pixelSize: 14; color: Theme.dim }
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                    AbstractButton {
                        id: choose
                        width: parent.width
                        topPadding: 10; bottomPadding: line.roll.picked && line.roll.adjustable ? 4 : 10
                        text: line.roll.text
                        onClicked: Tablets.toggle(line.index)
                        Accessible.role: Accessible.CheckBox
                        Accessible.checked: line.roll.picked
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        background: Rectangle { color: choose.hovered || choose.visualFocus ? "#0cf4f0e6" : "transparent" }
                        contentItem: RowLayout {
                            spacing: 12
                            Tick { Layout.alignment: Qt.AlignTop; Layout.topMargin: 1; on: line.roll.picked; accent: root.tablet.accent }
                            Column {
                                Layout.fillWidth: true
                                spacing: 2
                                Words { width: parent.width; wrapMode: Text.WordWrap; text: line.roll.text; color: line.roll.picked ? Theme.ink : Theme.soft }
                                Words { width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 13; text: line.roll.warning !== "" ? line.roll.warning : line.roll.useful; color: line.risky ? "#ff9c86" : "#98948b" }
                            }
                            Words { Layout.alignment: Qt.AlignTop; text: line.roll.rating; font.weight: Font.DemiBold; color: line.risky ? "#ff9c86" : line.roll.rating[0] === "S" ? root.tablet.accent : Theme.dim }
                        }
                    }
                    Item {
                        visible: line.roll.picked && line.roll.adjustable
                        width: parent.width; height: 64
                        Roll {
                            x: 30; width: parent.width - 30; height: 56
                            label: "Lowest roll"
                            from: line.roll.low ?? 0; to: line.roll.high ?? 1; value: line.roll.value ?? 0
                            shown: line.roll.value === line.roll.high ? line.roll.high + line.roll.unit + " only" : line.roll.value + line.roll.unit + " to " + line.roll.high + line.roll.unit
                            accent: root.tablet.accent; fillEnd: true
                            onPicked: v => Tablets.setRoll(line.index, v)
                        }
                    }
                }
            }
        }

        TabletGoals {
            anchors.fill: rolls
            visible: view.index === 0
            accent: root.tablet.accent
            onOpened: view.index = 1
        }

        Column {
            id: buy
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: view.index < 2
            spacing: 6
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            RowLayout {
                width: parent.width
                visible: view.index === 1 && !naming.visible
                Words { Layout.fillWidth: true; text: Tablets.picked === 0 ? "Tick the rolls you want" : Tablets.picked === 1 ? "1 roll picked" : Tablets.picked + " rolls picked"; font.weight: Font.DemiBold }
                TextButton { text: "Players' picks"; onClicked: Tablets.pickSuggested() }
                TextButton { text: "Clear"; enabled: Tablets.picked > 0; onClicked: Tablets.clear() }
                TextButton { text: "Save"; font.weight: Font.DemiBold; enabled: Tablets.picked > 0; Accessible.name: "Save these rolls as your own search"; onClicked: { naming.visible = true; title.forceActiveFocus() } }
            }
            RowLayout {
                id: naming
                visible: false
                width: parent.width
                function done() { if (title.text.trim() === "") return; Tablets.saveGoal(title.text); title.clear(); visible = false; view.index = 0 }
                Find { id: title; Layout.fillWidth: true; maximumLength: 40; placeholderText: "Name for this search"; onAccepted: naming.done(); Keys.onEscapePressed: naming.visible = false }
                TextButton { text: "Save"; font.weight: Font.DemiBold; enabled: title.text.trim() !== ""; onClicked: naming.done() }
                TextButton { text: "Cancel"; onClicked: naming.visible = false }
            }
            RowLayout {
                width: parent.width; spacing: 10
                AbstractButton {
                    id: any
                    Layout.fillWidth: true; implicitHeight: 36
                    enabled: Tablets.canBeAny; opacity: enabled ? 1 : 0.4
                    text: "Any kind of tablet"
                    onClicked: Tablets.anyTablet = !Tablets.anyTablet
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: Tablets.anyTablet
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Row { spacing: 12; Tick { anchors.verticalCenter: parent.verticalCenter; on: Tablets.anyTablet; accent: root.tablet.accent } Words { anchors.verticalCenter: parent.verticalCenter; text: any.text; color: any.hovered ? Theme.ink : Theme.soft } }
                }
                Drop { Layout.preferredWidth: 190; implicitHeight: 38; name: "Corrupted"; names: ["Corrupted or not", "Not corrupted", "Corrupted"]; currentIndex: Tablets.corrupted; onActivated: i => Tablets.corrupted = i }
            }
            Counter { width: parent.width; height: 40; most: Math.max(1, Math.min(4, Tablets.picked)); value: Tablets.needed; onPicked: n => Tablets.needed = n }
            TextButton { width: parent.width; primary: true; text: Tablets.busy ? "Searching..." : Tablets.picked === 0 ? "Search trade for any " + root.tablet.name : Tablets.anyTablet ? "Search every kind of tablet" : "Search trade"; enabled: !Tablets.busy; onClicked: Tablets.search() }
            Words { width: parent.width; height: 20; text: Tablets.busy ? "" : Tablets.message; elide: Text.ElideRight; horizontalAlignment: Text.AlignHCenter; font.pixelSize: 14; color: Theme.soft }
        }

        Flickable {
            anchors { top: view.bottom; topMargin: 8; left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: view.index === 2
            contentHeight: named.height; clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: Bar {}
            Column {
                id: named
                width: parent.width - 12
                Words { visible: root.tablet.uniques.length === 0; width: parent.width; topPadding: 18; wrapMode: Text.WordWrap; text: "There is no unique " + root.tablet.name + " in this league."; color: Theme.dim }
                Repeater {
                    model: root.tablet.uniques
                    Column {
                        id: unique
                        required property int index
                        required property var modelData
                        width: named.width
                        Text { topPadding: 16; text: unique.modelData.name; font.family: Theme.display; font.pixelSize: 21; color: "#e2a368" }
                        Words { width: parent.width; topPadding: 6; wrapMode: Text.WordWrap; lineHeight: 1.18; text: unique.modelData.text.replace(/; /g, "\n"); color: Theme.soft }
                        Words { width: parent.width; topPadding: 6; visible: text !== ""; wrapMode: Text.WordWrap; font.pixelSize: 13; text: unique.modelData.warning ?? ""; color: "#98948b" }
                        TextButton { leftPadding: 0; text: Tablets.busy ? "Searching..." : "Search trade"; font.weight: Font.DemiBold; enabled: !Tablets.busy; onClicked: Tablets.searchUnique(unique.index) }
                        Rectangle { width: parent.width; height: 1; color: Theme.line }
                    }
                }
                Words { width: parent.width; topPadding: 12; text: Tablets.busy ? "" : Tablets.message; wrapMode: Text.WordWrap; font.pixelSize: 14; color: Theme.soft }
            }
        }
    }

    Strip {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        items: Tablets.list; index: Tablets.index
        note: Farms.footnote; credit: "Ratings beside each roll are player opinion."
        onPicked: i => Tablets.index = i
    }
}
