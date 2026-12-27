import QtQuick
import QtQuick.Layouts
import ".."
import QtQuick.Controls as C

Rectangle {
    id: root
    property var node
    readonly property var p: node.p
    readonly property bool fills: true
    implicitWidth: 240
    radius: 10
    color: "#12FFFFFF"
    border.width: 1
    border.color: area.activeFocus ? "#80FFB45E" : "#22FFFFFF"
    onPChanged: if (area.text !== p.value) area.text = p.value
    C.ScrollView {
        anchors.fill: parent
        anchors.margins: 2
        C.TextArea {
            id: area
            wrapMode: TextEdit.Wrap
            textFormat: TextEdit.PlainText
            placeholderText: root.p.placeholder
            placeholderTextColor: Theme.textMuted
            color: Theme.textPrimary
            selectionColor: "#80FFB45E"
            font.family: Theme.fontFamily
            font.pixelSize: 12
            background: null
            Component.onCompleted: text = root.p.value
            onTextChanged: if (text !== root.p.value) root.node.commit(text)
        }
    }
}
