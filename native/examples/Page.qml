import QtQuick
import UniKit

// Корень страницы растягивается на всю область содержимого.
Item {
    Column {
        anchors.centerIn: parent
        spacing: 12
        Text {
            text: "Счётчик: " + counter.value
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: 22
        }
        MiniButton { anchors.horizontalCenter: parent.horizontalCenter; icon: "plus"; toolTip: "Добавить"; onClicked: counter.add() }
    }
}
