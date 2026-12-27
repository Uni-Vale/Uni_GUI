import QtQuick
import QtQuick.Layouts
import ".."

Rectangle {
    id: root
    property var node
    readonly property var p: node.p
    implicitWidth: 120
    implicitHeight: 34
    radius: 10
    color: "#12FFFFFF"
    border.width: 1
    border.color: "#22FFFFFF"
    function bump(d) { node.commit(Math.max(p.minimum, Math.min(p.maximum, p.value + d * p.step))); }
    component Step: Text {
        property int dir: 1
        width: 34; height: root.height
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        color: area.containsMouse ? Theme.accent : Theme.textSecondary
        font.pixelSize: 16
        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.bump(dir) }
    }
    Step { text: "−"; dir: -1 }
    Text { anchors.centerIn: parent; text: root.p.value; color: Theme.textPrimary; font.family: Theme.monoFamily; font.pixelSize: 12 }
    Step { text: "+"; anchors.right: parent.right }
}
