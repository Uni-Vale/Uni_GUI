import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property bool fills: true
    property int current: node.p.value
    implicitWidth: layout.implicitWidth
    implicitHeight: layout.implicitHeight
    ColumnLayout {
        id: layout
        anchors.fill: parent
        spacing: 12
        Row {
            spacing: 4
            Repeater {
                model: root.node.p.titles
                Item {
                    required property int index
                    required property string modelData
                    width: label.implicitWidth + 24
                    height: 30
                    Text { id: label; anchors.centerIn: parent; text: parent.modelData; textFormat: Text.PlainText; color: root.current === parent.index ? Theme.textPrimary : Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.DemiBold }
                    Rectangle { anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter; width: parent.width - 16; height: 2; radius: 1; color: root.current === parent.index ? Theme.accent : "transparent" }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.node.commit(parent.index) }
                }
            }
        }
        Repeater {
            model: root.node.kids
            UniNode { required property var modelData; required property int index; node: modelData; visible: index === root.current && p.visible !== false }
        }
        Item { Layout.fillHeight: true }
    }
}
