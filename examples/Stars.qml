// Свой виджет на QML: node.p - свойства из Python, node.commit() - вернуть значение.
import QtQuick
import UniKit

Row {
    property var node
    spacing: 6
    Repeater {
        model: 5
        Rectangle {
            required property int index
            width: 26; height: 26; radius: 13
            color: index < node.p.value ? Theme.accent : Theme.track
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: node.commit(index + 1) }
        }
    }
}
