import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property bool fills: true
    readonly property bool open: node.p.value
    implicitWidth: layout.implicitWidth
    implicitHeight: 32 + (open ? layout.implicitHeight + 8 : 0)
    clip: true
    Behavior on implicitHeight { NumberAnimation { duration: Theme.animations ? 180 : 0; easing.type: Easing.OutCubic } }
    Row {
        height: 32
        spacing: 8
        IconGlyph { width: 14; height: 14; anchors.verticalCenter: parent.verticalCenter; name: root.open ? "chevronDown" : "chevronRight"; color: Theme.accent; lineWidth: 1.8 }
        Text { anchors.verticalCenter: parent.verticalCenter; text: root.node.p.title; textFormat: Text.PlainText; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.DemiBold }
    }
    MouseArea { width: parent.width; height: 32; cursorShape: Qt.PointingHandCursor; onClicked: root.node.commit(!root.open) }
    ColumnLayout {
        id: layout
        y: 40
        width: parent.width
        visible: root.open
        spacing: 8
        UniKids { node: root.node; axis: "v"; gap: layout.spacing }
    }
}
