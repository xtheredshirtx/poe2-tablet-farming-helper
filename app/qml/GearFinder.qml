import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    readonly property color accent: "#b9cfe8"
    readonly property var kind: Gear.kinds[Gear.kind]

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: "#11151a" }
            GradientStop { position: 0.45; color: "#0d0d0e" }
            GradientStop { position: 1; color: "#0a0a0b" }
        }
    }

    ColumnLayout {
        id: sidebar
        x: 40; y: 112; width: 230; height: parent.height - y
        spacing: 0
        Text { text: "Gear"; font.family: Theme.display; font.pixelSize: 50; font.letterSpacing: -1.4; color: Theme.ink }
        Words { Layout.fillWidth: true; text: root.kind.name; elide: Text.ElideRight; font.pixelSize: 16; color: root.accent; topPadding: 4; bottomPadding: 14 }
        ListView {
            id: kinds
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; boundsBehavior: Flickable.StopAtBounds
            model: Gear.kinds
            bottomMargin: 20
            ScrollBar.vertical: Bar {}
            Component.onCompleted: positionViewAtIndex(Gear.kind, ListView.Center)
            Connections { target: Gear; function onChanged() { kinds.positionViewAtIndex(Gear.kind, ListView.Contain) } }
            delegate: Column {
                id: type
                required property int index
                required property var modelData
                readonly property bool on: Gear.kind === index
                width: kinds.width - 12
                Words { visible: type.index === 0 || Gear.kinds[type.index - 1].section !== type.modelData.section; height: 40; verticalAlignment: Text.AlignBottom; bottomPadding: 5; text: type.modelData.section; font.pixelSize: 13; color: "#98948b" }
                AbstractButton {
                    id: pick
                    width: parent.width; height: 34
                    text: type.modelData.name
                    onClicked: Gear.kind = type.index
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { radius: 6; color: type.on ? "#1ef4f0e6" : pick.hovered || pick.visualFocus ? "#0ef4f0e6" : "transparent" }
                    contentItem: Words { leftPadding: 10; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; text: pick.text; font.weight: type.on ? Font.DemiBold : Font.Normal; color: type.on ? Theme.ink : Theme.soft }
                }
            }
        }
    }

    Item {
        anchors { left: sidebar.right; leftMargin: 34; right: panel.left; rightMargin: 34; top: parent.top; topMargin: 112; bottom: parent.bottom }
        Find { id: finder; width: parent.width - 12; placeholderText: "Find a modifier"; onTextChanged: Gear.find = text }
        ListView {
            id: stats
            anchors { fill: parent; topMargin: 52 }
            clip: true; boundsBehavior: Flickable.StopAtBounds
            model: Gear.shown
            bottomMargin: 24
            ScrollBar.vertical: Bar {}
            Connections { target: Gear; function onChanged() { stats.positionViewAtBeginning() } }
            delegate: Column {
                id: line
                required property int index
                required property int modelData
                readonly property var stat: Gear.revision >= 0 ? Gear.row(modelData) : ({})
                readonly property string part: stat.source ? "Special sources" : stat.side === "Prefix" ? "Prefixes" : "Suffixes"
                function partOf(i) { const s = Gear.row(Gear.shown[i]); return s.source ? "Special sources" : s.side === "Prefix" ? "Prefixes" : "Suffixes" }
                width: stats.width - 12
                Words { visible: line.index === 0 || line.partOf(line.index - 1) !== line.part; height: line.index === 0 ? 34 : 50; verticalAlignment: Text.AlignBottom; bottomPadding: 8; text: line.part; font.weight: Font.DemiBold }
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                AbstractButton {
                    id: choose
                    width: parent.width
                    topPadding: 9; bottomPadding: 9
                    text: line.stat.shownText ?? ""
                    onClicked: Gear.toggle(line.modelData)
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: line.stat.picked
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { color: choose.hovered || choose.visualFocus ? "#0cf4f0e6" : "transparent" }
                    contentItem: RowLayout {
                        spacing: 12
                        Tick { Layout.alignment: Qt.AlignTop; Layout.topMargin: 1; on: line.stat.picked; accent: root.accent }
                        Words { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: choose.text; color: line.stat.picked ? Theme.ink : Theme.soft }
                        Words { Layout.alignment: Qt.AlignTop; visible: text !== ""; font.pixelSize: 13; text: line.stat.source ? line.stat.source + " " + line.stat.side.toLowerCase() : ""; color: "#98948b" }
                    }
                }
            }
            Words { visible: stats.count === 0; y: 14; width: parent.width; wrapMode: Text.WordWrap; text: "No modifier on " + root.kind.name.toLowerCase() + " matches that."; color: Theme.dim }
        }
    }

    Item {
        id: panel
        anchors { right: parent.right; rightMargin: 28; top: parent.top; topMargin: 112; bottom: parent.bottom }
        width: Math.min(410, Math.max(360, root.width * 0.29))

        Drop {
            id: ready
            width: parent.width - 12
            name: "Start from a ready-made search"
            names: Gear.searches
            currentIndex: -1
            displayText: "Start from a ready-made search"
            onActivated: i => { finder.clear(); Gear.useSearch(i); currentIndex = -1 }
        }

        Flickable {
            id: wanted
            anchors { top: ready.bottom; topMargin: 6; left: parent.left; right: parent.right; bottom: buy.top; bottomMargin: 8 }
            contentHeight: list.height
            clip: true; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: Bar {}
            Column {
                id: list
                width: wanted.width - 12
                Words { width: parent.width; visible: text !== ""; topPadding: 8; bottomPadding: 4; wrapMode: Text.WordWrap; font.pixelSize: 14; lineHeight: 1.15; text: Gear.note; color: Theme.dim }
                Words { width: parent.width; visible: Gear.picks.length === 0; topPadding: 12; bottomPadding: 10; wrapMode: Text.WordWrap; lineHeight: 1.18; text: "Tick the modifiers you want. Each one starts at a good roll that you can change here."; color: Theme.dim }
                Repeater {
                    model: Gear.picks.length
                    Column {
                        id: want
                        required property int index
                        readonly property int at: Gear.picks[index] ?? -1
                        readonly property var stat: Gear.revision >= 0 ? Gear.row(at) : ({})
                        width: list.width
                        Rectangle { width: parent.width; height: 1; color: Theme.line; visible: want.index > 0 }
                        RowLayout {
                            width: parent.width; spacing: 6
                            Words { Layout.fillWidth: true; Layout.topMargin: 9; Layout.bottomMargin: want.stat.adjustable ? 2 : 9; wrapMode: Text.WordWrap; text: want.stat.name ?? ""; font.weight: Font.DemiBold }
                            AbstractButton {
                                id: drop
                                Layout.alignment: Qt.AlignTop; Layout.topMargin: 4
                                implicitWidth: 30; implicitHeight: 30
                                Accessible.name: "Remove " + (want.stat.name ?? "")
                                onClicked: Gear.toggle(want.at)
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                background: Rectangle { radius: 6; color: drop.hovered || drop.visualFocus ? "#1cf4f0e6" : "transparent" }
                                contentItem: Item {
                                    Rectangle { anchors.centerIn: parent; width: 13; height: 1.6; rotation: 45; color: Theme.dim }
                                    Rectangle { anchors.centerIn: parent; width: 13; height: 1.6; rotation: -45; color: Theme.dim }
                                }
                            }
                        }
                        Roll {
                            visible: want.stat.adjustable ?? false
                            width: parent.width; height: 58
                            label: want.stat.average ? "Lowest average" : "Lowest roll"
                            from: want.stat.low ?? 0; to: want.stat.high ?? 1; step: want.stat.step ?? 1
                            value: want.stat.value ?? 0
                            shown: (want.stat.value ?? 0) + (want.stat.unit ?? "") + " or more"
                            accent: root.accent; fillEnd: true
                            onPicked: v => Gear.setRoll(want.at, v)
                        }
                    }
                }
                Words { visible: Gear.totals.length > 0; topPadding: 16; bottomPadding: 4; text: "The whole item, at least"; font.weight: Font.DemiBold }
                Repeater {
                    model: Gear.totals
                    Amount {
                        required property var modelData
                        width: list.width; height: 42
                        label: modelData.label
                        value: Gear.revision >= 0 ? Gear.total(modelData.id) : 0
                        onPicked: v => Gear.setTotal(modelData.id, v)
                    }
                }
            }
        }

        Column {
            id: buy
            anchors { left: parent.left; right: parent.right; rightMargin: 12; bottom: parent.bottom; bottomMargin: 18 }
            spacing: 4
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            Counter { visible: Gear.picks.length > 1; width: parent.width; height: 44; label: "At least"; count: Math.min(6, Gear.picks.length); most: count; value: Gear.needed; onPicked: n => Gear.needed = n }
            RowLayout {
                width: parent.width; spacing: 8
                Amount { Layout.fillWidth: true; label: "Highest price"; value: Gear.maxPrice; onPicked: v => Gear.maxPrice = v }
                Choice { Layout.preferredWidth: 104; implicitHeight: 34; name: "Price in"; options: ["ex", "div"]; index: Gear.inDivines ? 1 : 0; onPicked: i => { Gear.inDivines = i === 1; if (i === 1) Crafting.needPrices() } }
            }
            AbstractButton {
                id: vaal
                width: parent.width; height: 36
                text: "Include corrupted items"
                onClicked: Gear.allowCorrupted = !Gear.allowCorrupted
                Accessible.role: Accessible.CheckBox
                Accessible.checked: Gear.allowCorrupted
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                contentItem: Row {
                    spacing: 12
                    Tick { anchors.verticalCenter: parent.verticalCenter; on: Gear.allowCorrupted; accent: root.accent }
                    Words { anchors.verticalCenter: parent.verticalCenter; text: vaal.text; color: vaal.hovered || vaal.visualFocus ? Theme.ink : Theme.soft }
                }
            }
            Item { width: 1; height: 4 }
            TextButton { width: parent.width; primary: true; text: Gear.busy ? "Searching..." : "Search trade"; enabled: !Gear.busy && !Gear.empty; onClicked: Gear.search() }
            RowLayout {
                width: parent.width; height: 40
                Words { Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 14; text: Gear.busy ? "" : Gear.message; color: Theme.ink }
                TextButton { text: "Clear"; visible: !Gear.empty; onClicked: Gear.clear() }
            }
        }
    }
}
