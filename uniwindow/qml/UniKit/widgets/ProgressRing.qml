import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    implicitWidth: node.p.size
    implicitHeight: node.p.size
    readonly property real value: Math.max(0, Math.min(1, node.p.value))
    onValueChanged: canvas.requestPaint()
    Canvas {
        id: canvas
        anchors.centerIn: parent
        width: root.node.p.size; height: width
        onPaint: {
            var c = getContext("2d"), r = width / 2 - 4;
            c.reset(); c.lineWidth = 5; c.lineCap = "round";
            c.strokeStyle = Theme.track; c.beginPath(); c.arc(width / 2, height / 2, r, 0, 2 * Math.PI); c.stroke();
            if (root.value <= 0) return;
            c.strokeStyle = Theme.pick(root.node.p.color, Theme.accent);
            c.beginPath(); c.arc(width / 2, height / 2, r, -Math.PI / 2, -Math.PI / 2 + 2 * Math.PI * root.value); c.stroke();
        }
    }
    Text { anchors.centerIn: parent; text: Math.round(root.value * 100) + "%"; color: Theme.textPrimary; font.family: Theme.monoFamily; font.pixelSize: 11 }
}
