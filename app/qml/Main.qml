import QtQuick
import QtQuick.Controls.Basic
import QtQml

Window {
    id: win
    property int page: 0
    property bool testing: false
    // The 3D scenes only move while the window is in front, to leave the
    // graphics card to the game.
    readonly property bool lively: testing || active && visibility !== Window.Minimized

    width: 1440
    height: 900
    minimumWidth: 1180
    minimumHeight: 760
    visible: true
    title: "Tablet Farming Helper"
    color: "#0a0a0b"
    // No title or icon hint: the page draws its own name.
    flags: Qt.Window | Qt.CustomizeWindowHint | Qt.WindowMinMaxButtonsHint | Qt.WindowCloseButtonHint | Qt.ExpandedClientAreaHint | Qt.NoTitleBarBackgroundHint

    property bool leaving: false
    onClosing: event => {
        // Only the Loot filter page can hold changes, so only ask once it was opened.
        if (testing || leaving || !filterSheet.item || !FilterStudio.edited) return
        event.accepted = false
        win.page = filterSheet.number
        unsaved.open()
    }
    Unsaved { id: unsaved; action: "Close"; go: () => { win.leaving = true; win.close() } }

    Dashboard { anchors.fill: parent; visible: win.page === 0; lively: win.lively && visible }
    component Sheet: Loader {
        required property int number
        anchors.fill: parent
        // Built on the first visit, then kept.
        active: win.page === number || item !== null
        visible: win.page === number
    }
    Sheet { number: 1; sourceComponent: TabletRolls { lively: win.lively && win.page === 1 } }
    Sheet { number: 2; sourceComponent: WaystonePlan { lively: win.lively && win.page === 2 } }
    Sheet { number: 3; sourceComponent: ExpeditionPicks { lively: win.lively && win.page === 3 } }
    Sheet { number: 4; sourceComponent: AtlasMasters { lively: win.lively && win.page === 4 } }
    Sheet { number: 5; sourceComponent: GearFinder {} }
    Sheet { number: 6; sourceComponent: CraftingBench {} }
    Sheet { id: filterSheet; number: 7; sourceComponent: LootFilter { lively: win.lively && win.page === 7 } }
    Sheet { number: 8; sourceComponent: PriceCheckPage { lively: win.lively && win.page === 8 } }
    Sheet { number: 9; sourceComponent: SettingsPage {} }
    PricePopup {}
    Binding { target: PriceCheck; property: "open"; value: win.page === 8 && win.visibility !== Window.Minimized || GamePopup.open }

    Item {
        width: parent.width; height: 80
        DragHandler { target: null; onActiveChanged: if (active) win.startSystemMove() }
        TapHandler { onDoubleTapped: win.visibility === Window.Maximized ? win.showNormal() : win.showMaximized() }
    }
    Row {
        id: bar
        x: 40; y: 32
        spacing: 26
        Text { text: "Tablet Farming Helper"; font.family: Theme.display; font.pixelSize: 19; color: Theme.ink; height: 40; verticalAlignment: Text.AlignVCenter }
        Repeater {
            id: tabs
            model: ["Dashboard", "Tablets", "Waystones", "Expedition", "Atlas", "Gear", "Crafting", "Loot filter", "Price check"]
            AbstractButton {
                id: tab
                required property int index
                required property string modelData
                text: modelData
                height: 40
                onClicked: win.page = index
                Accessible.role: Accessible.PageTab
                contentItem: Text {
                    text: tab.text; font.family: Theme.body; font.pixelSize: 15; verticalAlignment: Text.AlignVCenter
                    color: win.page === tab.index || tab.hovered ? Theme.ink : Theme.dim
                    font.underline: tab.visualFocus
                    // An item was copied in the game and waits on that page.
                    Rectangle { visible: tab.index === 8 && PriceCheck.fresh; x: parent.width + 5; y: 11; width: 7; height: 7; radius: 4; color: "#f3d96b" }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
        }
    }
    // Settings, beside the pages
    AbstractButton {
        id: gear
        x: 40 + bar.width + 18; y: 32; width: 40; height: 40
        text: "Settings"
        onClicked: win.page = 9
        Accessible.role: Accessible.PageTab
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        ToolTip.visible: hovered; ToolTip.text: text; ToolTip.delay: 400
        background: null
        contentItem: Item {
            Repeater { model: 4; Rectangle { required property int index; anchors.centerIn: parent; width: 18; height: 3.2; radius: 1; rotation: index * 45; color: win.page === 9 || gear.hovered || gear.visualFocus ? Theme.ink : Theme.dim } }
            Rectangle { anchors.centerIn: parent; width: 13; height: 13; radius: 7; color: win.page === 9 || gear.hovered || gear.visualFocus ? Theme.ink : Theme.dim }
            Rectangle { anchors.centerIn: parent; width: 6; height: 6; radius: 3; color: "#121213" }
        }
    }
    Instantiator {
        model: tabs.model
        Shortcut { required property int index; sequence: "Ctrl+" + (index + 1); onActivated: win.page = index }
    }
}
