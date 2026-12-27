import QtQuick
import QtQuick.Layouts
import ".."

Item {
    property var node
    readonly property color tone: Theme.pick(node.p.color, Theme.accent)
    implicitWidth: label.implicitWidth + 18
    implicitHeight: 22
    Rectangle {
        anchors.centerIn: parent
        width: label.implicitWidth + 18; height: 22; radius: 11
        color: Qt.rgba(tone.r, tone.g, tone.b, 0.16)
        border.width: 1; border.color: Qt.rgba(tone.r, tone.g, tone.b, 0.45)
        Text { id: label; anchors.centerIn: parent; text: node.p.text; textFormat: Text.PlainText; color: tone; font.family: Theme.fontFamily; font.pixelSize: 10; font.weight: Font.DemiBold }
    }
}
