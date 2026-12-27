import QtQuick
import QtQuick.Layouts
import "."

// Дети контейнера. В отличие от Repeater по массиву не пересоздаёт всех при изменении:
// добавляет, переставляет и убирает по одному - поэтому их можно анимировать.
Repeater {
    id: kids
    property var node
    property string axis: "v"        // v | h | grid
    property real gap: 0
    property bool animated: true
    property bool ready: false
    property bool busy: false        // идёт перестройка (для плавного сдвига в сетке)
    readonly property var target: node ? node.kids : []

    model: ListModel {}
    delegate: UniNode {
        required property var model
        required property int index
        node: model.widget
        axis: kids.axis
        gap: kids.gap
        sliding: kids.busy && kids.axis === "grid"
        Layout.alignment: kids.axis === "grid" ? Qt.AlignTop : (alignTop ? Qt.AlignTop : Qt.AlignVCenter)
        onGone: { kids.settle(); kids.model.remove(index); }
    }

    // свойством, а не дочерним объектом: у Repeater свойство по умолчанию - delegate
    property Timer calm: Timer { interval: 600; onTriggered: kids.busy = false }
    function settle() { busy = true; calm.restart(); }

    function sync() {
        var want = target, list = model, i, k;
        var animate = ready && animated && Theme.widgetAnimations && node.p.animate !== false;
        if (animate) settle();
        for (i = list.count - 1; i >= 0; i--) {
            var old = list.get(i).widget;
            if (want.indexOf(old) >= 0) continue;
            var item = itemAt(i);
            if (animate && item && old && old.p.animate !== false && item.visible) item.leave();
            else list.remove(i);
        }
        var j = 0;
        for (i = 0; i < want.length; i++) {
            while (j < list.count && want.indexOf(list.get(j).widget) < 0) j++;
            var found = -1;
            for (k = j; k < list.count; k++)
                if (list.get(k).widget === want[i]) { found = k; break; }
            if (found < 0) {
                list.insert(j, { widget: want[i] });
                if (animate && want[i].p.animate !== false) itemAt(j).enter();
            } else {
                if (found !== j) list.move(found, j, 1);
                itemAt(j).stay();
            }
            j++;
        }
    }
    onTargetChanged: if (ready) sync()
    Component.onCompleted: { sync(); ready = true; }
}
