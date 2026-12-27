import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: root
    property bool lively: true
    readonly property var drop: FilterStudio.selected
    readonly property bool ready: FilterStudio.open
    // The tools in the order they are shown, as numbers of FilterStudio.view.
    readonly property var order: [4, 1, 2, 0, 3]
    readonly property bool scene: FilterStudio.view === 0
    // Where each drop lies on the floor (x, z), in FilterStudio's order.
    readonly property var spots: [[0, -.2], [1.02, -1.12], [.02, 1.42], [-1.12, .66], [.1, -2.62], [-1.04, -1.02], [-1.42, -2.42], [1.12, .7], [1.62, -2.36]]
    readonly property var light: ({ Red: [1, .1, .06], Yellow: [1, .72, .12], Orange: [1, .4, .06], Green: [.2, .9, .25], Cyan: [.12, .85, .9], Blue: [.16, .36, 1], Purple: [.62, .2, 1], White: [.8, .82, .86], Pink: [1, .3, .6], Brown: [.6, .3, .12], Grey: [.4, .4, .42] })
    readonly property real zoom: Math.min(.86, (width - 760) / height)
    readonly property real lift: .012

    // The same camera as floor.frag, so labels sit on their beams.
    function project(spot) {
        const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
        const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
        const unit = a => { const l = Math.hypot(a[0], a[1], a[2]); return [a[0] / l, a[1] / l, a[2] / l] }
        const eye = [0, 3.5, 5.1], f = unit(sub([0, .12, -.35], eye)), r = unit(cross(f, [0, 1, 0])), u = cross(r, f)
        const v = sub([spot[0], .02, spot[1]], eye), z = dot(v, f)
        return Qt.point(width / 2 + dot(v, r) / z * 1.62 * height * zoom, height / 2 - (dot(v, u) / z * 1.62 * zoom + lift) * height)
    }

    ShaderEffect {
        id: floor
        visible: root.scene
        readonly property real shrink: Math.min(1, 1500 / Math.max(1, width * Screen.devicePixelRatio))
        anchors.fill: parent
        layer.enabled: shrink < 1
        layer.smooth: true
        layer.textureSize: Qt.size(width * Screen.devicePixelRatio * shrink, height * Screen.devicePixelRatio * shrink)
        fragmentShader: "qrc:/shaders/floor.frag.qsb"
        property real clock: 0
        readonly property real sc: root.zoom
        readonly property real oy: root.lift
        readonly property vector2d size: Qt.vector2d(width, height)
        property vector4d d0; property vector4d d1; property vector4d d2; property vector4d d3; property vector4d d4; property vector4d d5; property vector4d d6; property vector4d d7; property vector4d d8
        property vector4d k0; property vector4d k1; property vector4d k2; property vector4d k3; property vector4d k4; property vector4d k5; property vector4d k6; property vector4d k7; property vector4d k8

        function step(k) {
            for (let i = 0; i < 9; ++i) {
                const drop = FilterStudio.drops[i], has = drop && drop.beam !== ""
                const c = root.light[has ? drop.beam : "Grey"] ?? root.light.White, h = has ? .45 + .55 * (drop.size - 18) / 27 : .03
                const s = root.spots[i], d = floor["d" + i], g = floor["k" + i]
                floor["d" + i] = Qt.vector4d(s[0], d.y + (h - d.y) * k, s[1], d.w + ((i === FilterStudio.index ? 1 : 0) - d.w) * k)
                floor["k" + i] = Qt.vector4d(g.x + (c[0] - g.x) * k, g.y + (c[1] - g.y) * k, g.z + (c[2] - g.z) * k, 1)
            }
        }
        Component.onCompleted: step(1)
        Timer { interval: 33; repeat: true; running: root.lively && root.scene; onTriggered: { floor.clock += .033; floor.step(.14) } }
    }

    Repeater {
        model: root.ready && root.scene ? FilterStudio.drops : []
        AbstractButton {
            id: label
            required property int index
            required property var modelData
            readonly property point at: root.project(root.spots[index])
            readonly property bool on: FilterStudio.index === index
            x: at.x - width / 2; y: at.y - height / 2
            leftPadding: 11; rightPadding: 11; topPadding: 4; bottomPadding: 5
            opacity: modelData.shown ? 1 : .35
            text: modelData.name
            onClicked: FilterStudio.index = index
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            contentItem: Text { text: label.text; font.family: Theme.display; font.pixelSize: 7 + label.modelData.size * .24; color: label.modelData.text }
            background: Rectangle {
                color: label.modelData.background; border.width: 1; border.color: label.modelData.border
                Rectangle { anchors.fill: parent; anchors.margins: -4; color: "transparent"; border.width: 2; border.color: Theme.ink; visible: label.on || label.visualFocus }
            }
        }
    }

    Column {
        x: 40; y: 112; width: 300
        spacing: 0
        Text { text: "Loot filter"; font.family: Theme.display; font.pixelSize: 54; font.letterSpacing: -1.4; color: Theme.ink }
        Item { width: 1; height: 16 }
        Drop {
            width: parent.width
            visible: root.ready
            name: "Filter file"
            names: FilterStudio.files
            currentIndex: FilterStudio.files.indexOf(FilterStudio.name)
            displayText: FilterStudio.name
            onActivated: i => {
                const file = FilterStudio.files[i]
                if (!FilterStudio.edited) return FilterStudio.openFile(file)
                currentIndex = Qt.binding(() => FilterStudio.files.indexOf(FilterStudio.name))
                leave.action = "Open the other filter"
                leave.go = () => FilterStudio.openFile(file)
                leave.open()
            }
        }
        Item { width: 1; height: 12 }
        Choice { width: parent.width; visible: root.ready; name: "Loot filter tools"; options: ["Items", "Groups", "Sounds", "Scene", "Season"]; index: root.order.indexOf(FilterStudio.view); onPicked: i => FilterStudio.view = root.order[i] }
        Text { width: parent.width; visible: !root.ready; text: "No loot filter was found in Documents, My Games, Path of Exile 2. Add one there and start the app again."; wrapMode: Text.WordWrap; font.family: Theme.body; font.pixelSize: 16; color: Theme.soft }
        Item { width: 1; height: 14 }
        Choice { width: parent.width; visible: root.ready && root.scene; name: "Colours shown"; options: ["As it is now", "Matched to value"]; index: FilterStudio.byValue ? 1 : 0; onPicked: i => FilterStudio.byValue = i === 1 }
        Text {
            width: parent.width; topPadding: 12; bottomPadding: 14; visible: root.ready
            text: FilterStudio.view === 4 ? "Every item in your filter. Give one, several or a whole group a sound or a look. You can also drag a sound file onto an item." : FilterStudio.view === 1 ? "Drops that share one look, in the order the game checks them. Tick several to change them together." : FilterStudio.view === 2 ? "Hear, replace and balance the sounds your filter uses." : FilterStudio.view === 3 ? "Put the look you made last season onto a new filter." : FilterStudio.byValue ? "Priced currency now looks and sounds like what it is worth. Everything else in your filter stays the same." : "Click a drop to see how your filter treats it, and change it."
            wrapMode: Text.WordWrap; font.family: Theme.body; font.pixelSize: 15; lineHeight: 1.2; color: Theme.dim
        }
        Repeater {
            model: root.ready ? [["Items listed by name", FilterStudio.itemCount], ["Groups that show drops", FilterStudio.totals.shown], ["Groups that hide drops", FilterStudio.totals.hidden], ["Groups with several sounds", FilterStudio.totals.several]] : []
            Item {
                id: total
                required property var modelData
                width: 300; height: 42
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Text { anchors.verticalCenter: parent.verticalCenter; text: total.modelData[0]; font.family: Theme.body; font.pixelSize: 15; color: Theme.dim }
                Text { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: total.modelData[1]; font.family: Theme.body; font.pixelSize: 16; font.weight: Font.DemiBold; color: Theme.ink }
            }
        }
    }

    Rectangle {
        id: ladder
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 122; color: "#a00a0a0b"; visible: root.ready && root.scene
        readonly property var order: FilterStudio.drops.map((d, i) => ({ i: i, d: d })).filter(e => e.d.price > 0 && e.d.name !== "Regal Orb")
        readonly property real span: Math.log10(Math.max(10, ...order.map(e => e.d.price)))
        function place(price) { return 40 + Math.max(0, Math.log10(price)) / span * (width - 210) }
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Text { x: 40; y: 13; text: "What each drop is worth"; font.family: Theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; color: Theme.ink }
        Row {
            anchors { right: parent.right; rightMargin: 30 } y: 1
            Text { height: 44; verticalAlignment: Text.AlignVCenter; text: FilterStudio.pricesBusy ? "Updating prices..." : FilterStudio.priceNote; font.family: Theme.body; font.pixelSize: 14; color: Theme.dim }
            TextButton { text: "Update prices"; enabled: !FilterStudio.pricesBusy; onClicked: FilterStudio.updatePrices() }
        }
        Rectangle { x: 40; y: 81; width: parent.width - 80; height: 1; color: "#3df4f0e6" }
        Repeater {
            model: ladder.order
            AbstractButton {
                id: rung
                required property var modelData
                readonly property bool on: FilterStudio.index === modelData.i
                // Names stop short of the next one along.
                readonly property real room: Math.min(ladder.width, ...ladder.order.map(e => e.d.price > modelData.d.price ? ladder.place(e.d.price) : ladder.width)) - x - 10
                x: ladder.place(modelData.d.price); y: 46
                height: 70; text: modelData.d.name
                onClicked: FilterStudio.index = modelData.i
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                contentItem: Item {
                    implicitWidth: 120
                    Text { width: Math.max(20, rung.room); elide: Text.ElideRight; text: rung.text; font.family: Theme.body; font.pixelSize: 15; font.weight: rung.on ? Font.Bold : Font.Normal; color: rung.on ? Theme.ink : Theme.soft }
                    Rectangle { y: 31; width: 9; height: 9; radius: 5; color: Theme.beams[rung.modelData.d.beam] ?? "#77736b"
                        Rectangle { anchors.centerIn: parent; width: 17; height: 17; radius: 9; color: "transparent"; border.width: 1; border.color: Theme.ink; visible: rung.on || rung.visualFocus } }
                    Text { y: 47; text: rung.modelData.d.priceText; font.family: Theme.body; font.pixelSize: 14; color: Theme.dim }
                }
            }
        }
    }

    Item {
        anchors { left: parent.left; leftMargin: 384; right: editor.left; rightMargin: 40; top: parent.top; topMargin: 112; bottom: parent.bottom }
        visible: root.ready && !root.scene
        Loader { anchors.fill: parent; active: FilterStudio.view === 4 || item !== null; visible: FilterStudio.view === 4; sourceComponent: FilterItems {} }
        Loader { anchors.fill: parent; active: FilterStudio.view === 1 || item !== null; visible: FilterStudio.view === 1; sourceComponent: FilterRules {} }
        Loader { anchors.fill: parent; active: FilterStudio.view === 2 || item !== null; visible: FilterStudio.view === 2; sourceComponent: FilterSounds {} }
        Loader { anchors.fill: parent; active: FilterStudio.view === 3 || item !== null; visible: FilterStudio.view === 3; sourceComponent: FilterSeason {} }
    }
    Unsaved { id: leave }
    Shortcut { enabled: root.visible && root.ready; sequences: [StandardKey.Save]; onActivated: FilterStudio.save() }
    Shortcut { enabled: root.visible; sequences: [StandardKey.Undo]; onActivated: FilterStudio.undo() }
    Shortcut { enabled: root.visible; sequences: ["Ctrl+Y", "Ctrl+Shift+Z"]; onActivated: FilterStudio.redo() }
    LookEditor {
        id: editor
        anchors { right: parent.right; rightMargin: 40; top: parent.top; topMargin: 104; bottom: parent.bottom; bottomMargin: root.scene ? 132 : 24 }
        width: 316
        visible: root.ready
    }
}
