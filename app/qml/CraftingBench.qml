import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    readonly property var kind: Crafting.kinds[Crafting.kind]
    readonly property var chosenOrb: Crafting.orbs[Crafting.orb]

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: "#17150f" }
            GradientStop { position: 0.45; color: "#0d0d0e" }
            GradientStop { position: 1; color: "#0a0a0b" }
        }
    }

    // What to craft
    ColumnLayout {
        id: sidebar
        x: 40; y: 112; width: 270; height: parent.height - y
        spacing: 0
        Text { text: "Crafting"; font.family: Theme.display; font.pixelSize: 50; font.letterSpacing: -1.4; color: Theme.ink }
        Words { Layout.fillWidth: true; text: root.kind.name; elide: Text.ElideRight; font.pixelSize: 16; color: "#e0b27a"; topPadding: 4; bottomPadding: 14 }
        Find { id: kindSearch; Layout.fillWidth: true; placeholderText: "Find an item type" }
        ListView {
            id: kinds
            readonly property var shown: Crafting.kinds.map((k, i) => ({ i: i, k: k })).filter(e => (e.k.name + " " + e.k.category).toLowerCase().includes(kindSearch.text.trim().toLowerCase()))
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.topMargin: 6
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: shown
            bottomMargin: 20
            ScrollBar.vertical: Bar {}
            Component.onCompleted: positionViewAtIndex(Crafting.kind, ListView.Center)
            Connections { target: root; function onKindChanged() { const at = kinds.shown.findIndex(e => e.i === Crafting.kind); if (at >= 0) kinds.positionViewAtIndex(at, ListView.Contain) } }
            delegate: Column {
                id: type
                required property int index
                required property var modelData
                readonly property bool on: Crafting.kind === modelData.i
                width: kinds.width - 12
                Words { visible: type.index === 0 || kinds.shown[type.index - 1]?.k.category !== type.modelData.k.category; height: 40; verticalAlignment: Text.AlignBottom; bottomPadding: 5; text: type.modelData.k.category; font.pixelSize: 13; color: "#98948b" }
                AbstractButton {
                    id: pick
                    width: parent.width; height: 34
                    text: type.modelData.k.name
                    onClicked: Crafting.kind = type.modelData.i
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { radius: 6; color: type.on ? "#1ef4f0e6" : pick.hovered || pick.visualFocus ? "#0ef4f0e6" : "transparent" }
                    contentItem: Item {
                        Words { id: nameText; x: 10; anchors.verticalCenter: parent.verticalCenter; text: type.modelData.k.short; font.weight: type.on ? Font.DemiBold : Font.Normal; color: type.on ? Theme.ink : Theme.soft }
                        Words { anchors { left: nameText.right; leftMargin: 8; right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; font.pixelSize: 13; text: type.modelData.k.detail; color: Theme.dim }
                    }
                }
            }
        }
    }

    Item {
        id: main
        anchors { left: sidebar.right; leftMargin: 44; right: parent.right; rightMargin: 28; top: parent.top; topMargin: 112; bottom: parent.bottom }

        RowLayout {
            id: toolbar
            width: parent.width - 12; spacing: 14
            Choice { id: view; objectName: "craftingSection"; Layout.fillWidth: true; Layout.preferredWidth: 560; Layout.maximumWidth: 560; name: "Crafting section"; options: ["Modifiers", "Bases", "Essences", "Currency", "Guides"]; onPicked: i => index = i; onIndexChanged: if (index === 2 || index === 3) Crafting.needPrices() }
            Item { Layout.fillWidth: true; Layout.preferredWidth: 1 }
            Find { visible: view.index < 4; Layout.preferredWidth: 230; placeholderText: ["Find a modifier", "Find a base", "Find an essence", "Find currency or omens"][Math.min(3, view.index)]; onTextChanged: Crafting.search = text }
        }

        // Modifiers
        Item {
            anchors { top: toolbar.bottom; topMargin: 18; left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: view.index === 0
            RowLayout {
                id: tools
                width: parent.width - 12; spacing: 22
                Roll { Layout.preferredWidth: 230; Layout.alignment: Qt.AlignTop; label: "Item level"; from: 1; to: 100; value: Crafting.itemLevel; shown: Crafting.itemLevel; accent: "#e0b27a"; onPicked: v => Crafting.itemLevel = v }
                Column {
                    Layout.fillWidth: true; Layout.maximumWidth: 330; spacing: 4
                    Words { text: "Crafting with"; font.pixelSize: 13; color: Theme.dim }
                    Drop { width: parent.width; height: 38; name: "Crafting with"; names: Crafting.orbs.map(o => o.name); currentIndex: Crafting.orb; onActivated: i => Crafting.orb = i }
                }
                Column {
                    Layout.preferredWidth: 200; spacing: 4
                    Words { text: "Where it comes from"; font.pixelSize: 13; color: Theme.dim }
                    Drop { width: parent.width; height: 38; name: "Where it comes from"; names: Crafting.sources.map(s => s === "" ? "Ordinary crafting" : s); currentIndex: Crafting.sources.indexOf(Crafting.source); onActivated: i => Crafting.source = Crafting.sources[i] }
                }
                Item { Layout.fillWidth: true }
            }
            RowLayout {
                anchors { top: tools.bottom; topMargin: 16; left: parent.left; right: parent.right; bottom: foot.top; bottomMargin: 6 }
                spacing: 30
                ModPool { objectName: "prefixPool"; Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1; title: Crafting.source === "Corrupted" ? "Corrupted enchantments" : "Prefixes"; rows: Crafting.prefixes; note: Crafting.search !== "" ? "Nothing matches your search." : "None with these settings." }
                ModPool { visible: Crafting.source !== "Corrupted"; Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1; title: "Suffixes"; rows: Crafting.suffixes; note: Crafting.search !== "" ? "Nothing matches your search." : "None with these settings." }
            }
            Words {
                id: foot
                anchors { left: parent.left; right: parent.right; rightMargin: 12; bottom: parent.bottom; bottomMargin: 16 }
                wrapMode: Text.WordWrap; font.pixelSize: 13; color: "#98948b"
                text: (Crafting.outOfReach > 0 ? Crafting.outOfReach + " more cannot roll at this item level or with this orb. " : "") + "Longer bars are more common. " + Crafting.about
            }
        }

        // Bases
        ListView {
            id: bases
            anchors { top: toolbar.bottom; topMargin: 14; left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: view.index === 1
            clip: true; boundsBehavior: Flickable.StopAtBounds
            model: Crafting.bases
            bottomMargin: 24
            ScrollBar.vertical: Bar {}
            delegate: Column {
                id: base
                required property var modelData
                width: bases.width - 12
                Item {
                    width: parent.width; height: Math.max(name.height, facts.height, level.height) + 20
                    Words { id: name; y: 10; width: parent.width * 0.27; wrapMode: Text.WordWrap; text: base.modelData.name; font.weight: Font.DemiBold }
                    Column {
                        id: facts
                        anchors { left: name.right; leftMargin: 20; right: level.left; rightMargin: 20 } y: 10; spacing: 2
                        Words { width: parent.width; visible: text !== ""; wrapMode: Text.WordWrap; text: base.modelData.implicit; color: "#b9cfe8" }
                        Words { width: parent.width; visible: text !== ""; wrapMode: Text.WordWrap; font.pixelSize: 14; text: base.modelData.facts; color: Theme.dim }
                    }
                    Words { id: level; anchors.right: parent.right; y: 10; text: "level " + base.modelData.level; color: Theme.dim }
                }
                Rectangle { width: parent.width; height: 1; color: Theme.line }
            }
            Words { visible: bases.count === 0; y: 10; text: "Nothing matches your search."; color: Theme.dim }
        }

        // Essences
        ListView {
            id: essences
            anchors { top: toolbar.bottom; topMargin: 14; left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: view.index === 2
            clip: true; boundsBehavior: Flickable.StopAtBounds
            model: Crafting.essences
            bottomMargin: 24
            ScrollBar.vertical: Bar {}
            header: Words {
                width: essences.width - 12; bottomPadding: 14; wrapMode: Text.WordWrap; lineHeight: 1.18; color: Theme.dim
                text: "What each essence and alloy guarantees on " + root.kind.short + ". Perfect and corrupted essences and alloys replace a modifier on a rare item. The others turn a magic item rare."
            }
            delegate: Column {
                id: essence
                required property int index
                required property var modelData
                width: essences.width - 12
                Words { visible: essence.index === 0 || Crafting.essences[essence.index - 1]?.kind !== essence.modelData.kind; height: essence.index === 0 ? 24 : 46; verticalAlignment: Text.AlignBottom; bottomPadding: 8; text: essence.modelData.kind; font.pixelSize: 14; color: Theme.dim }
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Item {
                    width: parent.width; height: Math.max(20, gives.height) + 20
                    Words { y: 10; width: parent.width * 0.36; elide: Text.ElideRight; text: essence.modelData.name; font.weight: Font.DemiBold }
                    Words { id: gives; y: 10; x: parent.width * 0.38; width: parent.width * 0.42; wrapMode: Text.WordWrap; text: essence.modelData.text; color: "#b9cfe8" }
                    Words { anchors { right: cost.left; rightMargin: 14 } y: 11; font.pixelSize: 13; text: essence.modelData.side; color: "#98948b"; visible: main.width > 760 }
                    Words { id: cost; anchors.right: parent.right; y: 10; width: 84; horizontalAlignment: Text.AlignRight; text: Crafting.billRevision >= 0 ? Crafting.price(essence.modelData.name) : ""; color: Theme.soft }
                }
            }
            Words { visible: essences.count === 0; y: 90; text: Crafting.search !== "" ? "Nothing matches your search." : "No essence works on this item."; color: Theme.dim }
        }

        // Currency and the bill
        Item {
            anchors { top: toolbar.bottom; topMargin: 14; left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: view.index === 3
            ListView {
                id: orbs
                anchors { left: parent.left; top: parent.top; bottom: parent.bottom; right: receipt.left; rightMargin: 26 }
                clip: true; boundsBehavior: Flickable.StopAtBounds
                model: Crafting.currency
                bottomMargin: 24
                ScrollBar.vertical: Bar {}
                delegate: Column {
                    id: orb
                    required property int index
                    required property var modelData
                    readonly property int count: Crafting.billRevision >= 0 ? Crafting.inBill(modelData.name) : 0
                    width: orbs.width - 12
                    Words { visible: orb.index === 0 || Crafting.currency[orb.index - 1]?.section !== orb.modelData.section; height: orb.index === 0 ? 28 : 48; verticalAlignment: Text.AlignBottom; bottomPadding: 8; text: orb.modelData.section; font.pixelSize: 14; color: Theme.dim }
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                    RowLayout {
                        width: parent.width; spacing: 12
                        Column {
                            Layout.fillWidth: true; topPadding: 9; bottomPadding: 10; spacing: 2
                            Words { width: parent.width; elide: Text.ElideRight; text: orb.modelData.name; font.weight: Font.DemiBold }
                            Words { width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 14; lineHeight: 1.12; text: orb.modelData.text.replace("While this item is active in your inventory your next", "Your next").replace("While this item is active in your inventory the next", "The next"); color: Theme.dim }
                            Words { width: parent.width; visible: text !== ""; wrapMode: Text.WordWrap; font.pixelSize: 13; text: orb.modelData.limits; color: "#e0b27a" }
                        }
                        Words { horizontalAlignment: Text.AlignRight; text: Crafting.billRevision >= 0 ? Crafting.price(orb.modelData.name) : ""; color: Theme.soft }
                        TextButton { Layout.preferredWidth: 40; text: "+"; font.pixelSize: 20; Accessible.name: "Add " + orb.modelData.name + " to the bill"; onClicked: Crafting.addToBill(orb.modelData.name, 1) }
                    }
                }
                Words { visible: orbs.count === 0; y: 10; text: "Nothing matches your search."; color: Theme.dim }
            }
            Rectangle {
                id: receipt
                anchors { right: parent.right; rightMargin: 12; top: parent.top }
                width: Math.min(320, main.width * 0.36)
                height: Math.min(parent.height - 24, sums.height + 40)
                radius: 10; color: Theme.panel
                Column {
                    id: sums
                    x: 20; y: 20; width: parent.width - 40
                    Text { text: "What it will cost"; font.family: Theme.display; font.pixelSize: 21; color: Theme.ink }
                    Words { width: parent.width; visible: Crafting.bill.length === 0; topPadding: 8; bottomPadding: 8; wrapMode: Text.WordWrap; lineHeight: 1.18; text: "Press + beside anything you plan to use and the total adds up here."; color: Theme.dim }
                    Flickable {
                        width: parent.width; height: Math.min(contentHeight, main.height - 330); clip: true
                        contentHeight: owedList.height
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: Bar {}
                      Column {
                        id: owedList
                        width: parent.width
                       Repeater {
                        model: Crafting.bill
                        delegate: RowLayout {
                            id: owed
                            required property var modelData
                            width: owedList.width; height: 58; spacing: 0
                            Column {
                                Layout.fillWidth: true
                                Words { width: parent.width; elide: Text.ElideRight; text: owed.modelData.name }
                                Words { font.pixelSize: 13; text: owed.modelData.price !== "" ? owed.modelData.price : "no price"; color: Theme.dim }
                            }
                            TextButton { Layout.preferredWidth: 32; leftPadding: 0; rightPadding: 0; text: "\u2212"; Accessible.name: "One fewer " + owed.modelData.name; onClicked: Crafting.addToBill(owed.modelData.name, -1) }
                            Words { Layout.preferredWidth: 26; horizontalAlignment: Text.AlignHCenter; text: owed.modelData.count; font.weight: Font.DemiBold }
                            TextButton { Layout.preferredWidth: 32; leftPadding: 0; rightPadding: 0; text: "+"; Accessible.name: "One more " + owed.modelData.name; onClicked: Crafting.addToBill(owed.modelData.name, 1) }
                        }
                       }
                      }
                    }
                    Rectangle { width: parent.width; height: 1; color: Theme.line; visible: Crafting.bill.length > 0 }
                    Words { width: parent.width; visible: Crafting.bill.length > 0; topPadding: 12; wrapMode: Text.WordWrap; text: Crafting.billTotal; font.pixelSize: 18; font.weight: Font.DemiBold }
                    Words { width: parent.width; topPadding: 8; wrapMode: Text.WordWrap; font.pixelSize: 13; text: Crafting.pricesBusy ? "Updating prices..." : Crafting.priceNote; color: Theme.dim }
                    Row {
                        x: -8
                        TextButton { text: "Update prices"; enabled: !Crafting.pricesBusy; onClicked: Crafting.updatePrices() }
                        TextButton { visible: Crafting.bill.length > 0; text: "Clear"; onClicked: Crafting.clearBill() }
                    }
                }
            }
        }

        // Guides
        Item {
            id: help
            property int index: 0
            readonly property var guide: Crafting.guides[index]
            anchors { top: toolbar.bottom; topMargin: 14; left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: view.index === 4
            ListView {
                id: titles
                width: Math.min(320, parent.width * 0.36); height: parent.height
                clip: true; boundsBehavior: Flickable.StopAtBounds
                model: Crafting.guides
                ScrollBar.vertical: Bar {}
                delegate: AbstractButton {
                    id: chapter
                    required property int index
                    required property var modelData
                    readonly property bool on: help.index === index
                    width: titles.width - 12
                    padding: 11
                    text: modelData.title
                    onClicked: { help.index = index; steps.contentY = 0 }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { radius: 8; color: chapter.on ? "#1ef4f0e6" : chapter.hovered || chapter.visualFocus ? "#0ef4f0e6" : "transparent" }
                    contentItem: Words { text: chapter.text; wrapMode: Text.WordWrap; lineHeight: 1.12; font.weight: chapter.on ? Font.DemiBold : Font.Normal; color: chapter.on ? Theme.ink : Theme.soft }
                }
            }
            Flickable {
                id: steps
                anchors { left: titles.right; leftMargin: 32; right: parent.right; top: parent.top; bottom: parent.bottom }
                clip: true; boundsBehavior: Flickable.StopAtBounds
                contentHeight: page.height + 30
                ScrollBar.vertical: Bar {}
                Column {
                    id: page
                    width: Math.min(680, steps.width - 16)
                    Text { width: parent.width; wrapMode: Text.WordWrap; text: help.guide.title; font.family: Theme.display; font.pixelSize: 30; font.letterSpacing: -0.5; color: Theme.ink }
                    Words { width: parent.width; topPadding: 6; bottomPadding: 18; wrapMode: Text.WordWrap; text: help.guide.goal; font.pixelSize: 16; color: Theme.dim }
                    Repeater {
                        model: help.guide.steps
                        Item {
                            id: step
                            required property int index
                            required property string modelData
                            width: page.width; height: said.height + 14
                            Words { text: step.index + 1; font.weight: Font.DemiBold; font.pixelSize: 16; color: "#e0b27a" }
                            Words { id: said; x: 34; width: parent.width - 34; wrapMode: Text.WordWrap; lineHeight: 1.25; font.pixelSize: 16; text: step.modelData; color: Theme.soft }
                        }
                    }
                    Words { width: parent.width; topPadding: 12; wrapMode: Text.WordWrap; font.pixelSize: 14; text: help.guide.confidence === "official" ? "Official patch notes, Grinding Gear Games." : "From " + help.guide.credit + ". Made before 1.0, so check prices and the first guide."; color: Theme.dim }
                    TextButton { visible: help.guide.link !== ""; leftPadding: 0; font.weight: Font.DemiBold; text: help.guide.confidence === "official" ? "Read the patch notes" : "Watch the video"; onClicked: Crafting.openGuide(help.index) }
                }
            }
        }
    }
}
