import QtQuick
import QtQuick.Layouts
import ".."

Item {
    property var node
    implicitWidth: 34
    implicitHeight: 34
    MiniButton { anchors.centerIn: parent; icon: node.p.icon; active: node.p.active; onClicked: node.click() }
}
