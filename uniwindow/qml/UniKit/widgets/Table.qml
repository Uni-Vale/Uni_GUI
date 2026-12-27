import QtQuick
import QtQuick.Layouts
import ".."

Rectangle {
    id: root
    property var node
    readonly property var p: node.p
    readonly property bool fills: true
    implicitWidth: 240
    color: "#0AFFFFFF"
    radius: Theme.radiusSmall
    component Cells: Row {
        property var cells: []
        property color ink: Theme.textPrimary
        Repeater {
            model: cells
            Text {
                required property string modelData
                width: (root.width - 16) / Math.max(1, root.p.columns.length)
                leftPadding: 4
                text: modelData; textFormat: Text.PlainText; elide: Text.ElideRight
                color: parent.ink; font.family: Theme.fontFamily; font.pixelSize: 12
            }
        }
    }
    Row {
        x: 8; y: 8
        Repeater {
            model: root.p.columns
            Text {
                required property string modelData
                required property int index
                width: (root.width - 16) / Math.max(1, root.p.columns.length)
                leftPadding: 4
                text: modelData + (root.p.sort_column === index ? (root.p.descending ? "  ↓" : "  ↑") : "")
                textFormat: Text.PlainText; elide: Text.ElideRight
                color: root.p.sort_column === index ? Theme.accent : Theme.textMuted
                font.family: Theme.fontFamily; font.pixelSize: 12
                MouseArea { anchors.fill: parent; enabled: root.p.sortable; cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor; onClicked: root.node.toggleSort(parent.index) }
            }
        }
    }
    Rectangle { x: 8; y: 30; width: parent.width - 16; height: 1; color: "#20FFFFFF" }
    ListView {
        id: list
        anchors.fill: parent
        anchors.topMargin: 34
        anchors.bottomMargin: 4
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.p.order
        delegate: Rectangle {
            required property int modelData
            width: list.width
            height: 28
            radius: 8
            color: root.p.value === modelData ? "#2BFFB45E" : (area.containsMouse ? "#14FFFFFF" : "transparent")
            Cells { x: 8; anchors.verticalCenter: parent.verticalCenter; cells: root.p.rows[parent.modelData] || [] }
            MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: { var y = list.contentY; var view = list; root.node.commit(parent.modelData); view.contentY = y; } }
        }
    }
}
