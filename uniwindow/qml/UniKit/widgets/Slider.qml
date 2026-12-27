import QtQuick
import QtQuick.Layouts
import ".."

Item {
    property var node
    readonly property var p: node.p
    readonly property bool fills: true
    implicitWidth: 200
    implicitHeight: 46
    ParamSlider {
        anchors.fill: parent
        label: p.text; from: p.minimum; to: p.maximum; stepSize: p.step
        decimals: p.decimals; suffix: p.suffix
        backendValue: p.value
        onMoved: function (v) { node.commit(v) }
    }
}
