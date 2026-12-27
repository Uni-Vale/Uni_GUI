import QtQuick
import QtQuick.Layouts
import ".."

Item {
    property var node
    readonly property bool fills: true
    implicitHeight: 9
    Rectangle { width: parent.width; height: 1; anchors.verticalCenter: parent.verticalCenter; color: "#20FFFFFF" }
}
