import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    implicitWidth: column.implicitWidth
    implicitHeight: column.implicitHeight
    Column {
        id: column
        spacing: 4
        Repeater {
            model: root.node.p.options
            Item {
                required property string modelData
                required property int index
                readonly property bool on: root.node.p.value === index
                width: line.implicitWidth; height: 24
                Row {
                    id: line
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    Rectangle {
                        width: 18; height: 18; radius: 9; color: "#14FFFFFF"
                        border.width: 1; border.color: on ? "#B0FFB45E" : "#30FFFFFF"
                        Rectangle { anchors.centerIn: parent; width: 8; height: 8; radius: 4; visible: on; color: Theme.accent }
                    }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: modelData; textFormat: Text.PlainText; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.node.commit(index) }
            }
        }
    }
}
