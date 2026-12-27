import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The cheapest similar items. A click shows their modifiers.
ListView {
    id: offers
    clip: true; boundsBehavior: Flickable.StopAtBounds
    model: PriceCheck.listings
    ScrollBar.vertical: Bar {}
    property int openAt: -1
    onModelChanged: openAt = -1
    delegate: AbstractButton {
        id: offer
        required property int index
        required property var modelData
        readonly property bool on: offers.openAt === index
        width: offers.width - 10
        onClicked: offers.openAt = on ? -1 : index
        Accessible.name: modelData.price + ", " + modelData.about + ", listed " + modelData.age
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Rectangle { color: offer.hovered || offer.visualFocus ? "#0cf4f0e6" : "transparent"; Rectangle { width: parent.width; height: 1; color: Theme.line } }
        contentItem: Column {
            topPadding: 9; bottomPadding: 9; spacing: 3
            RowLayout {
                width: parent.width; spacing: 10
                Words { text: offer.modelData.price; font.weight: Font.DemiBold; Layout.preferredWidth: Math.max(74, implicitWidth) }
                Words { Layout.fillWidth: true; elide: Text.ElideRight; text: offer.modelData.about; font.pixelSize: 14; color: Theme.soft }
                Words { text: offer.modelData.age; font.pixelSize: 13; color: "#98948b" }
            }
            Repeater {
                model: offer.on ? offer.modelData.mods : []
                Words { required property string modelData; width: offer.width - 20; leftPadding: 4; wrapMode: Text.WordWrap; text: modelData; font.pixelSize: 13; color: Theme.dim }
            }
        }
    }
}
