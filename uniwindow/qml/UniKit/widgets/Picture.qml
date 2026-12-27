import QtQuick
import QtQuick.Layouts
import ".."

Rectangle {
    property var node
    readonly property bool fills: true
    implicitWidth: 200
    color: "#0AFFFFFF"
    radius: Theme.radiusMedium
    Image { anchors.fill: parent; anchors.margins: 6; source: node.p.url; fillMode: Image.PreserveAspectFit; asynchronous: true }
}
