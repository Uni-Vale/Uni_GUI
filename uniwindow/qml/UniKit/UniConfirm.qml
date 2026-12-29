import QtQuick
import QtQuick.Layouts
import "."

FocusScope {
    id: root
    readonly property bool isOverlay: true
    property bool open: false
    property string title: ""
    property string message: ""
    property string okText: "OK"
    property string cancelText: Theme.tr("Отмена")
    property bool danger: false
    signal accepted()

    visible: opacity > 0
    enabled: open
    opacity: open ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.animations ? 180 : 0 } }

    function show(t, m, ok, d) { title = t; message = m; okText = ok; danger = d; open = true; forceActiveFocus(); }
    function close() { open = false; }
    function confirm() { close(); accepted(); }

    Keys.onEscapePressed: close()
    Keys.onReturnPressed: confirm()
    Keys.onEnterPressed: confirm()
    Keys.onTabPressed: function (e) { e.accepted = true; }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusWindow
        color: "#CC050810"
        MouseArea { anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.AllButtons; onClicked: root.close(); onWheel: function (w) {} }
    }

    component Choice: Rectangle {
        id: btn
        property string text: ""
        property bool danger: false
        signal clicked()
        Layout.fillWidth: true
        Layout.preferredHeight: 38
        radius: 12
        color: danger ? (area.containsMouse ? "#FF9494" : Theme.danger)
                      : (area.containsMouse ? "#22FFFFFF" : "#14FFFFFF")
        Text {
            anchors.centerIn: parent
            text: btn.text
            color: btn.danger ? "#1A0808" : Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }
        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 380)
        height: col.implicitHeight + 40
        radius: Theme.radiusLarge
        color: "#F2101722"
        border.width: 1
        border.color: "#33FFFFFF"
        MouseArea { anchors.fill: parent }
        ColumnLayout {
            id: col
            anchors.fill: parent
            anchors.margins: 20
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: root.title
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                text: root.message
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: 12
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Choice { text: root.cancelText; onClicked: root.close() }
                Choice { text: root.okText; danger: root.danger; onClicked: root.confirm() }
            }
        }
    }
}
