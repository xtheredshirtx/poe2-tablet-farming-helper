import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Sound, size, beam and colours of the selected drop or rule, and Save.
Item {
    id: root
    objectName: "lookEditor"
    // Which chooser is open: "", "colors" or "sounds".
    property string chooser
    onChooserChanged: { colors.visible = chooser === "colors"; picker.visible = chooser === "sounds" }
    readonly property var look: FilterStudio.selected
    readonly property bool editing: FilterStudio.view < 2 || FilterStudio.view === 4

    Flickable {
        anchors { left: parent.left; right: parent.right; rightMargin: -14; top: parent.top; bottom: save.top; bottomMargin: 10 }
        visible: root.editing
        contentHeight: all.height
        clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: Bar {}
        Column {
            id: all
            width: root.width
            // The label as the game draws it.
            Item {
                width: parent.width; height: 66
                Rectangle {
                    width: Math.min(parent.width, label.implicitWidth + 26); height: label.implicitHeight + 12
                    anchors.verticalCenter: parent.verticalCenter
                    opacity: root.look.shown ? 1 : 0.4
                    color: root.look.background ?? "black"; border.width: 1; border.color: root.look.border ?? "transparent"
                    Text { id: label; anchors { left: parent.left; right: parent.right; margins: 13; verticalCenter: parent.verticalCenter } text: root.look.name ?? ""; elide: Text.ElideRight; font.family: Theme.display; font.pixelSize: 9 + (root.look.size ?? 32) * 0.33; color: root.look.text ?? "white" }
                }
            }
            Words { width: parent.width; visible: FilterStudio.view === 0 || (root.look.priceText ?? "") !== ""; bottomPadding: 6; text: root.look.priceText ? "Worth " + root.look.priceText : "Price varies by item"; color: Theme.soft }
            Words { width: parent.width; visible: FilterStudio.view === 1; bottomPadding: 6; elide: Text.ElideRight; text: root.look.section ?? ""; color: Theme.soft }
            Words { width: parent.width; visible: text !== ""; bottomPadding: 10; text: root.look.note ?? ""; wrapMode: Text.WordWrap; font.pixelSize: 14; lineHeight: 1.15; color: Theme.dim }

            // Who a change is for
            Column {
                width: parent.width
                visible: (root.look.covers ?? 0) > 1
                bottomPadding: 10
                Words { text: "Changes apply to all " + (root.look.covers ?? 0) + " items in this group."; font.pixelSize: 14; color: "#e0b27a"; bottomPadding: 6 }
                TextButton {
                    visible: FilterStudio.view === 0 && (root.look.members ?? []).length === 1
                    leftPadding: 0; height: 34; font.weight: Font.DemiBold
                    text: "Change only this item"
                    onClicked: FilterStudio.giveOwnRule(root.look.name)
                }
                TextButton {
                    visible: FilterStudio.view === 1 && (root.look.hit ?? "") !== ""
                    leftPadding: 0; height: 36; font.weight: Font.DemiBold
                    text: "Change only " + (root.look.hit ?? "")
                    onClicked: FilterStudio.giveOwnRule(root.look.hit)
                }
                Drop {
                    visible: FilterStudio.view === 1 && (root.look.hit ?? "") === ""
                    width: parent.width; height: 40
                    name: "Change only one item"
                    names: FilterStudio.view === 1 ? root.look.members ?? [] : []
                    currentIndex: -1; displayText: "Change only one of them"
                    onActivated: i => { FilterStudio.giveOwnRule(names[i]); currentIndex = -1 }
                }
            }
            Words { visible: (root.look.only ?? "") !== ""; bottomPadding: 10; text: "It has a look of its own."; font.pixelSize: 14; color: "#7fe3b4" }

            AbstractButton {
                id: shown
                width: parent.width; height: 40
                text: "Show it when it drops"
                enabled: root.look.shown !== undefined
                onClicked: FilterStudio.setShown(!root.look.shown)
                Accessible.role: Accessible.CheckBox
                Accessible.checked: root.look.shown ?? false
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                contentItem: Row {
                    spacing: 12
                    Tick { anchors.verticalCenter: parent.verticalCenter; on: root.look.shown ?? false }
                    Words { anchors.verticalCenter: parent.verticalCenter; text: root.look.shown ? shown.text : "Hidden. Tick to show it."; color: shown.hovered || shown.visualFocus ? Theme.ink : Theme.soft }
                }
            }
            Item { width: 1; height: 8 }
            RowLayout {
                width: parent.width; spacing: 12
                AbstractButton {
                    id: play
                    implicitWidth: 44; implicitHeight: 44
                    enabled: (root.look.sounds ?? 0) > 0; opacity: enabled ? 1 : .4
                    Accessible.name: "Play this sound"
                    onClicked: FilterStudio.playSound()
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { radius: 22; color: play.hovered ? "#20f4f0e6" : "transparent"; border.width: play.visualFocus ? 2 : 1; border.color: "#66f4f0e6" }
                    contentItem: Text { text: "\u25B6"; leftPadding: 3; color: Theme.ink; font.pixelSize: 19; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
                Column {
                    Layout.fillWidth: true
                    Text { width: parent.width; text: root.look.sound ? root.look.sound : "No sound"; elide: Text.ElideRight; font.family: Theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; color: Theme.ink }
                    Text { text: root.look.sounds > 1 ? "and " + (root.look.sounds - 1) + " more" : root.look.sounds === 1 ? "One sound" : "Silent"; font.family: Theme.body; font.pixelSize: 14; color: root.look.sounds > 1 ? "#ffb39a" : Theme.dim }
                }
                TextButton { text: "Change"; onClicked: root.chooser = "sounds" }
            }
            Item { width: 1; height: 12 }
            Roll { width: parent.width; label: "Volume"; from: 0; to: 300; value: root.look.volume ?? 0; shown: root.look.volume ?? 0; enabled: (root.look.sounds ?? 0) > 0; onStarted: FilterStudio.rememberForUndo(); onPicked: v => FilterStudio.setVolume(v) }
            Item { width: 1; height: 4 }
            Roll { width: parent.width; label: "Label size"; from: 18; to: 45; value: root.look.size ?? 32; shown: root.look.size ?? ""; onStarted: FilterStudio.rememberForUndo(); onPicked: v => FilterStudio.setSize(v) }
            Item { width: 1; height: 6 }
            RowLayout {
                width: parent.width
                Text { text: "Beam"; Layout.fillWidth: true; font.family: Theme.body; font.pixelSize: 15; color: Theme.ink }
                Text { text: root.look.beam ? root.look.beam : "None"; font.family: Theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; color: Theme.ink }
            }
            Row {
                x: -7
                Repeater {
                    model: ["", ...Object.keys(Theme.beams)]
                    AbstractButton {
                        id: dot
                        required property string modelData
                        readonly property bool on: root.look.beam === modelData
                        width: 36; height: 42
                        Accessible.name: modelData === "" ? "No beam" : modelData + " beam"
                        onClicked: FilterStudio.setBeam(modelData)
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        contentItem: Item {
                            Rectangle { anchors.centerIn: parent; width: 28; height: 28; radius: 14; color: "transparent"; border.width: 2; border.color: Theme.ink; visible: dot.on || dot.visualFocus }
                            Rectangle {
                                anchors.centerIn: parent; width: 18; height: 18; radius: 9; clip: true
                                color: dot.modelData === "" ? "transparent" : Theme.beams[dot.modelData]; border.width: dot.modelData === "" ? 1.5 : 0; border.color: Theme.dim
                                Rectangle { anchors.centerIn: parent; width: 14; height: 1.5; rotation: -45; color: Theme.dim; visible: dot.modelData === "" }
                            }
                        }
                    }
                }
            }
            Item { width: 1; height: 8 }
            RowLayout {
                width: parent.width; spacing: 8
                Words { Layout.fillWidth: true; text: "Colours" }
                Repeater {
                    model: [["Text", "text"], ["Background", "background"], ["Border", "border"]]
                    AbstractButton {
                        id: swatch
                        required property var modelData
                        implicitWidth: 38; implicitHeight: 34
                        Accessible.name: modelData[0] + " colour"
                        onClicked: { colors.part = modelData[1]; FilterStudio.rememberForUndo(); root.chooser = "colors" }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        ToolTip.visible: hovered; ToolTip.text: modelData[0]; ToolTip.delay: 400
                        contentItem: Item { Rectangle { anchors.centerIn: parent; width: 28; height: 24; radius: 5; color: root.look[swatch.modelData[1]] ?? "transparent"; border.width: swatch.visualFocus || swatch.hovered ? 2 : 1; border.color: swatch.visualFocus || swatch.hovered ? Theme.ink : "#66f4f0e6" } }
                    }
                }
            }
            Item { width: 1; height: 12 }
        }
    }

    Column {
        id: save
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        TextButton { width: parent.width; primary: true; text: FilterStudio.ours ? "Save" : "Save as a new filter"; enabled: FilterStudio.edited || !FilterStudio.ours; onClicked: FilterStudio.save() }
        TextButton { visible: FilterStudio.ours; width: parent.width; implicitHeight: 36; font.pixelSize: 14; text: "Save as another copy"; onClicked: FilterStudio.saveCopy() }
        RowLayout {
            width: parent.width; height: Math.max(44, said.implicitHeight + 8)
            Words { id: said; Layout.fillWidth: true; text: FilterStudio.message !== "" ? FilterStudio.message : FilterStudio.ours ? "The version before each save is kept in a backup folder." : "Your original stays untouched."; wrapMode: Text.WordWrap; font.pixelSize: 14; color: FilterStudio.message !== "" ? Theme.ink : Theme.dim }
            TextButton { text: "Undo"; visible: FilterStudio.canUndo; onClicked: FilterStudio.undo() }
            TextButton { text: "Redo"; visible: FilterStudio.canRedo; onClicked: FilterStudio.redo() }
        }
    }

    SoundPicker { id: picker; heading: root.look.name ?? ""; onClosed: if (root.chooser === "sounds") root.chooser = ""; onChosen: file => { FilterStudio.setSound(file); if (file !== "") FilterStudio.playSound() } }

    Popup {
        id: colors
        property string part: "text"
        onClosed: if (root.chooser === "colors") root.chooser = ""
        readonly property color now: root.look[part] ?? "black"
        function set(c) { FilterStudio.setColor(part, c) }
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 400; padding: 22
        modal: true
        background: Rectangle { color: "#19191b"; radius: 12; border.width: 1; border.color: Theme.line }
        Overlay.modal: Rectangle { color: "#66000000" }
        contentItem: Column {
            spacing: 14
            Choice { width: parent.width; name: "Which colour"; options: ["Text", "Background", "Border"]; index: ["text", "background", "border"].indexOf(colors.part); onPicked: i => colors.part = ["text", "background", "border"][i] }
            Item {
                width: parent.width; height: 54
                Rectangle {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, sample.implicitWidth + 30); height: 42
                    color: root.look.background ?? "black"; border.width: 1; border.color: root.look.border ?? "transparent"
                    Text { id: sample; anchors { left: parent.left; right: parent.right; margins: 15; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: root.look.name ?? ""; font.family: Theme.display; font.pixelSize: 20; color: root.look.text ?? "white" }
                }
            }
            Grid {
                columns: 10; spacing: 6
                Repeater {
                    model: ["#ffffff", "#c8c8c8", "#808080", "#404040", "#000000", "#ff0000", "#d71a1a", "#7a1414", "#ff9040", "#ffbe00",
                            "#f7e07a", "#7be068", "#1fa34a", "#0f5a2a", "#4fdbe4", "#1c8fb0", "#5b84ff", "#3246be", "#8a5cf0", "#3e1460",
                            "#c84bff", "#821ebe", "#ee1de9", "#b90078", "#ff8ac8", "#af6025", "#5a3214", "#d5b98a", "#16151a", "#1a2a3a"]
                    AbstractButton {
                        id: tint
                        required property string modelData
                        width: 30; height: 30
                        Accessible.name: "Colour " + modelData
                        onClicked: colors.set(modelData)
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        background: Rectangle { radius: 6; color: tint.modelData; border.width: Qt.colorEqual(colors.now, tint.modelData) || tint.visualFocus ? 2.5 : 1; border.color: Qt.colorEqual(colors.now, tint.modelData) || tint.visualFocus ? "white" : "#33f4f0e6" }
                    }
                }
            }
            Repeater {
                model: [["Red", "r"], ["Green", "g"], ["Blue", "b"]]
                Roll {
                    required property var modelData
                    width: 356; height: 50
                    label: modelData[0]; from: 0; to: 255
                    value: Math.round(colors.now[modelData[1]] * 255); shown: value
                    accent: Qt.rgba(modelData[1] === "r" ? 1 : .25, modelData[1] === "g" ? .85 : .25, modelData[1] === "b" ? 1 : .25, 1)
                    onPicked: v => { const c = { r: colors.now.r, g: colors.now.g, b: colors.now.b }; c[modelData[1]] = v / 255; colors.set(Qt.rgba(c.r, c.g, c.b, 1)) }
                }
            }
            TextButton { anchors.right: parent.right; text: "Done"; font.weight: Font.DemiBold; onClicked: colors.close() }
        }
    }
}
