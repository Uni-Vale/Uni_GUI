import QtQuick
import "."

Row {
    id: root
    property var actions: []
    property bool hintBelow: false
    property string hintAlign: "center"
    spacing: 4
    Repeater {
        model: root.actions
        MiniButton {
            required property var modelData
            icon: modelData.icon
            toolTip: modelData.tooltip
            enabled: modelData.enabled
            active: modelData.active
            hintBelow: root.hintBelow
            hintAlign: root.hintAlign
            onClicked: modelData.trigger()
        }
    }
}
