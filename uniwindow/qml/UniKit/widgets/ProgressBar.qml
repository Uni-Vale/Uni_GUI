import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property bool fills: true
    readonly property bool busy: node.p.value < 0
    implicitWidth: 160
    implicitHeight: 8
    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width; height: 4; radius: 2; color: Theme.track; clip: true
        Rectangle {
            id: bar
            height: parent.height; radius: 2
            color: Theme.pick(root.node.p.color, Theme.accent)
            width: parent.width * (root.busy ? 0.3 : Math.max(0, Math.min(1, root.node.p.value)))
            x: 0
            NumberAnimation on x { running: root.busy && root.visible && Theme.animations; from: -root.width * 0.3; to: root.width; duration: 1200; loops: Animation.Infinite }
        }
    }
    onBusyChanged: if (!busy) bar.x = 0
}
