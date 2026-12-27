import QtQuick
import QtQuick.Layouts
import ".."
import QtQuick.Controls as C

Item {
    id: root
    property var node
    readonly property bool fills: true
    implicitWidth: 180
    implicitHeight: 34
    C.ComboBox {
        id: box
        anchors.fill: parent
        model: root.node.p.options
        currentIndex: root.node.p.value
        onActivated: function (i) { root.node.commit(i); currentIndex = Qt.binding(function () { return root.node.p.value; }); }
        background: Rectangle { radius: 10; color: box.hovered ? "#1FFFFFFF" : "#12FFFFFF"; border.width: 1; border.color: box.popup.visible || box.activeFocus ? "#80FFB45E" : "#22FFFFFF" }
        contentItem: Text { leftPadding: 12; text: box.displayText; textFormat: Text.PlainText; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 12 }
        indicator: IconGlyph { x: box.width - 24; anchors.verticalCenter: parent.verticalCenter; width: 12; height: 12; name: "chevronDown"; color: Theme.textSecondary; lineWidth: 1.8 }
        delegate: C.ItemDelegate {
            required property string modelData
            required property int index
            width: box.width - 8
            height: 30
            contentItem: Text { text: modelData; textFormat: Text.PlainText; verticalAlignment: Text.AlignVCenter; color: box.currentIndex === index ? Theme.accent : Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 12 }
            background: Rectangle { radius: 8; color: box.highlightedIndex === index ? "#1FFFFFFF" : "transparent" }
        }
        popup: C.Popup {
            y: box.height + 4; width: box.width; padding: 4
            implicitHeight: Math.min(220, list.contentHeight + 8)
            contentItem: ListView { id: list; clip: true; model: box.popup.visible ? box.delegateModel : null; currentIndex: box.highlightedIndex }
            background: Rectangle { radius: 12; color: "#F8101722"; border.width: 1; border.color: "#33FFFFFF" }
        }
    }
}
