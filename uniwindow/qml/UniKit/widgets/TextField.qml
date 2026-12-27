import QtQuick
import QtQuick.Layouts
import ".."
import QtQuick.Controls as C

Item {
    id: root
    property var node
    readonly property var p: node.p
    readonly property bool fills: true
    implicitWidth: 200
    implicitHeight: 34
    onPChanged: if (field.text !== p.value) field.text = p.value
    C.TextField {
        id: field
        anchors.fill: parent
        leftPadding: 12
        placeholderText: root.p.placeholder
        placeholderTextColor: Theme.textMuted
        echoMode: root.p.password ? TextInput.Password : TextInput.Normal
        color: Theme.textPrimary
        selectionColor: "#80FFB45E"
        font.family: Theme.fontFamily
        font.pixelSize: 12
        background: Rectangle { radius: 10; color: "#12FFFFFF"; border.width: 1; border.color: field.activeFocus ? "#80FFB45E" : "#22FFFFFF" }
        Component.onCompleted: text = root.p.value
        onTextEdited: root.node.commit(text)
        onAccepted: root.node.submit()
    }
}
