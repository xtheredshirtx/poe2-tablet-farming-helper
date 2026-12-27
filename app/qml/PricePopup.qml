import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The price check over the game: small, always on top, and never takes the keyboard.
Window {
    id: root
    readonly property var item: PriceCheck.item
    readonly property var result: PriceCheck.result
    readonly property bool currency: item.currency ?? false
    readonly property bool done: result.headline !== undefined
    readonly property color accent: Theme.rarity[item.rarity] ?? "#f3d96b"
    property int tab: 0

    objectName: "pricePopup"
    width: 392; height: 640
    visible: false
    color: "transparent"
    title: "Price check"
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus
    Component.onCompleted: GamePopup.attach(root)

    component Small: AbstractButton {
        id: small
        property bool on: false
        width: 30; height: 30
        opacity: enabled ? 1 : 0.3
        Accessible.name: text
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        ToolTip.visible: hovered; ToolTip.text: text; ToolTip.delay: 500
        background: Rectangle { radius: 7; color: small.on ? "#30f4f0e6" : small.hovered ? "#1cf4f0e6" : "transparent" }
    }

    Rectangle {
        anchors.fill: parent
        radius: 12
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.tint("#fa141415", Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.07)) }
            GradientStop { position: 0.4; color: "#fa0f0f10" }
        }
        border.width: 1; border.color: Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.42)

        // Drag it anywhere by its top.
        Item {
            width: parent.width; height: 74
            DragHandler {
                property point from
                target: null
                onActiveChanged: if (active) from = Qt.point(root.x, root.y)
                onActiveTranslationChanged: if (active) { root.x += activeTranslation.x; root.y += activeTranslation.y }
            }
        }

        Column {
            id: head
            x: 18; y: 13; width: parent.width - 36
            Item {
                width: parent.width; height: 30
                Text { anchors { left: parent.left; right: tools.left; rightMargin: 8; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: root.item.name ?? ""; font.family: Theme.display; font.pixelSize: 20; color: root.accent }
                Row {
                    id: tools
                    anchors.right: parent.right; anchors.rightMargin: -8
                    Small { visible: PriceCheck.recent.length > 1; enabled: PriceCheck.at < PriceCheck.recent.length - 1; text: "Item before"; onClicked: PriceCheck.goTo(PriceCheck.at + 1); contentItem: Words { text: "\u2039"; font.pixelSize: 22; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; bottomPadding: 3 } }
                    Small { visible: PriceCheck.recent.length > 1; enabled: PriceCheck.at > 0; text: "Item after"; onClicked: PriceCheck.goTo(PriceCheck.at - 1); contentItem: Words { text: "\u203A"; font.pixelSize: 22; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; bottomPadding: 3 } }
                    Small {
                        text: GamePopup.pinned ? "Let clicks in the game close it" : "Keep it open"
                        on: GamePopup.pinned
                        onClicked: GamePopup.pinned = !GamePopup.pinned
                        contentItem: Item { Rectangle { anchors.centerIn: parent; anchors.verticalCenterOffset: -3; width: 9; height: 9; radius: 5; color: GamePopup.pinned ? root.accent : Theme.dim } Rectangle { anchors.centerIn: parent; anchors.verticalCenterOffset: 5; width: 1.6; height: 8; color: GamePopup.pinned ? root.accent : Theme.dim } }
                    }
                    Small {
                        text: "Close"
                        onClicked: GamePopup.close()
                        contentItem: Item { Rectangle { anchors.centerIn: parent; width: 14; height: 1.6; rotation: 45; color: Theme.soft } Rectangle { anchors.centerIn: parent; width: 14; height: 1.6; rotation: -45; color: Theme.soft } }
                    }
                }
            }
            Words { width: parent.width; elide: Text.ElideRight; font.pixelSize: 13; color: Theme.dim; text: [root.item.base, root.item.about].filter(t => t).join(", ") }
            Text { width: parent.width; topPadding: 10; elide: Text.ElideRight; opacity: root.result.stale ? 0.5 : 1; text: PriceCheck.busy ? "Searching..." : root.done ? root.result.headline : root.item.problem ? "Not identified" : root.currency ? "No known price" : "Ready to search"; font.family: Theme.display; font.pixelSize: 31; font.letterSpacing: -0.6; color: root.done && !PriceCheck.busy ? root.accent : Theme.ink }
            Words { width: parent.width; topPadding: 3; wrapMode: Text.WordWrap; lineHeight: 1.15; font.pixelSize: 14; color: Theme.soft; text: PriceCheck.busy ? "Broad searches can take 20 seconds." : root.item.problem ? root.item.problem : PriceCheck.message !== "" ? PriceCheck.message : root.done ? root.result.detail : "" }
            Words { visible: text !== "" && !PriceCheck.busy; width: parent.width; topPadding: 5; wrapMode: Text.WordWrap; lineHeight: 1.15; font.pixelSize: 13; color: "#f0b46a"; text: root.result.warning ?? "" }
            Item { width: 1; height: 12 }
            Choice { id: tabs; visible: !root.currency && !root.item.problem; width: parent.width; implicitHeight: 38; name: "What to show"; options: ["Listings", "What to match"]; index: root.tab; onPicked: i => root.tab = i }
        }

        PriceOffers {
            visible: root.tab === 0 && !root.currency
            opacity: PriceCheck.busy || root.result.stale ? 0.45 : 1
            anchors { left: parent.left; leftMargin: 18; right: parent.right; rightMargin: 10; top: head.bottom; topMargin: 8; bottom: foot.top; bottomMargin: 8 }
        }
        PriceLines {
            visible: root.tab === 1 && !root.currency
            buttons: true; accent: root.accent
            anchors { left: parent.left; leftMargin: 18; right: parent.right; rightMargin: 10; top: head.bottom; topMargin: 4; bottom: foot.top; bottomMargin: 8 }
        }

        Column {
            id: foot
            visible: !root.currency || !root.done
            readonly property bool looser: (root.result.none ?? false) && !root.result.stale && PriceCheck.canLoosen
            anchors { left: parent.left; leftMargin: 18; right: parent.right; rightMargin: 18; bottom: parent.bottom; bottomMargin: 12 }
            spacing: 4
            Counter { visible: root.tab === 1 && PriceCheck.ticked > 1; width: parent.width; height: 38; label: "Must match"; count: Math.min(6, PriceCheck.ticked); most: count; value: PriceCheck.needed; onPicked: n => PriceCheck.needed = n }
            RowLayout {
                visible: root.tab === 1 && !root.currency
                width: parent.width
                Words { Layout.fillWidth: true; text: "Rolls at least" }
                Choice { Layout.preferredWidth: 180; implicitHeight: 34; name: "Rolls at least this much of yours"; options: ["80%", "90%", "Same"]; index: PriceCheck.closeness; onPicked: i => PriceCheck.closeness = i }
            }
            TextButton { width: parent.width; primary: true; implicitHeight: 42; text: PriceCheck.busy ? "Searching..." : foot.looser ? "Search more loosely" : root.done ? "Search again" : "Find similar items"; enabled: !PriceCheck.busy && !root.item.problem; onClicked: { root.tab = 0; foot.looser ? PriceCheck.loosen() : PriceCheck.search() } }
            TextButton { visible: PriceCheck.hasPage; width: parent.width; implicitHeight: 32; font.pixelSize: 14; text: "Open these on the trade site"; onClicked: PriceCheck.openPage() }
        }
    }
}
