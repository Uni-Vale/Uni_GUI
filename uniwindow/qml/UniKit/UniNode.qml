import QtQuick
import QtQuick.Layouts
import "."

// Один узел дерева виджетов: загружает QML виджета и применяет общие свойства.
Item {
    id: root
    property var node: null
    property bool fillByDefault: true
    readonly property var p: node ? node.p : ({})
    readonly property bool stretched: p.stretch === undefined || p.stretch === null
        ? (loader.item && loader.item.fills !== undefined ? loader.item.fills : false) : p.stretch

    // ---- появление, исчезновение, сдвиг (управляет UniKids) ----
    property string axis: ""
    property real gap: 0
    property real reveal: 1
    property real full: 0
    property bool leaving: false
    property bool sliding: false
    readonly property bool moving: reveal < 1
    readonly property bool growX: moving && axis === "h"
    readonly property bool growY: moving && axis === "v"
    readonly property bool alignTop: loader.item !== null && loader.item.alignTop === true
    signal gone()

    // при исчезновении - от текущего размера; при появлении растём до того,
    // что выделит компоновщик (растянутые ограничены только родителем)
    readonly property real capX: full > 0 ? full : (stretched && parent ? parent.width : implicitWidth)
    readonly property real capY: full > 0 ? full : (p.stretch === true && parent ? parent.height : implicitHeight)

    NumberAnimation {
        id: grow
        target: root; property: "reveal"; duration: 220; easing.type: Easing.OutCubic
        onFinished: { if (root.leaving) root.gone(); else root.full = 0; }
    }
    function enter() { full = 0; reveal = 0; grow.to = 1; grow.restart(); }
    function leave() {
        if (leaving) return;
        full = axis === "h" ? width : height;
        leaving = true;
        grow.to = 0;
        grow.restart();
    }
    function stay() {
        if (!leaving) return;
        leaving = false;
        grow.to = 1;
        grow.restart();
    }

    property real dx: 0
    property real dy: 0
    property real lastX: 0
    property real lastY: 0
    onXChanged: { if (sliding && !moving && width > 0) { dx += lastX - x; slideX.restart(); } lastX = x; }
    onYChanged: { if (sliding && !moving && height > 0) { dy += lastY - y; slideY.restart(); } lastY = y; }
    NumberAnimation { id: slideX; target: root; property: "dx"; to: 0; duration: 220; easing.type: Easing.OutCubic }
    NumberAnimation { id: slideY; target: root; property: "dy"; to: 0; duration: 220; easing.type: Easing.OutCubic }
    transform: Translate { x: root.dx; y: root.dy }
    scale: axis === "grid" ? 0.9 + 0.1 * reveal : 1
    clip: growX || growY

    implicitWidth: p.width > 0 ? p.width : (loader.item ? Math.ceil(loader.item.implicitWidth) : 0)
    implicitHeight: p.height > 0 ? p.height : (loader.item ? Math.ceil(loader.item.implicitHeight) : 0)
    visible: p.visible !== false
    enabled: p.enabled !== false && !leaving
    opacity: (p.enabled !== false ? 1 : 0.4) * reveal

    Layout.fillWidth: stretched
    Layout.fillHeight: p.stretch === true
    Layout.preferredWidth: growX ? Math.min(implicitWidth, capX) * reveal : implicitWidth
    Layout.preferredHeight: growY ? capY * reveal : implicitHeight
    Layout.minimumWidth: growX ? 0 : -1
    Layout.minimumHeight: growY ? 0 : -1
    Layout.maximumWidth: growX ? capX * reveal : Number.POSITIVE_INFINITY
    Layout.maximumHeight: growY ? capY * reveal : Number.POSITIVE_INFINITY
    // вместе с элементом сворачиваем и зазор рядом с ним
    Layout.leftMargin: growX ? -gap * (1 - reveal) : 0
    Layout.topMargin: growY ? -gap * (1 - reveal) : 0
    Layout.alignment: alignTop ? Qt.AlignTop : Qt.AlignVCenter

    property var held: null          // виджет, удерживаемый этим элементом
    function reload() {
        if (node === held) return;
        var old = held;
        held = node;
        if (node) { node.retain(); loader.setSource(node.source, { node: node }); }
        else loader.source = "";
        if (old) old.release();
    }
    onNodeChanged: reload()
    Component.onCompleted: reload()
    Component.onDestruction: if (held) held.release()

    // во время анимации содержимое не сжимается, а приоткрывается
    Loader {
        id: loader
        width: root.growX ? (root.full > 0 ? root.full : Math.max(root.implicitWidth, root.width)) : root.width
        height: root.growY ? (root.full > 0 ? root.full : Math.max(root.implicitHeight, root.height)) : root.height
    }

    HoverHandler { id: hover }
    HintPlate { text: root.p.tooltip || ""; shown: hover.hovered; below: true }
}
