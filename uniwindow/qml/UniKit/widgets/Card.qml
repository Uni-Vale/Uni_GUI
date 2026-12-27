import QtQuick
import QtQuick.Layouts
import ".."

Rectangle {
    id: root
    property var node
    readonly property bool fills: true
    implicitWidth: layout.implicitWidth + 28
    implicitHeight: layout.implicitHeight + 28
    radius: Theme.radiusMedium
    color: "#0AFFFFFF"
    border.width: 1
    border.color: "#14FFFFFF"
    ColumnLayout {
        id: layout
        x: 14; y: 14
        width: parent.width - 28
        spacing: root.node.p.spacing
        Text { visible: text.length > 0; text: root.node.p.title; textFormat: Text.PlainText; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 10; font.capitalization: Font.AllUppercase; font.letterSpacing: 1.4 }
        UniKids { node: root.node; axis: "v"; gap: layout.spacing }
    }
}
