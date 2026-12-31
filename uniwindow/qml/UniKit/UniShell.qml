import QtQuick
import QtQuick.Window
import QtQml.Models
import QtQuick.Controls
import QtQuick.Effects
import Qt5Compat.GraphicalEffects
import "."

// Общая оболочка окна: фон, заголовок, нижняя панель, настройки,
// диалог, уведомления, drag&drop и ручки изменения размера.
Window {
    id: win
    visible: false
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint
    title: uni.info.title

    readonly property var view: uni.view
    readonly property var ui: uni.ui
    readonly property bool eco: view.ui_style === "eco"
    readonly property bool aerogel: view.ui_style === "aerogel"
    readonly property bool animations: view.animations && !eco
    readonly property bool glassOn: !eco && (aerogel || view.glass)
    readonly property real surfaceAlpha: glassOn ? view.glass_opacity : 1.0
    readonly property bool fullScreen: visibility === Window.FullScreen
    readonly property bool edgeToEdge: fullScreen || visibility === Window.Maximized
    // скругление меняется плавно: от острых углов к скруглённым и обратно
    property real cornerRadius: view.rounded && !eco && !edgeToEdge ? 24 : 0
    Behavior on cornerRadius {
        enabled: win.animations && !win.crossfading && !win.edgeToEdge
        NumberAnimation { duration: 320; easing.type: Easing.InOutCubic }
    }
    readonly property bool hasBottom: uni.leftActions.length + uni.centerActions.length + uni.rightActions.length > 0
    property bool settingsOpen: false
    // своя страница «в край»: без боковых полей, заголовок всегда на месте
    readonly property bool bleed: ui.bleed === "1"
    readonly property bool modal: uni.overlayModal || confirmDialog.open || widgetDialog.open || (picker.item !== null && picker.item.open)
    readonly property var features: uni.features
    property bool chromeAwake: true
    readonly property bool chromeShown: !fullScreen || bleed || chromeAwake || settingsOpen || modal

    property real aeroMix: aerogel ? 1 : 0
    // при смене стиля переход целиком делает crossfade, свои анимации фона ему мешают
    Behavior on aeroMix { NumberAnimation { duration: win.animations && !win.crossfading ? 420 : 0; easing.type: Easing.InOutCubic } }

    Binding { target: Theme; property: "animations"; value: win.animations }
    Binding { target: Theme; property: "widgetAnimations"; value: win.animations && uni.widgetAnimations }
    Binding { target: Theme; property: "aeroMix"; value: win.aeroMix }
    Binding { target: Theme; property: "radiusWindow"; value: win.cornerRadius }
    Binding { target: Theme; property: "baseBlocked"; value: win.modal || win.settingsOpen || uni.overlayBlocked }
    Binding { target: Theme; property: "strings"; value: uni.strings }
    onActiveChanged: Theme.hintEpoch++
    onSettingsOpenChanged: { Theme.hintEpoch++; uni.settingsStateChanged(settingsOpen); }

    function wake() { chromeAwake = true; if (fullScreen) sleepTimer.restart(); }
    onFullScreenChanged: wake()
    Timer { id: sleepTimer; interval: 2500; onTriggered: win.chromeAwake = false }

    // ---- открытие и закрытие: окно разворачивается из линии и сворачивается в неё
    property real fold: 1
    property bool foldDone: false
    property bool shownOnce: false
    Component.onCompleted: if (animations && view.close_animation) fold = 0
    onVisibleChanged: if (visible && !shownOnce) { shownOnce = true; if (fold < 1) unfold.start(); }
    SequentialAnimation {
        id: unfold
        PauseAnimation { duration: 90 }
        NumberAnimation { target: win; property: "fold"; to: 1; duration: 260; easing.type: Easing.OutCubic }
    }
    NumberAnimation {
        id: folding
        target: win; property: "fold"; to: 0; duration: 240; easing.type: Easing.InCubic
        onFinished: { win.foldDone = true; win.close(); }
    }
    // ---- скрытие в трей: та же анимация, что при закрытии, но окно остаётся
    NumberAnimation {
        id: tucking
        target: win; property: "fold"; to: 0; duration: 200; easing.type: Easing.InCubic
        onFinished: { win.hide(); win.fold = 1; }
    }
    Connections {
        target: uni
        function onHideRequested() {
            win.settingsOpen = false;
            if (win.animations && win.view.close_animation && win.visibility !== Window.Minimized) {
                unfold.stop(); tucking.restart();
            } else win.hide();
        }
        function onShowRequested() {
            tucking.stop();
            if (win.animations && win.view.close_animation) { win.fold = 0; unfold.restart(); }
            else win.fold = 1;
        }
    }
    onClosing: function (close) {
        if (!foldDone && !uni.closeAllowed()) { close.accepted = false; return; }
        if (foldDone || visibility === Window.Minimized || !animations || !view.close_animation) return;
        unfold.stop();
        close.accepted = false;
        if (!folding.running) folding.start();
    }

    Item {
        id: surface
        anchors.fill: parent
        transform: Scale { origin.y: win.height / 2; yScale: win.fold }

        TapHandler {
            acceptedButtons: Qt.AllButtons
            gesturePolicy: TapHandler.DragThreshold
            grabPermissions: PointerHandler.ApprovesTakeOverByAnything
            onPressedChanged: if (pressed) Theme.hintEpoch++
        }
        HoverHandler {
            property point last: Qt.point(-1, -1)
            onPointChanged: {
                var p = point.scenePosition;
                if (Math.abs(p.x - last.x) < 1 && Math.abs(p.y - last.y) < 1) return;
                last = Qt.point(p.x, p.y);
                win.wake();
            }
        }

        Item { id: hintLayer; anchors.fill: parent; z: 100000; enabled: false; Component.onCompleted: Theme.hintLayer = hintLayer }

        // ---- фон ----------------------------------------------------------
        Rectangle { id: windowMask; anchors.fill: parent; radius: win.cornerRadius; visible: false; layer.enabled: true }
        Item {
            anchors.fill: parent
            layer.enabled: !uniSoftware && win.cornerRadius > 0
            layer.effect: OpacityMask { maskSource: windowMask }

            Item {
                anchors.fill: parent
                opacity: 1.0 - win.aeroMix
                visible: opacity > 0.001
                Rectangle {
                    anchors.fill: parent
                    radius: win.cornerRadius
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Qt.rgba(0.055, 0.072, 0.105, win.surfaceAlpha) }
                        GradientStop { position: 0.55; color: Qt.rgba(0.030, 0.040, 0.059, win.surfaceAlpha) }
                        GradientStop { position: 1.0; color: Qt.rgba(0.022, 0.030, 0.046, win.surfaceAlpha) }
                    }
                }
                Image { id: art; anchors.fill: parent; source: win.ui.cover; sourceSize.width: 192; sourceSize.height: 192
                        fillMode: Image.PreserveAspectCrop; asynchronous: true; visible: false }
                MultiEffect {
                    anchors.fill: parent
                    source: art
                    visible: !uniSoftware && win.glassOn && win.view.blur && win.ui.cover.length > 0
                    opacity: 0.34
                    blurEnabled: true
                    blur: 0.9
                    blurMax: 64
                    saturation: -0.25
                }
                Rectangle {
                    anchors.fill: parent
                    radius: win.cornerRadius
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Qt.rgba(0.02, 0.032, 0.055, 0.28) }
                        GradientStop { position: 0.45; color: Qt.rgba(0.02, 0.029, 0.047, 0.55) }
                        GradientStop { position: 1.0; color: Qt.rgba(0.012, 0.019, 0.031, 0.84) }
                    }
                }
                Rectangle {
                    visible: !uniSoftware && !win.eco
                    width: 520; height: 320
                    x: parent.width - width * 0.45; y: -height * 0.55
                    radius: width / 2; rotation: -18
                    color: Qt.rgba(1.0, 0.70, 0.36, 0.035)
                }
                Rectangle { anchors.fill: parent; radius: win.cornerRadius; color: "transparent"; border.width: 1; border.color: "#30FFFFFF" }
            }

            AerogelBackdrop {
                anchors.fill: parent
                opacity: win.aeroMix
                visible: opacity > 0.001
                density: win.view.glass_opacity
                haze: win.view.aero_haze
                scatter: win.view.aero_scatter
                warmth: win.view.aero_warmth
                grainAmount: win.view.aero_grain
                blurAmount: win.view.aero_blur
                rim: win.view.aero_rim
                shine: win.view.aero_shine
                flow: win.view.aero_flow
                veil: win.view.aero_veil
                cover: win.ui.cover
                grain: uniGrain
                animated: win.animations && win.visible && win.visibility !== Window.Minimized
                cornerRadius: win.cornerRadius
            }
        }

        // ---- содержимое ----------------------------------------------------
        Item {
            z: win.bleed ? 1 : 0        // своя страница «в край» может заходить под кнопки заголовка
            anchors.fill: parent
            anchors.leftMargin: win.fullScreen || win.bleed ? 0 : 16
            anchors.rightMargin: win.fullScreen || win.bleed ? 0 : 16
            anchors.topMargin: win.fullScreen && !win.bleed ? 0 : topBar.height
            anchors.bottomMargin: win.fullScreen ? 0 : (win.hasBottom ? bottomBar.height : (win.bleed ? 0 : 16))

            Loader { anchors.fill: parent; source: win.ui.content }

            Flickable {
                id: pageFlick
                anchors.fill: parent
                visible: uni.page !== null
                contentWidth: width
                contentHeight: pageNode.height
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: pageFlick.contentHeight > pageFlick.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
                UniNode {
                    id: pageNode
                    node: uni.page
                    width: pageFlick.width
                    height: Math.max(implicitHeight, pageFlick.height)
                }
            }

            Column {
                anchors.centerIn: parent
                width: Math.min(420, parent.width - 40)
                spacing: 14
                visible: uni.page === null && win.ui.content.length === 0 && win.ui.hintTitle.length > 0
                IconGlyph { anchors.horizontalCenter: parent.horizontalCenter; width: 74; height: 74; autoHover: true
                            name: win.ui.hintIcon; color: Qt.rgba(1.0, 0.70, 0.37, 0.55); lineWidth: 1.1 }
                Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                       text: win.ui.hintTitle; textFormat: Text.PlainText; color: Theme.textPrimary
                       font.family: Theme.fontFamily; font.pixelSize: 18; font.weight: Font.DemiBold }
                Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                       text: win.ui.hintText; textFormat: Text.PlainText; color: Theme.textMuted
                       font.family: Theme.fontFamily; font.pixelSize: 12 }
            }
        }

        // ---- заголовок -----------------------------------------------------
        Item {
            id: topBar
            width: parent.width
            height: win.features.title_bar ? 58 : 16
            opacity: win.features.title_bar && win.chromeShown ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: Theme.animations ? 180 : 0 } }

            Rectangle { anchors.fill: parent; visible: win.fullScreen; color: "#CC0A0F17" }
            MouseArea {
                anchors.fill: parent
                property point start
                onPressed: function (m) { start = Qt.point(m.x, m.y); }
                // перетаскивание начинается после сдвига, чтобы двойной клик не терялся
                onPositionChanged: function (m) {
                    if (pressed && !win.fullScreen && win.features.movable && Math.abs(m.x - start.x) + Math.abs(m.y - start.y) > 4)
                        uni.startMove();
                }
                onDoubleClicked: uni.toggleMaximize()
            }
            Row {
                id: brand
                x: 22
                anchors.verticalCenter: parent.verticalCenter
                spacing: 10
                Rectangle {
                    width: 30; height: 30; radius: 9
                    color: "#141C29"; border.width: 1; border.color: "#2BFFFFFF"
                    IconGlyph { anchors.centerIn: parent; width: 20; height: 20; name: uni.info.icon; color: Theme.accent; lineWidth: 1.8 }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: -1
                    Text { text: uni.info.title.toUpperCase(); color: Theme.textPrimary; font.family: Theme.fontFamily
                           font.pixelSize: 13; font.weight: Font.DemiBold; font.letterSpacing: 2.0 }
                    Text { visible: text.length > 0; text: uni.info.subtitle; color: Theme.textMuted; font.family: Theme.fontFamily
                           font.pixelSize: 9; font.letterSpacing: 0.8 }
                }
                Rectangle { width: 1; height: 18; color: "#20FFFFFF"; anchors.verticalCenter: parent.verticalCenter }
                Rectangle { width: 7; height: 7; radius: 4; anchors.verticalCenter: parent.verticalCenter
                            color: win.ui.status.length > 0 ? win.ui.status : Theme.accent }
            }
            Text {
                anchors.left: brand.right; anchors.leftMargin: 10
                anchors.right: actions.left; anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: win.ui.header
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: 11
            }
            Row {
                id: actions
                anchors.right: parent.right; anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                UniActions { actions: uni.topActions; hintBelow: true }
                Item { width: 6; height: 1 }
                MiniButton { visible: win.features.settings_button; icon: "settings"; toolTip: Theme.tr("Настройки"); hintBelow: true; hintAlign: "right"; active: win.settingsOpen; onClicked: win.settingsOpen = !win.settingsOpen }
                MiniButton { visible: win.features.minimizable; icon: "minimize"; toolTip: Theme.tr("Свернуть"); hintBelow: true; hintAlign: "right"; onClicked: uni.minimizeWindow() }
                MiniButton { visible: win.features.can_maximize; icon: "maximize"; toolTip: Theme.tr("Развернуть"); hintBelow: true; hintAlign: "right"; onClicked: uni.toggleMaximize() }
                MiniButton { visible: win.features.closable; icon: "close"; collapseOnClick: true; toolTip: Theme.tr("Закрыть"); hintBelow: true; hintAlign: "right"; onClicked: uni.closeWindow() }
            }
        }

        // ---- нижняя панель -------------------------------------------------
        Item {
            id: bottomBar
            anchors.bottom: parent.bottom
            width: parent.width
            height: 76
            opacity: win.chromeShown && win.hasBottom ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: Theme.animations ? 180 : 0 } }
            Rectangle { anchors.fill: parent; visible: win.fullScreen; color: "#CC0A0F17" }
            UniActions { x: 24; anchors.verticalCenter: parent.verticalCenter; actions: uni.leftActions }
            UniActions { anchors.centerIn: parent; actions: uni.centerActions }
            UniActions { anchors.right: parent.right; anchors.rightMargin: 24; anchors.verticalCenter: parent.verticalCenter
                         actions: uni.rightActions; hintAlign: "right" }
        }

        // ---- слой приложения поверх всего окна (Theme.overlayLayer) ---------
        Item {
            z: uni.overlayModal ? 350 : 50          // свой модальный диалог - выше настроек
            anchors.fill: parent
            Component.onCompleted: Theme.overlayLayer = this
        }

        // ---- уведомление ---------------------------------------------------
        Rectangle {
            id: toast
            property bool isError: false
            property string message: ""
            z: 450
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: win.hasBottom ? bottomBar.height + 10 : 24
            width: Math.min(parent.width - 60, toastText.implicitWidth + 32)
            height: 34
            radius: 12
            color: "#F20A0F17"
            border.width: 1
            border.color: isError ? "#80FF7A7A" : "#33FFFFFF"
            opacity: 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: Theme.animations ? 180 : 0 } }
            Timer { id: toastTimer; interval: 3200; onTriggered: toast.opacity = 0 }
            Text { id: toastText; anchors.centerIn: parent; width: Math.min(implicitWidth, toast.width - 24)
                   text: toast.message; textFormat: Text.PlainText; elide: Text.ElideMiddle
                   color: toast.isError ? Theme.danger : Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 12 }
        }

        // ---- настройки -----------------------------------------------------
        MouseArea { z: 290; anchors.fill: parent; visible: win.settingsOpen; onClicked: win.settingsOpen = false; onWheel: function (w) {} }
        UniSettings {
            id: settingsPanel
            z: 300
            property real reveal: win.settingsOpen ? 1 : 0
            Behavior on reveal { NumberAnimation { duration: Theme.animations ? 260 : 0; easing.type: Easing.OutCubic } }
            visible: reveal > 0
            enabled: win.settingsOpen
            opacity: reveal
            transform: Translate { x: (1 - settingsPanel.reveal) * 60 }
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.margins: 12
            anchors.topMargin: 58
            width: Math.min(uni.info.settingsWidth || 360, win.width - 24)
            MouseArea { anchors.fill: parent; z: -1; onWheel: function (w) {} }
        }

        // ---- drag & drop ---------------------------------------------------
        DropArea {
            anchors.fill: parent
            z: 40
            enabled: uni.acceptsDrop && win.features.drag_and_drop && !win.modal
            onEntered: function (drag) { if (drag.hasUrls) dropOverlay.visible = true; }
            onExited: dropOverlay.visible = false
            onDropped: function (drop) { dropOverlay.visible = false; if (drop.hasUrls) uni.drop(drop.urls); }
        }
        Rectangle {
            id: dropOverlay
            z: 41
            anchors.fill: parent
            visible: false
            color: "#D90A0F18"
            radius: win.cornerRadius
            border.width: 2
            border.color: "#80FFB45E"
            Column {
                anchors.centerIn: parent
                spacing: 12
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: Theme.tr("Отпустите, чтобы открыть")
                       color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 22; font.weight: Font.DemiBold }
                Text { anchors.horizontalCenter: parent.horizontalCenter; visible: text.length > 0; text: Theme.hint("drop")
                       color: Theme.textSecondary; font.family: Theme.fontFamily; font.pixelSize: 11 }
            }
        }

        // диалог выбора файлов создаётся на время запроса и уничтожается после закрытия
        Loader {
            id: picker
            anchors.fill: parent
            z: 417
            active: false
            sourceComponent: UniBrowser {
                onAccepted: function (ident, paths, label) { uni.pickAccepted(ident, paths, label); }
                onCancelled: function (ident, reason) { uni.pickCancelled(ident, reason); }
                onVisibleChanged: if (!visible && !open) Qt.callLater(picker.release)
            }
            function release() { if (item && !item.open && !item.visible) active = false; }
        }

        UniDialog { id: widgetDialog; anchors.fill: parent; z: 415; onAccepted: uni.dialogAccepted() }

        UniConfirm { id: confirmDialog; anchors.fill: parent; z: 420; onAccepted: uni.confirmAccepted() }
    }

    // ---- смена стиля: кадр прежнего вида плавно смешивается с живым новым -----
    property bool crossfading: false
    property var crossfadeGrab: null             // держит снимок прежнего вида живым
    Image { id: fadeFrom; anchors.fill: parent; visible: false }
    ShaderEffectSource {
        id: fadeTo
        anchors.fill: parent
        visible: false
        sourceItem: win.crossfading ? surface : null
        hideSource: win.crossfading              // на экране только смесь двух кадров
    }
    ShaderEffect {
        id: fadeEffect
        property var fromImage: fadeFrom
        property var toImage: fadeTo
        property real progress: 0
        property real fromRadius: 0                          // скругление прежнего вида
        property real toRadius: win.cornerRadius             // и нового: углы меняются между ними
        property vector2d itemSize: Qt.vector2d(width, height)
        anchors.fill: parent
        z: 900
        visible: win.crossfading
        fragmentShader: Qt.resolvedUrl("crossfade.frag.qsb")
    }
    SequentialAnimation {
        id: crossfadeRun
        PauseAnimation { duration: 90 }          // новые значения успевают примениться
        NumberAnimation { target: fadeEffect; property: "progress"; from: 0; to: 1; duration: 380; easing.type: Easing.InOutQuad }
        ScriptAction { script: { win.crossfading = false; fadeFrom.source = ""; win.crossfadeGrab = null; } }
    }
    function crossfade(action, animate) {
        // программный рендер шейдеры не рисует - там смена мгновенная
        if (!animate || !win.visible || crossfading || uniSoftware) { action(); return; }
        var ratio = Screen.devicePixelRatio;
        var started = surface.grabToImage(function (result) {
            win.crossfadeGrab = result;
            fadeFrom.source = result.url;
            fadeEffect.progress = 0;
            fadeEffect.fromRadius = win.cornerRadius;
            win.crossfading = true;
            action();
            crossfadeRun.restart();
        }, Qt.size(Math.round(surface.width * ratio), Math.round(surface.height * ratio)));
        if (!started) action();
    }
    // присваивание, а не Binding: функцию тот записать в свойство не даёт
    Item { Component.onCompleted: Theme.crossfade = win.crossfade }

    // ---- изменение размера: все 4 стороны и 4 угла --------------------------
    Repeater {
        model: [Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge, Qt.RightEdge,
                Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge,
                Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge]
        MouseArea {
            required property int modelData
            readonly property bool l: modelData & Qt.LeftEdge
            readonly property bool r: modelData & Qt.RightEdge
            readonly property bool t: modelData & Qt.TopEdge
            readonly property bool b: modelData & Qt.BottomEdge
            readonly property bool corner: (l || r) && (t || b)
            z: corner ? 1001 : 1000
            visible: !win.edgeToEdge && (!(l || r) || win.features.resizable_width) && (!(t || b) || win.features.resizable_height)
            x: r ? win.width - width : 0
            y: b ? win.height - height : 0
            width: corner ? 16 : (l || r ? 5 : win.width)
            height: corner ? 16 : (t || b ? 5 : win.height)
            cursorShape: !corner ? (l || r ? Qt.SizeHorCursor : Qt.SizeVerCursor)
                                 : ((l && t) || (r && b) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor)
            onPressed: uni.startResize(modelData)
        }
    }

    // ---- горячие клавиши ----------------------------------------------------
    Instantiator {
        model: uni.shortcuts
        delegate: Shortcut {
            required property int index
            required property string modelData
            sequence: modelData
            enabled: !win.modal
            onActivated: uni.triggerShortcut(index)
        }
    }
    Shortcut { sequence: "F11"; enabled: !win.modal && win.features.fullscreen; onActivated: uni.toggleFullScreen() }
    Shortcut {
        sequence: "Escape"
        enabled: !win.modal
        onActivated: {
            if (win.settingsOpen) { win.settingsOpen = false; return; }
            var covered = uni.overlayBlocked;
            uni.escape();                              // своя панель приложения
            if (!covered && win.fullScreen) uni.toggleFullScreen();
        }
    }

    Connections {
        target: uni
        function onSettingsRequested(open) { win.settingsOpen = open && win.features.settings_button; }
        function onToast(message, isError) { toast.message = message; toast.isError = isError; toast.opacity = 1; toastTimer.restart(); }
        function onPickRequested(options) { win.settingsOpen = false; picker.active = true; picker.item.show(options); }
        function onPickCancel(reason) { if (picker.item) picker.item.close(reason); }
        function onDialogRequested() { win.settingsOpen = false; widgetDialog.show(uni.dialogNode, uni.dialogInfo); }
        function onConfirmRequested(title, message, ok, danger) { win.settingsOpen = false; confirmDialog.show(title, message, ok, danger); }
    }
}
