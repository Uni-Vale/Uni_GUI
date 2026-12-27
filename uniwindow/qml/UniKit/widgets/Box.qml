import QtQuick
import QtQuick.Layouts
import ".."

Rectangle {
    id: root
    property var node
    readonly property var p: node.p
    implicitWidth: layout.implicitWidth + 2 * p.padding
    implicitHeight: layout.implicitHeight + 2 * p.padding
    radius: p.radius
    color: area.containsMouse && p.hover ? Theme.pick(p.hover, "transparent") : Theme.pick(p.color, "transparent")
    border.width: p.border === "none" ? 0 : 1
    border.color: Theme.pick(p.border, "transparent")
    Behavior on color { ColorAnimation { duration: Theme.animations ? 140 : 0 } }
    // под детьми: вложенные кнопки получают клик первыми
    MouseArea { id: area; anchors.fill: parent; enabled: root.p.clickable; hoverEnabled: true; cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor; onClicked: root.node.click() }
    GridLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: root.p.padding
        columns: root.p.horizontal ? Math.max(1, kids.count) : 1
        rowSpacing: root.p.spacing
        columnSpacing: root.p.spacing
        UniKids { id: kids; node: root.node; axis: root.p.horizontal ? "h" : "v"; gap: root.p.spacing }
    }
}
