import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property bool fills: true
    implicitWidth: layout.implicitWidth
    implicitHeight: layout.implicitHeight
    Behavior on implicitHeight { enabled: kids.busy; NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
    GridLayout {
        id: layout
        anchors.fill: parent
        columns: root.node.p.columns
        columnSpacing: root.node.p.spacing
        rowSpacing: root.node.p.spacing
        uniformCellWidths: true
        UniKids { id: kids; node: root.node; axis: "grid" }
    }
}
