import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property bool fills: node.p.text.length > 0
    implicitWidth: row.implicitWidth
    implicitHeight: 26
    RowLayout {
        id: row
        anchors.fill: parent
        spacing: 10
        Text { Layout.fillWidth: true; visible: text.length > 0; text: root.node.p.text; textFormat: Text.PlainText; elide: Text.ElideRight; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 12 }
        PillSwitch { checked: root.node.p.value; onToggled: root.node.commit(!root.node.p.value) }
    }
}
