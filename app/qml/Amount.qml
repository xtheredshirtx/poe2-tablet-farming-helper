import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A label and a number to type; empty means it does not matter.
RowLayout {
    id: root
    property string label
    property string hint: "any"
    property real value: 0
    signal picked(real value)
    implicitHeight: 42
    Words { Layout.fillWidth: true; text: root.label; elide: Text.ElideRight; color: root.value > 0 ? Theme.ink : Theme.soft }
    TextField {
        id: field
        Layout.preferredWidth: 92; Layout.preferredHeight: 34
        leftPadding: 10; rightPadding: 10
        horizontalAlignment: TextInput.AlignRight
        font.family: Theme.body; font.pixelSize: 15; font.weight: root.value > 0 ? Font.DemiBold : Font.Normal
        color: Theme.ink; placeholderText: root.hint; placeholderTextColor: "#8d897f"
        selectByMouse: true
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        validator: RegularExpressionValidator { regularExpression: /\d{0,6}([.,]\d?)?/ }
        Accessible.name: root.label
        background: Rectangle { radius: 7; color: field.hovered ? "#1cf4f0e6" : Theme.panel; border.width: field.activeFocus ? 1.5 : 0; border.color: Theme.ink }
        onTextEdited: root.picked(Number(text.replace(",", ".")) || 0)
        // Follow changes made elsewhere, but never fight the person typing.
        function follow() { if (!activeFocus || root.value === 0 && text !== "" && Number(text.replace(",", ".")) > 0) text = root.value > 0 ? String(root.value) : "" }
        Component.onCompleted: follow()
        Connections { target: root; function onValueChanged() { field.follow() } }
    }
}
