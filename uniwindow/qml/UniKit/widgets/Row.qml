import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property bool fills: true
    implicitWidth: layout.implicitWidth + 2 * node.p.padding
    implicitHeight: layout.implicitHeight + 2 * node.p.padding
    RowLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: root.node.p.padding
        spacing: root.node.p.spacing
        UniKids { node: root.node; axis: "h"; gap: layout.spacing }
    }
}
