import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property bool fills: true
    implicitWidth: node.p.options.length * 90
    implicitHeight: 32
    RowLayout {
        anchors.fill: parent
        spacing: 6
        uniformCellSizes: true
        Repeater {
            model: root.node.p.options
            Rectangle {
                required property string modelData
                required property int index
                readonly property bool on: root.node.p.value === index
                Layout.fillWidth: true; Layout.fillHeight: true; radius: 9
                color: on ? "#2BFFB45E" : (area.containsMouse ? "#1FFFFFFF" : "#0FFFFFFF")
                border.width: 1; border.color: on ? "#80FFB45E" : "#14FFFFFF"
                Text { anchors.centerIn: parent; text: modelData; textFormat: Text.PlainText; color: on ? Theme.accent : Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.node.commit(index) }
            }
        }
    }
}
