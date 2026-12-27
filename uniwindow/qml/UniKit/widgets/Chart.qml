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
        var c = getContext("2d"), v = p.values;
        c.reset();
        c.strokeStyle = "#14FFFFFF"; c.lineWidth = 1;
        for (var g = 0; g <= 3; g++) { var gy = Math.round(g * (height - 1) / 3) + 0.5; c.beginPath(); c.moveTo(0, gy); c.lineTo(width, gy); c.stroke(); }
        if (!v.length) return;
        var low = Math.min(0, Math.min.apply(null, v)), high = Math.max.apply(null, v);
        if (high <= low) high = low + 1;
        function y(value) { return height - 3 - (value - low) / (high - low) * (height - 6); }
        var tone = Theme.pick(p.color, Theme.accent);
        c.strokeStyle = tone; c.fillStyle = tone; c.lineWidth = 2; c.lineJoin = "round";
        if (p.style === "bar") {
            var step = width / v.length;
            for (var i = 0; i < v.length; i++) c.fillRect(i * step + step * 0.18, Math.min(y(v[i]), y(0)), step * 0.64, Math.abs(y(v[i]) - y(0)));
        } else {
            c.beginPath();
            for (var j = 0; j < v.length; j++) {
                var x = v.length === 1 ? width / 2 : j * width / (v.length - 1);
                if (j === 0) c.moveTo(x, y(v[j])); else c.lineTo(x, y(v[j]));
            }
            c.stroke();
        }
    }
}
