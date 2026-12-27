import QtQuick
import QtQuick.Layouts
import ".."

Flickable {
    id: root
    property var node
    readonly property bool fills: true
    implicitWidth: 200
    contentWidth: width
    contentHeight: layout.implicitHeight
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ColumnLayout {
        id: layout
        width: root.width
        spacing: root.node.p.spacing
        UniKids { node: root.node; axis: "v"; gap: layout.spacing }
    }
}
