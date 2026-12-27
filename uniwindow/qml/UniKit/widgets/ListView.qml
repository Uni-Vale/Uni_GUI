import QtQuick
import QtQuick.Layouts
import ".."

Rectangle {
    id: root
    property var node
    readonly property var p: node.p
    readonly property bool fills: true
    implicitWidth: 240
    color: "#0AFFFFFF"
    radius: Theme.radiusSmall
    // модель обновляется только при смене списка, чтобы выбор не сбрасывал прокрутку
    property string signature: JSON.stringify(p.items)
    property var items: []
    onSignatureChanged: items = JSON.parse(signature)
    Component.onCompleted: items = JSON.parse(signature)
    ListView {
        id: list
        anchors.fill: parent
        anchors.margins: 4
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.items
        delegate: Rectangle {
            required property var modelData
            required property int index
            width: list.width
            height: modelData.subtitle ? 44 : 32
            radius: 8
            color: root.p.value === index ? "#2BFFB45E" : (area.containsMouse ? "#14FFFFFF" : "transparent")
            IconGlyph { id: glyph; x: 10; visible: modelData.icon.length > 0; width: 16; height: 16; anchors.verticalCenter: parent.verticalCenter; name: modelData.icon || "info"; color: root.p.value === parent.index ? Theme.accent : Theme.textSecondary; lineWidth: 1.8 }
            Column {
                anchors.left: parent.left; anchors.leftMargin: glyph.visible ? 36 : 10
                anchors.right: parent.right; anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                Text { width: parent.width; text: modelData.title; textFormat: Text.PlainText; elide: Text.ElideRight; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                Text { width: parent.width; visible: text.length > 0; text: modelData.subtitle; textFormat: Text.PlainText; elide: Text.ElideRight; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 10 }
            }
            MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.node.commit(parent.index) }
        }
    }
    // QVariant-модель не пересоздаётся при клике: value читается из p
}
