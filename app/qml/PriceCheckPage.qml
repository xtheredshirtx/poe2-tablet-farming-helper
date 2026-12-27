import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property bool lively: true
    readonly property var item: PriceCheck.item
    readonly property bool currency: item.currency ?? false
    readonly property var glows: ({ Rare: [1, 0.72, 0.16], Unique: [1, 0.36, 0.1], Magic: [0.3, 0.42, 1], Normal: [0.8, 0.8, 0.78], Gem: [0.12, 0.85, 0.75], Currency: [0.95, 0.7, 0.35] })
    readonly property color accent: Theme.rarity[item.rarity] ?? "#f3d96b"

    Stone {
        anchors.fill: parent
        visible: PriceCheck.empty || root.currency
        lively: root.lively && visible
        glyph: 5
        glow: root.glows[root.item.rarity] ?? root.glows.Rare
        centre: root.currency ? (330 + panel.x) / 2 : Math.max(width * 0.64, 760)
        zoom: Math.min(root.currency ? 0.7 : 0.86, height * 0.00098)
    }
    Rectangle {
        anchors.fill: parent
        visible: !PriceCheck.empty && !root.currency
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.tint("#101011", Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.055)) }
            GradientStop { position: 0.5; color: "#0d0d0e" }
            GradientStop { position: 1; color: "#0a0a0b" }
        }
    }

    component Key: Rectangle {
        property alias text: cap.text
        width: Math.max(44, cap.implicitWidth + 24); height: 44; radius: 8
        color: "#1af4f0e6"; border.color: "#40f4f0e6"
        Words { id: cap; anchors.centerIn: parent; font.weight: Font.DemiBold }
    }

    Column {
        id: about
        x: 40; y: 112; width: 290
        Text { text: "Price check"; font.family: Theme.display; font.pixelSize: 50; font.letterSpacing: -1.4; color: Theme.ink }

        Column {
            visible: PriceCheck.empty
            width: 330; topPadding: 18; spacing: 18
            Words { width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.25; font.pixelSize: 16; color: Theme.soft; text: "In the game, point at an item and press one of these. Its price opens beside it, and here too." }
            Column {
                spacing: 10
                Row { spacing: 8; Key { text: "Ctrl" } Key { text: "C" } }
                Row { spacing: 8; Key { text: "Ctrl" } Key { text: "Alt" } Key { text: "C" } }
            }
            Words { width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.2; font.pixelSize: 14; color: Theme.dim; text: "Both give you a price. Adding Alt also copies the tiers, which helps to pick the modifiers that matter. The game has to be in English." }
        }

        Column {
            visible: !PriceCheck.empty
            width: parent.width; topPadding: 14
            Text { width: parent.width; wrapMode: Text.WordWrap; text: root.item.name ?? ""; font.family: Theme.display; font.pixelSize: 25; lineHeight: 1.05; color: root.accent }
            Words { visible: text !== ""; width: parent.width; topPadding: 4; wrapMode: Text.WordWrap; text: root.item.base ?? ""; font.pixelSize: 16 }
            Words { width: parent.width; topPadding: 6; wrapMode: Text.WordWrap; lineHeight: 1.15; text: root.item.about ?? ""; font.pixelSize: 14; color: Theme.dim }
            Words { visible: text !== ""; width: parent.width; topPadding: 18; wrapMode: Text.WordWrap; lineHeight: 1.2; text: root.item.problem ?? ""; font.weight: Font.DemiBold }
            Words { visible: !(root.item.tiers ?? true); width: parent.width; topPadding: 18; wrapMode: Text.WordWrap; lineHeight: 1.2; font.pixelSize: 14; color: Theme.soft; text: "Copied without tiers. Press Ctrl+Alt+C on the item for better picks." }
            Item { width: 1; height: 26 }
            AbstractButton {
                id: auto
                width: parent.width
                text: "Search as soon as I copy an item"
                onClicked: PriceCheck.automatic = !PriceCheck.automatic
                Accessible.role: Accessible.CheckBox
                Accessible.checked: PriceCheck.automatic
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                contentItem: RowLayout {
                    spacing: 12
                    Tick { Layout.alignment: Qt.AlignTop; Layout.topMargin: 2; on: PriceCheck.automatic; accent: root.accent }
                    Words { Layout.fillWidth: true; wrapMode: Text.WordWrap; lineHeight: 1.15; text: auto.text; color: auto.hovered || auto.visualFocus ? Theme.ink : Theme.soft }
                }
            }
            Words { width: parent.width; leftPadding: 30; topPadding: 3; wrapMode: Text.WordWrap; font.pixelSize: 13; lineHeight: 1.15; color: "#98948b"; text: "While this page or the popup in the game is open." }
            Item { width: 1; height: 24 }
            Words { visible: PriceCheck.recent.length > 1; text: "Checked so far"; font.weight: Font.DemiBold; bottomPadding: 6 }
        }
    }

    ListView {
        id: recent
        visible: PriceCheck.recent.length > 1
        anchors { left: parent.left; leftMargin: 32; top: about.bottom; bottom: parent.bottom; bottomMargin: 18 }
        width: 306
        clip: true; boundsBehavior: Flickable.StopAtBounds
        model: PriceCheck.recent
        ScrollBar.vertical: Bar {}
        delegate: AbstractButton {
            id: past
            required property int index
            required property var modelData
            readonly property bool on: PriceCheck.at === index
            width: recent.width - 10; height: 36
            text: modelData.name
            onClicked: PriceCheck.goTo(index)
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            background: Rectangle { radius: 7; color: past.on ? "#1ef4f0e6" : past.hovered || past.visualFocus ? "#0ef4f0e6" : "transparent" }
            contentItem: RowLayout {
                spacing: 10
                Words { Layout.fillWidth: true; leftPadding: 8; elide: Text.ElideRight; text: past.text; color: Theme.rarity[past.modelData.rarity] ?? Theme.ink }
                Words { rightPadding: 6; font.pixelSize: 14; text: past.modelData.headline.replace("About ", ""); color: Theme.dim }
            }
        }
    }

    Item {
        id: middle
        visible: !PriceCheck.empty && !root.currency
        anchors { left: parent.left; leftMargin: 370; right: panel.left; rightMargin: 34; top: parent.top; topMargin: 112; bottom: parent.bottom }
        PriceLines { anchors.fill: parent; accent: root.accent }
    }

    Item {
        id: panel
        visible: !PriceCheck.empty
        anchors { right: parent.right; rightMargin: 40; top: parent.top; topMargin: 112; bottom: parent.bottom }
        width: Math.min(410, Math.max(350, root.width * 0.28))
        readonly property var result: PriceCheck.result
        readonly property bool done: result.headline !== undefined

        Column {
            id: answer
            width: parent.width
            opacity: PriceCheck.busy || (panel.result.stale ?? false) ? 0.5 : 1
            Text { width: parent.width; wrapMode: Text.WordWrap; text: panel.done ? panel.result.headline : root.currency ? "No known price" : "Ready to search"; font.family: Theme.display; font.pixelSize: 38; font.letterSpacing: -0.8; color: panel.done ? root.accent : Theme.ink }
            Words {
                width: parent.width; topPadding: 6; wrapMode: Text.WordWrap; lineHeight: 1.2; color: Theme.soft
                text: panel.done ? panel.result.detail : root.currency ? "poe2scout has no price for it. You can still look for listings." : "The ticked lines are what a similar item must have. Change them if you like, then search."
            }
            Words { visible: text !== ""; width: parent.width; topPadding: 8; wrapMode: Text.WordWrap; lineHeight: 1.2; font.pixelSize: 14; color: "#f0b46a"; text: panel.result.warning ?? "" }
        }

        PriceOffers {
            anchors { top: answer.bottom; topMargin: 14; left: parent.left; right: parent.right; bottom: controls.top; bottomMargin: 8 }
            opacity: answer.opacity
        }

        Column {
            id: controls
            readonly property bool looser: (panel.result.none ?? false) && !(panel.result.stale ?? false) && PriceCheck.canLoosen
            readonly property bool needed: !root.currency || !panel.done
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: 18 }
            spacing: 6
            Rectangle { width: parent.width; height: 1; color: Theme.line; visible: controls.needed }
            Counter { visible: PriceCheck.ticked > 1; width: parent.width; height: 42; label: "Modifiers to match"; count: Math.min(7, PriceCheck.ticked); most: count; value: PriceCheck.needed; onPicked: n => PriceCheck.needed = n }
            RowLayout {
                visible: !root.currency
                width: parent.width
                Words { Layout.fillWidth: true; text: "Rolls at least" }
                Choice { Layout.preferredWidth: 180; implicitHeight: 36; name: "Rolls at least this much of yours"; options: ["80%", "90%", "Same"]; index: PriceCheck.closeness; onPicked: i => PriceCheck.closeness = i }
            }
            TextButton { visible: controls.needed; width: parent.width; primary: true; text: PriceCheck.busy ? "Searching..." : controls.looser ? "Search more loosely" : panel.result.stale ? "Search again" : "Find similar items"; enabled: !PriceCheck.busy && !root.item.problem; onClicked: controls.looser ? PriceCheck.loosen() : PriceCheck.search() }
            Words { visible: text !== ""; width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 14; text: PriceCheck.busy ? "" : PriceCheck.message }
            TextButton { visible: PriceCheck.hasPage && !root.currency; width: parent.width; text: "Open these on the trade site"; onClicked: PriceCheck.openPage() }
            Words { width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 13; lineHeight: 1.15; color: "#98948b"; visible: controls.needed; text: "Asking prices, not sales. Items often sell for less." }
        }
    }
}
