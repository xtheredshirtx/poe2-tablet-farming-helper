import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Each sound the filter uses, and tools for all of them at once.
Item {
    id: root
    property string replacing
    readonly property var files: FilterStudio.view === 2 ? FilterStudio.sounds : []
    readonly property int several: FilterStudio.view === 2 ? FilterStudio.totals.several : 0

    ListView {
        id: list
        anchors.fill: parent
        clip: true; boundsBehavior: Flickable.StopAtBounds
        model: root.files
        bottomMargin: 24
        ScrollBar.vertical: Bar {}
        header: Column {
            width: list.width - 12
            Column {
                visible: root.several > 0
                width: parent.width
                Words { width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.18; text: root.several + " groups have two or more sounds, and two sets of colours. That happens when a filter is moved to a new season by adding the old look instead of replacing the new one. The first is usually the new season's, the last is yours."; color: Theme.soft }
                Row { TextButton { leftPadding: 0; text: "Keep the last"; font.weight: Font.DemiBold; onClicked: FilterStudio.keepOneLook(false) } TextButton { text: "Keep the first"; font.weight: Font.DemiBold; onClicked: FilterStudio.keepOneLook(true) } }
                Item { width: 1; height: 14 }
            }
            Item {
                width: parent.width; height: 74
                Roll {
                    id: volume
                    property int chosen: 300
                    width: Math.min(parent.width - 130, 420); height: 56
                    label: "Volume for every sound"; from: 0; to: 300; value: chosen; shown: chosen
                    onPicked: v => chosen = v
                }
                TextButton { anchors { left: volume.right; leftMargin: 10; bottom: volume.bottom; bottomMargin: -6 } text: "Apply"; font.weight: Font.DemiBold; onClicked: { FilterStudio.rememberForUndo(); FilterStudio.setAllVolumes(volume.chosen) } }
            }
            Words { height: 34; verticalAlignment: Text.AlignBottom; bottomPadding: 8; text: root.files.length + " sounds in this filter"; font.weight: Font.DemiBold }
        }
        delegate: Item {
            id: line
            required property var modelData
            width: list.width - 12; height: 58
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            RowLayout {
                anchors { fill: parent; topMargin: 1 }
                spacing: 14
                PlayButton { enabled: !line.modelData.missing; onClicked: FilterStudio.playFile(line.modelData.file) }
                Column {
                    Layout.fillWidth: true
                    Words { width: parent.width; elide: Text.ElideMiddle; text: line.modelData.file }
                    Words { font.pixelSize: 13; text: (line.modelData.rules === 1 ? "1 group" : line.modelData.rules + " groups") + (line.modelData.missing ? ", but the file is missing" : line.modelData.elsewhere ? ", will be copied beside the filter when you save" : ""); color: line.modelData.missing ? "#ff9c86" : "#98948b" }
                }
                TextButton { text: "Replace"; onClicked: { root.replacing = line.modelData.file; picker.open() } }
            }
        }
        Words { visible: list.count === 0; y: 120; text: "This filter has no custom sounds."; color: Theme.dim }
    }
    SoundPicker { id: picker; allowNone: false; heading: root.replacing; onChosen: file => FilterStudio.replaceSound(root.replacing, file) }
}
