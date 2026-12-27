import QtQuick
import QtQuick.Layouts
import "."

FocusScope {
    id: root
    readonly property bool isOverlay: true
    property bool open: false
    property var info: ({})
    signal accepted()
    visible: opacity > 0
    enabled: open
    opacity: open ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.animations ? 180 : 0 } }

    function show(node, data) { info = data; body.node = node; open = true; forceActiveFocus(); }
    Keys.onEscapePressed: open = false

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusWindow
        color: "#CC050810"
        MouseArea { anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.AllButtons; onClicked: root.open = false; onWheel: function (w) {} }
    }
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 420)
        height: Math.min(parent.height - 48, column.implicitHeight + 40)
        radius: Theme.radiusLarge
        color: "#F2101722"
        border.width: 1
        border.color: "#33FFFFFF"
        clip: true
        MouseArea { anchors.fill: parent }
        ColumnLayout {
            id: column
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14
            Text { Layout.fillWidth: true; text: root.info.title || ""; textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 16; font.weight: Font.DemiBold }
            UniNode { id: body; Layout.fillWidth: true; Layout.fillHeight: false }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                UniButton { Layout.fillWidth: true; visible: text.length > 0; text: root.info.cancel || ""; onClicked: root.open = false }
                UniButton { Layout.fillWidth: true; variant: "primary"; text: root.info.ok || "OK"; onClicked: { root.open = false; root.accepted(); } }
            }
        }
    }
}
