import QtQuick
import QtQuick.Layouts
import ".."

Canvas {
    property var node
    readonly property var p: node.p
    readonly property bool fills: true
    implicitWidth: 200
    onPChanged: requestPaint()
    onPaint: {
        var c = getContext("2d");
        c.reset();
        var list = p.commands;
        for (var i = 0; i < list.length; i++) {
            var a = list[i];
            var tone = function (n) { return Theme.pick(a[n], Theme.accent); };
            c.beginPath();
            if (a[0] === "rect") { c.fillStyle = tone(5); c.roundedRect(a[1], a[2], a[3], a[4], a[6] || 0, a[6] || 0); c.fill(); }
            else if (a[0] === "circle") { c.fillStyle = tone(4); c.arc(a[1], a[2], a[3], 0, 2 * Math.PI); c.fill(); }
            else if (a[0] === "line") { c.strokeStyle = tone(5); c.lineWidth = a[6] || 1; c.moveTo(a[1], a[2]); c.lineTo(a[3], a[4]); c.stroke(); }
            else if (a[0] === "arc") { c.strokeStyle = tone(6); c.lineWidth = a[7] || 4; c.arc(a[1], a[2], a[3], a[4] * Math.PI / 180, a[5] * Math.PI / 180); c.stroke(); }
            else if (a[0] === "text") { c.fillStyle = tone(4); c.font = (a[5] || 12) + "px " + (Qt.fontFamilies().indexOf(Theme.fontFamily) >= 0 ? "'" + Theme.fontFamily + "'" : "sans-serif"); c.fillText(a[3], a[1], a[2]); }
        }
    }
    MouseArea { anchors.fill: parent; enabled: parent.p.clickable; onClicked: parent.node.click() }
}
