import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property var p: node.p
    readonly property bool vertical: p.orientation === "vertical"
    readonly property bool fills: !vertical
    readonly property bool alignTop: true
    implicitWidth: layout.implicitWidth
    implicitHeight: layout.implicitHeight

    // модель меняется только вместе с названиями, а не при каждом переключении
    readonly property string key: JSON.stringify([p.titles, p.icons])
    property var entries: []
    onKeyChanged: {
        var d = JSON.parse(key);
        entries = d[0].map(function (title, i) { return { title: title, icon: d[1][i] || "" }; });
    }

    property Item current: null
    property bool ready: false
    function locate() { current = repeater.itemAt(p.value); }
    onPChanged: locate()
    Component.onCompleted: { locate(); Qt.callLater(function () { root.ready = true; }); }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: root.vertical ? width : layout.implicitWidth
        contentHeight: root.vertical ? layout.implicitHeight : height
        interactive: contentWidth > width || contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Rectangle {
            id: mark
            readonly property bool line: root.p.style === "line"
            readonly property bool smooth: root.ready && root.p.animated && Theme.animations
            visible: root.current !== null
            x: !root.current ? 0 : root.current.x + (line && !root.vertical ? 8 : 0)
            y: !root.current ? 0 : root.current.y + (line ? (root.vertical ? 7 : root.current.height - 2) : 0)
            width: !root.current ? 0 : (line ? (root.vertical ? 3 : root.current.width - 16) : root.current.width)
            height: !root.current ? 0 : (line ? (root.vertical ? root.current.height - 14 : 2) : root.current.height)
            radius: line ? 1.5 : 9
            color: line ? Theme.accent : (root.p.style === "pill" ? "#2BFFB45E" : "transparent")
            border.width: line ? 0 : (root.p.style === "outline" ? 2 : 1)
            border.color: root.p.style === "outline" ? Theme.accent : "#80FFB45E"
            Behavior on x { enabled: mark.smooth; NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
            Behavior on y { enabled: mark.smooth; NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
            Behavior on width { enabled: mark.smooth; NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
            Behavior on height { enabled: mark.smooth; NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
        }

        GridLayout {
            id: layout
            width: root.vertical ? flick.width : implicitWidth
            columns: root.vertical ? 1 : Math.max(1, root.entries.length)
            columnSpacing: 4
            rowSpacing: 4
            Repeater {
                id: repeater
                model: root.entries
                onItemAdded: Qt.callLater(root.locate)
                onItemRemoved: Qt.callLater(root.locate)
                Rectangle {
                    id: tab
                    required property var modelData
                    required property int index
                    readonly property bool on: root.p.value === index
                    Layout.fillWidth: root.vertical
                    implicitWidth: content.implicitWidth + 28
                    implicitHeight: 34
                    radius: 9
                    color: area.containsMouse && !on ? "#14FFFFFF" : "transparent"
                    Row {
                        id: content
                        anchors.verticalCenter: parent.verticalCenter
                        x: root.vertical ? 14 : (parent.width - width) / 2
                        spacing: 8
                        IconGlyph { visible: tab.modelData.icon.length > 0; width: 16; height: 16; anchors.verticalCenter: parent.verticalCenter; name: tab.modelData.icon; color: tab.on ? Theme.accent : Theme.textMuted }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: tab.modelData.title; textFormat: Text.PlainText; color: tab.on ? Theme.textPrimary : Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.DemiBold
                               Behavior on color { ColorAnimation { duration: Theme.animations && root.p.animated ? 180 : 0 } } }
                    }
                    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.node.commit(tab.index) }
                }
            }
        }
    }
}
