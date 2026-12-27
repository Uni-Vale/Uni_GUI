import QtQuick
import "."

Rectangle {
    id: root
    property string text: ""
    property string icon: ""
    property string variant: "default"
    signal clicked()
    readonly property color ink: variant === "primary" || variant === "danger" ? "#1A1008" : Theme.textPrimary

    implicitWidth: Math.max(90, content.implicitWidth + 28)
    implicitHeight: 36
    radius: 12
    color: variant === "primary" ? (area.containsMouse ? Theme.accentSoft : Theme.accent)
         : variant === "danger" ? (area.containsMouse ? "#FF9494" : Theme.danger)
         : variant === "ghost" ? (area.containsMouse ? "#1FFFFFFF" : "transparent")
         : (area.containsMouse ? "#22FFFFFF" : "#14FFFFFF")
    scale: area.pressed ? 0.97 : 1
    activeFocusOnTab: true
    border.width: activeFocus ? 1 : 0
    border.color: Theme.accent
    Keys.onReturnPressed: clicked()
    Keys.onSpacePressed: clicked()
    Behavior on color { ColorAnimation { duration: Theme.animations ? 140 : 0 } }
    Behavior on scale { NumberAnimation { duration: Theme.animations ? 100 : 0 } }

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 8
        IconGlyph { visible: root.icon.length > 0; width: 16; height: 16; name: root.icon; color: root.ink; hovered: area.containsMouse; lineWidth: 1.8; anchors.verticalCenter: parent.verticalCenter }
        Text { visible: root.text.length > 0; text: root.text; textFormat: Text.PlainText; color: root.ink; font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.clicked() }
}
