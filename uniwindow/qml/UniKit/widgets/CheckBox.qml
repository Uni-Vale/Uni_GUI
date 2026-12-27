import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property bool on: node.p.value
    implicitWidth: row.implicitWidth
    implicitHeight: 24
    Row {
        id: row
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8
        Rectangle {
            width: 18; height: 18; radius: 5
            color: root.on ? "#40FFB45E" : "#14FFFFFF"
            border.width: 1; border.color: root.on ? "#80FFB45E" : "#30FFFFFF"
            IconGlyph { anchors.centerIn: parent; width: 12; height: 12; visible: root.on; name: "check"; color: Theme.accent; lineWidth: 2.2 }
        }
        Text { anchors.verticalCenter: parent.verticalCenter; text: root.node.p.text; textFormat: Text.PlainText; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 12 }
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.node.commit(!root.on) }
}
