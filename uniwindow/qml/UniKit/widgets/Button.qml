import QtQuick
import QtQuick.Layouts
import ".."

UniButton {
    property var node
    text: node.p.text
    icon: node.p.icon
    variant: node.p.variant
    onClicked: node.click()
}
