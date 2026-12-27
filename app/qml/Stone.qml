import QtQuick

// The carved stone. It leans towards the pointer and glides to a new glyph and glow.
Item {
    id: root
    property bool lively: true
    property int glyph: 0
    property var glow: [1, 1, 1]
    property string shape: "tablet"  // or waystone, master, remnant
    property int sockets: 0
    property real centre: width / 2
    property real zoom: 0.8
    property real rise: 0

    onGlyphChanged: if (stone.glyphTo !== glyph) { stone.glyphFrom = stone.glyphTo; stone.glyphTo = glyph; stone.blend = 0 }
    Component.onCompleted: {
        stone.glyphFrom = stone.glyphTo = glyph; stone.blend = 1
        stone.glowColor = Qt.vector3d(glow[0], glow[1], glow[2]); stone.lit = sockets
    }

    ShaderEffect {
        id: stone
        // Drawn at a capped size and scaled up, so 4K screens stay cheap.
        readonly property real shrink: Math.min(1, 1500 / Math.max(1, width * Screen.devicePixelRatio))
        anchors.fill: parent
        layer.enabled: shrink < 1
        layer.smooth: true
        layer.textureSize: Qt.size(width * Screen.devicePixelRatio * shrink, height * Screen.devicePixelRatio * shrink)
        fragmentShader: "qrc:/shaders/" + root.shape + ".frag.qsb"

        property real clock: 0
        property real aimX: -0.42
        property real aimY: 0.06
        property real glyphFrom: 0
        property real glyphTo: 0
        property real blend: 1
        property real lit: 0
        property vector2d rot: Qt.vector2d(-0.42, 0.06)
        property vector3d glowColor
        readonly property vector2d size: Qt.vector2d(width, height)
        readonly property real off: (root.centre - width / 2) / height - 0.005
        readonly property real sc: root.zoom
        readonly property real up: root.rise

        Timer {
            interval: 33; repeat: true; running: root.lively
            onTriggered: {
                const g = root.glow, c = stone.glowColor, k = 0.08
                stone.clock += 0.033
                const x = stone.aimX + Math.sin(stone.clock / 3.8) * 0.05
                stone.rot = Qt.vector2d(stone.rot.x + (x - stone.rot.x) * k, stone.rot.y + (stone.aimY - stone.rot.y) * k)
                stone.blend = stone.blend > 0.995 ? 1 : stone.blend + (1 - stone.blend) * 0.1
                stone.lit = Math.abs(root.sockets - stone.lit) < 0.02 ? root.sockets : stone.lit + (root.sockets - stone.lit) * 0.18
                stone.glowColor = Qt.vector3d(c.x + (g[0] - c.x) * 0.1, c.y + (g[1] - c.y) * 0.1, c.z + (g[2] - c.z) * 0.1)
            }
        }
    }
    HoverHandler {
        onPointChanged: {
            stone.aimX = -0.42 + (point.position.x / root.width - 0.5) * 0.75
            stone.aimY = 0.06 + (point.position.y / root.height - 0.5) * 0.3
        }
    }
}
