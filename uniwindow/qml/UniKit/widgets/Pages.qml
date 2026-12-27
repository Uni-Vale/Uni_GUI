import QtQuick
import QtQuick.Layouts
import ".."

Item {
    id: root
    property var node
    readonly property var p: node.p
    readonly property bool fills: true
    readonly property var wanted: node.kids.length > 0 ? node.kids[Math.max(0, Math.min(p.value, node.kids.length - 1))] : null

    property var current: null
    property var previous: null
    property real t: 1              // ход перехода 0..1
    property int dir: 1
    property real curHeight: 0
    property real prevHeight: 0
    implicitWidth: 200
    implicitHeight: prevHeight * (1 - t) + curHeight * t
    clip: t < 1

    NumberAnimation { id: move; target: root; property: "t"; from: 0; to: 1; duration: root.p.duration; easing.type: Easing.InOutCubic; onFinished: root.previous = null }

    function select() {
        if (wanted === current) return;
        var from = node.kids.indexOf(current), to = node.kids.indexOf(wanted);
        move.stop();
        previous = from >= 0 ? current : null;
        prevHeight = curHeight;
        dir = to > from ? 1 : -1;
        current = wanted;
        if (previous && Theme.animations && p.transition !== "none" && p.duration > 0) { t = 0; move.start(); }
        else { t = 1; previous = null; }
    }
    onWantedChanged: Qt.callLater(select)
    Component.onCompleted: current = wanted

    UniKids {
        node: root.node
        animated: false
        delegate: UniNode {
            id: page
            required property var model
            node: model.widget
            readonly property bool incoming: node === root.current
            readonly property bool outgoing: node === root.previous && root.t < 1
            readonly property string kind: root.p.transition
            readonly property real t: root.t
            // доля смещения: входящая 1 -> 0, уходящая 0 -> -1
            readonly property real shift: incoming ? (1 - t) * root.dir : -t * root.dir
            readonly property real fade: kind === "fade" || kind === "zoom" ? (incoming ? t : 1 - t)
                                        : (kind === "cover" && outgoing ? 1 - t : 1)

            width: root.width
            height: root.height
            visible: (incoming || outgoing) && p.visible !== false
            enabled: incoming && p.enabled !== false
            opacity: (p.enabled !== false ? 1 : 0.4) * fade
            z: incoming ? 1 : 0
            x: kind === "slide" || (kind === "cover" && incoming) ? shift * root.width
               : (kind === "cover" ? shift * root.width * 0.25 : 0)
            y: kind === "slide_up" ? shift * root.height : 0
            scale: kind === "zoom" ? (incoming ? 0.92 + 0.08 * t : 1 + 0.05 * t) : 1
            transform: Scale {
                origin.y: page.height / 2
                yScale: page.kind !== "fold" ? 1 : Math.max(0, page.incoming ? 2 * page.t - 1 : 1 - 2 * page.t)
            }
            // высота контейнера следует за текущей страницей
            Binding { target: root; property: "curHeight"; value: page.implicitHeight; when: page.incoming; restoreMode: Binding.RestoreNone }
        }
    }
}
