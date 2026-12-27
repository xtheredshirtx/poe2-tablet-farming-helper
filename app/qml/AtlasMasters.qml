import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property bool lively: true
    readonly property var master: Atlas.current
    readonly property real gap: width - 390 - panel.width - 40

    Stone {
        anchors.fill: parent
        lively: root.lively
        shape: "master"
        glyph: Atlas.master; glow: root.master.glow; sockets: Atlas.picks.length
        centre: 390 + root.gap / 2
        rise: 0.075
        zoom: Math.min(0.58, root.gap * 0.84 / (0.68 * height))
    }

    Flickable {
        x: 40; y: 112; width: 346; height: parent.height - y
        contentHeight: story.height + 30; clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: Bar {}
        Column {
            id: story
            width: 326
            Text { text: "Atlas Masters"; font.family: Theme.display; font.pixelSize: 46; font.letterSpacing: -1.4; color: Theme.ink }
            Item { width: 1; height: 18 }
            Choice { width: parent.width; name: "Master"; options: Atlas.masters.map(m => m.short); index: Atlas.master; onPicked: i => Atlas.master = i }
            Words { width: parent.width; topPadding: 18; text: "How to unlock " + root.master.short; font.weight: Font.DemiBold }
            Words { width: parent.width; topPadding: 4; wrapMode: Text.WordWrap; lineHeight: 1.18; text: root.master.first + ". " + root.master.then; color: Theme.dim }
            Words { width: parent.width; topPadding: 22; text: "What are you doing?"; font.weight: Font.DemiBold }
            Words { width: parent.width; topPadding: 2; bottomPadding: 6; text: "Pick one to mark the options that suit it."; font.pixelSize: 14; color: Theme.dim }
            Repeater {
                model: Atlas.plans
                AbstractButton {
                    id: plan
                    required property int index
                    required property var modelData
                    readonly property bool on: Atlas.plan === index
                    width: story.width
                    padding: 9; leftPadding: 11
                    text: modelData.name
                    onClicked: Atlas.plan = index
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: on
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { radius: 8; color: plan.on ? "#1ef4f0e6" : plan.hovered || plan.visualFocus ? "#0ef4f0e6" : "transparent" }
                    contentItem: Column {
                        spacing: 3
                        Words { width: parent.width; elide: Text.ElideRight; text: plan.text; font.weight: plan.on ? Font.DemiBold : Font.Normal; color: plan.on ? Theme.ink : Theme.soft }
                        Words { width: parent.width; visible: plan.on; wrapMode: Text.WordWrap; font.pixelSize: 14; lineHeight: 1.15; text: plan.modelData.focus + ". " + plan.modelData.why + "."; color: Theme.dim }
                    }
                }
            }
        }
    }

    Column {
        width: Math.min(360, root.gap - 30)
        x: 390 + (root.gap - width) / 2
        anchors { bottom: parent.bottom; bottomMargin: 30 }
        Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; font.pixelSize: 16; font.weight: Font.DemiBold; bottomPadding: 12; text: Atlas.picks.length === 0 ? "Choose four options for " + root.master.short + "." : Atlas.picks.length === 4 ? "Your four options" : Atlas.picks.length + " of 4 chosen" }
        Repeater {
            model: Atlas.picks
            Item {
                id: chosen
                required property string modelData
                width: parent.width; height: 34
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Words { anchors.centerIn: parent; text: chosen.modelData; color: root.master.accent }
            }
        }
        TextButton { width: parent.width; visible: Atlas.picks.length > 0; text: "Clear"; onClicked: Atlas.clear() }
    }

    ListView {
        id: panel
        anchors { right: parent.right; rightMargin: 28; top: parent.top; topMargin: 108; bottom: parent.bottom }
        width: Math.min(490, Math.max(420, root.width * 0.34))
        clip: true; boundsBehavior: Flickable.StopAtBounds
        model: 12
        bottomMargin: 24
        ScrollBar.vertical: Bar {}
        Connections { target: root; function onMasterChanged() { if (panel.shown !== Atlas.master) { panel.shown = Atlas.master; panel.positionViewAtBeginning() } } }
        property int shown: Atlas.master
        footer: Column {
            width: panel.width - 12
            Words { topPadding: 26; text: "How it works"; font.weight: Font.DemiBold }
            Repeater {
                model: Atlas.rules
                Words { required property string modelData; width: panel.width - 12; topPadding: 8; wrapMode: Text.WordWrap; lineHeight: 1.18; text: modelData; color: Theme.dim }
            }
            Words { width: parent.width; topPadding: 14; wrapMode: Text.WordWrap; font.pixelSize: 13; text: "Effects come from PoE2DB. Suggestions are player opinion."; color: "#98948b" }
        }
        delegate: Column {
            id: line
            required property int index
            readonly property var option: Atlas.revision >= 0 ? Atlas.option(index) : ({})
            width: panel.width - 12
            Words { visible: line.index % 3 === 0; height: line.index === 0 ? 30 : 48; verticalAlignment: Text.AlignBottom; bottomPadding: 8; text: "Row " + line.option.row; font.pixelSize: 14; color: Theme.dim }
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            AbstractButton {
                id: choose
                width: parent.width
                topPadding: 10; bottomPadding: 11
                enabled: line.option.picked || !line.option.full
                opacity: enabled || line.option.suits ? 1 : 0.5
                text: line.option.name
                onClicked: Atlas.toggle(line.index)
                Accessible.role: Accessible.CheckBox
                Accessible.checked: line.option.picked
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle { color: choose.hovered || choose.visualFocus ? "#0cf4f0e6" : "transparent" }
                contentItem: RowLayout {
                    spacing: 12
                    Tick { Layout.alignment: Qt.AlignTop; Layout.topMargin: 1; on: line.option.picked; accent: root.master.accent }
                    Column {
                        Layout.fillWidth: true
                        spacing: 3
                        RowLayout {
                            width: parent.width
                            Words { Layout.fillWidth: true; elide: Text.ElideRight; text: line.option.name; font.weight: Font.DemiBold; color: line.option.picked || line.option.suits ? Theme.ink : Theme.soft }
                            Words { text: line.option.suits ? "suits your plan" : line.option.use; font.pixelSize: 13; font.weight: line.option.suits ? Font.DemiBold : Font.Normal; color: line.option.suits ? root.master.accent : "#98948b" }
                        }
                        Words { width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 14; lineHeight: 1.12; text: line.option.effect.replace(/; /g, "\n"); color: Theme.dim }
                        Words { width: parent.width; visible: text !== ""; wrapMode: Text.WordWrap; font.pixelSize: 13; text: line.option.unsure ?? ""; color: "#e0b27a" }
                    }
                }
            }
        }
    }
}
