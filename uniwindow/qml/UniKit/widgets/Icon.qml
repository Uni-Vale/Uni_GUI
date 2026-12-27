import QtQuick
import QtQuick.Layouts
import ".."

Item {
    property var node
    implicitWidth: node.p.size
    implicitHeight: node.p.size
    IconGlyph { anchors.centerIn: parent; width: node.p.size; height: node.p.size; autoHover: true; name: node.p.name; color: Theme.pick(node.p.color, Theme.textSecondary); lineWidth: 1.8 }
}
