import QtQuick
import QtQuick.Layouts
import ".."

Item {
    property var node
    implicitWidth: node.p.size
    implicitHeight: node.p.size
    Canvas {
        anchors.centerIn: parent
        width: node.p.size; height: width
        onPaint: {
            var c = getContext("2d");
            c.reset(); c.lineWidth = 3; c.lineCap = "round"; c.strokeStyle = Theme.accent;
            c.beginPath(); c.arc(width / 2, height / 2, width / 2 - 3, 0, 1.5 * Math.PI); c.stroke();
        }
        RotationAnimator on rotation { running: visible && Theme.animations; from: 0; to: 360; duration: 900; loops: Animation.Infinite }
    }
}
