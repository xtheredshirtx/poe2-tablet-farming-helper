import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: "#141412" }
            GradientStop { position: 0.45; color: "#0d0d0e" }
            GradientStop { position: 1; color: "#0a0a0b" }
        }
    }
    Text { x: 40; y: 112; text: "Settings"; font.family: Theme.display; font.pixelSize: 50; font.letterSpacing: -1.4; color: Theme.ink }

    component Part: Column {
        id: part
        property string title
        property string help
        default property alias content: inside.data
        width: 560
        Text { text: part.title; font.family: Theme.display; font.pixelSize: 22; color: Theme.ink }
        Words { visible: text !== ""; width: parent.width; topPadding: 5; wrapMode: Text.WordWrap; lineHeight: 1.18; text: part.help; color: Theme.dim }
        Item { width: 1; height: 12 }
        Column { id: inside; width: parent.width; spacing: 6 }
        Item { width: 1; height: 34 }
    }
    component Switcher: AbstractButton {
        id: switcher
        property bool on
        width: 560; height: 38
        Accessible.role: Accessible.CheckBox
        Accessible.checked: on
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        contentItem: Row {
            spacing: 12
            Tick { anchors.verticalCenter: parent.verticalCenter; on: switcher.on }
            Words { anchors.verticalCenter: parent.verticalCenter; text: switcher.text; color: switcher.hovered || switcher.visualFocus ? Theme.ink : Theme.soft }
        }
    }

    Flickable {
        anchors { left: parent.left; leftMargin: 384; right: parent.right; rightMargin: 28; top: parent.top; topMargin: 118; bottom: parent.bottom }
        contentHeight: all.height + 30
        clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: Bar {}
        Column {
            id: all
            width: parent.width
            Part {
                title: "Trade"
                help: "Used by every search and price in the app."
                RowLayout {
                    width: 560
                    Words { Layout.fillWidth: true; text: "League" }
                    Drop { Layout.preferredWidth: 300; name: "League"; names: Options.leagues; currentIndex: Options.leagues.indexOf(Options.league); onActivated: i => Options.league = Options.leagues[i] }
                }
                RowLayout {
                    width: 560
                    Words { Layout.fillWidth: true; text: "Show items sold by" }
                    Drop { Layout.preferredWidth: 300; name: "Show items sold by"; names: ["Instant buyout", "Instant buyout and in person", "In person, seller online"]; currentIndex: Options.selling; onActivated: i => Options.selling = i }
                }
            }
            Part {
                title: "Price check in the game"
                help: "Point at an item in the game and press Ctrl+C, or Ctrl+Alt+C to copy its tiers too. Its price opens beside it. The game must run in a window or windowed fullscreen, and this app must be running. It can be minimised."
                Switcher { text: "Open the popup over the game"; on: Options.popup; onClicked: Options.popup = !Options.popup }
                Switcher { text: "Search as soon as I copy an item"; on: PriceCheck.automatic; onClicked: PriceCheck.automatic = !PriceCheck.automatic }
                RowLayout {
                    width: 560; height: 44
                    enabled: Options.popup; opacity: enabled ? 1 : 0.45
                    Words { Layout.fillWidth: true; text: "Where it opens" }
                    Choice { Layout.preferredWidth: 400; name: "Where it opens"; options: ["Beside the item", "Left edge", "Right edge"]; index: Options.popupSide; onPicked: i => Options.popupSide = i }
                }
            }
            Part {
                title: "Keyboard"
                Repeater {
                    model: [["Ctrl+1 to Ctrl+9", "Go to a page"], ["Ctrl+S", "Save the loot filter"], ["Ctrl+Z, Ctrl+Y", "Undo or redo in the loot filter"], ["Ctrl+C", "Price the item you point at in the game"], ["Ctrl+Alt+C", "The same, and copy its tiers too"], ["Escape", "Close the price popup in the game"]]
                    RowLayout {
                        id: short
                        required property var modelData
                        width: 560; height: 32
                        Words { Layout.preferredWidth: 190; text: short.modelData[0]; font.weight: Font.DemiBold }
                        Words { Layout.fillWidth: true; text: short.modelData[1]; color: Theme.soft }
                    }
                }
            }
            Part {
                title: "Where the information comes from"
                help: "Data checked for patch 1.0.1 Hotfix 5. Ratings and profits are the opinion of players."
                Repeater {
                    model: [["Path of Exile trade site", "Modifiers, items and listings", "https://www.pathofexile.com/trade2"], ["poe2scout", "Currency prices", "https://poe2scout.com"], ["PoE2DB", "Tablets, Waystones and their rolls", "https://poe2db.tw"], ["Craft of Exile", "Crafting modifiers", "https://www.craftofexile.com"], ["Farm of Exile", "Farming advice", "https://farmofexile.com/poe2"], ["NeverSink", "The loot filter rules the tools understand best", "https://www.filterblade.xyz"]]
                    RowLayout {
                        id: source
                        required property var modelData
                        width: 560; height: 38
                        Words { Layout.preferredWidth: 190; text: source.modelData[0]; font.weight: Font.DemiBold }
                        Words { Layout.fillWidth: true; elide: Text.ElideRight; text: source.modelData[1]; color: Theme.soft }
                        TextButton { text: "Open"; implicitHeight: 38; Accessible.name: "Open " + source.modelData[0]; onClicked: Qt.openUrlExternally(source.modelData[2]) }
                    }
                }
            }
            Part {
                title: "About"
                help: "Version " + Qt.application.version + ", free and open source. This product isn't affiliated with or endorsed by Grinding Gear Games in any way."
            }
        }
    }
}
