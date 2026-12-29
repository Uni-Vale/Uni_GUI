import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "."

// In-app file browser used for every "choose a file / folder / save as" action.
// Modes: "files" (several files), "image" (one picture, large preview),
//        "folder" (pick the current folder), "save" (folder + file name + format).
// Based on BrowserDialog.qml of UNI Image; folders are read by uniwindow/files.py.
Item {
    id: root
    readonly property bool isOverlay: true
    property bool open: false
    visible: opacity > 0
    enabled: open
    opacity: open ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.animations ? 180 : 0 } }

    readonly property var fs: uniFs
    property int requestId: 0
    property bool multiple: true
    property var filters: []               // [{label, exts, ext, images}]
    property int filterIndex: 0
    property string sortKey: "name"
    property bool descending: false
    readonly property var activeFilter: filters.length > 0 ? filters[filterIndex] : null

    property string mode: "files"
    property string heading: ""
    readonly property bool imagesOnly: activeFilter !== null && activeFilter.images
    property string currentPath: ""
    property var entries: []
    property string errorText: ""
    property bool truncated: false
    property var places: []
    property var selected: ({})
    property int selectedCount: 0
    property string previewUrl: ""
    property string previewName: ""
    property string fileName: ""
    property var formats: []               // [{label, ext}] for save mode
    property int formatIndex: 0
    property string writeError: ""
    property bool overwriteArmed: false
    property string confirmText: Theme.tr("Открыть")

    // paths: list of local paths, ext: chosen format extension ("" if none)
    signal accepted(int ident, var paths, string label)
    signal cancelled(int ident, string reason)

    readonly property bool saveMode: mode === "save"
    readonly property bool folderMode: mode === "folder"

    function show(opts) {
        requestId = opts.id;
        mode = opts.mode || "files";
        heading = Theme.tr(opts.title || "");
        multiple = opts.multiple === true;
        filters = mode === "save" ? [] : (opts.filters || []);
        filterIndex = 0;
        formats = mode === "save" ? (opts.filters || []).filter(function (f) { return f.ext.length > 0; }) : [];
        formatIndex = 0;
        fileName = opts.name || "";
        confirmText = Theme.tr(opts.confirm) || (saveMode ? Theme.tr("Сохранить") : (folderMode ? Theme.tr("Выбрать эту папку") : Theme.tr("Открыть")));
        places = fs.places();
        selected = ({});
        selectedCount = 0;
        previewUrl = "";
        previewName = "";
        overwriteArmed = false;
        navigate(fs.startFolder(opts.folder || ""));
        nameField.text = fileName;
        if (saveMode && formats.length > 0 && fileName.length > 0) { applyExtension(); nameField.text = fileName; }
        open = true;
        forceActiveFocus();
    }

    function close(reason) {
        if (!open) return;
        open = false;
        if (reason) cancelled(requestId, reason);
    }
    // Drop the rows (and their thumbnails) once the dialog is gone.
    onVisibleChanged: if (!visible) { entries = []; previewUrl = ""; }

    function navigate(path) {
        var res = fs.listing(path, activeFilter ? activeFilter.exts : [], folderMode, sortKey, descending);
        currentPath = res.path;
        entries = res.entries;
        errorText = Theme.tr(res.error);
        truncated = res.truncated;
        selected = ({});
        selectedCount = 0;
        overwriteArmed = false;
        if (saveMode)
            writeError = fs.checkWritable(currentPath);
        else
            writeError = "";
        list.positionViewAtBeginning();
    }

    // пересортировка без потери выбора
    function resort() {
        entries = fs.listing(currentPath, activeFilter ? activeFilter.exts : [], folderMode, sortKey, descending).entries;
        list.positionViewAtBeginning();
    }

    function goUp() {
        var parent = fs.parentOf(currentPath);
        if (parent.length > 0)
            navigate(parent);
    }

    function formatSize(bytes) {
        if (bytes >= 1048576) return (bytes / 1048576).toFixed(1) + Theme.tr(" МБ");
        if (bytes >= 1024) return Math.round(bytes / 1024) + Theme.tr(" КБ");
        return bytes + Theme.tr(" Б");
    }

    function applyExtension() {
        if (!saveMode || formats.length === 0) return;
        var ext = formats[formatIndex].ext;
        var base = fileName;
        for (var i = 0; i < formats.length; i++)
            if (base.toLowerCase().endsWith("." + formats[i].ext)) { base = base.slice(0, -formats[i].ext.length - 1); break; }
        fileName = base + "." + ext;
        overwriteArmed = false;
    }

    function toggleFile(entry) {
        var copy = multiple ? Object.assign({}, selected) : {};
        if (selected[entry.path]) delete copy[entry.path]; else copy[entry.path] = true;
        selected = copy;
        selectedCount = Object.keys(copy).length;
    }

    function pickFile(entry) {
        overwriteArmed = false;
        if (entry.image) {
            previewUrl = "image://uniThumb/" + encodeURIComponent(entry.path);
            previewName = entry.name;
        }
        if (saveMode) {
            fileName = entry.name;
        } else if (mode === "files") {
            toggleFile(entry);
        } else {
            var one = {};
            one[entry.path] = true;
            selected = one;
            selectedCount = 1;
        }
    }

    function finalPath() {
        var name = fileName.trim();
        if (name.length === 0) return "";
        if (formats.length > 0) {
            var ext = formats[formatIndex].ext;
            if (!name.toLowerCase().endsWith("." + ext)) name += "." + ext;
        }
        return fs.join(currentPath, name);
    }

    readonly property bool canConfirm: saveMode
        ? (fileName.trim().length > 0 && writeError.length === 0 && errorText.length === 0)
        : (folderMode ? (currentPath.length > 0 && errorText.length === 0) : selectedCount > 0)

    function placeName(name) {
        return name.indexOf("Диск ") === 0 ? Theme.tr("Диск") + name.substring(4) : Theme.tr(name);
    }

    function confirm() {
        if (!canConfirm) return;
        var label = saveMode && formats.length > 0 ? formats[formatIndex].label : (activeFilter ? activeFilter.label : "");
        if (saveMode) {
            var target = finalPath();
            if (target.length === 0) return;
            if (fs.exists(target) && !overwriteArmed) {
                overwriteArmed = true;
                return;
            }
            accepted(requestId, [target], label);
        } else if (folderMode) {
            accepted(requestId, [currentPath], label);
        } else {
            accepted(requestId, Object.keys(selected), label);
        }
        close();
    }

    // Scrim: swallows clicks so the viewer behind is not touched.
    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusWindow
        color: "#B3050810"
        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            onClicked: root.close("outside_click")
        }
    }

    Keys.onEscapePressed: root.close("escape")
    Keys.onBackPressed: root.goUp()
    Keys.onPressed: function (event) {
        if (event.key === Qt.Key_Backspace && !nameField.activeFocus && !pathField.activeFocus) {
            root.goUp();
            event.accepted = true;
        }
    }

    Rectangle {
        id: panel
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 820)
        height: Math.min(parent.height - 48, 560)
        radius: Theme.radiusLarge
        color: "#F2101722"
        border.width: 1
        border.color: "#33FFFFFF"

        MouseArea { anchors.fill: parent }   // clicks inside never reach the scrim

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 12

            // --- title + close ------------------------------------------
            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: root.heading
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                MiniButton {
                    icon: "close"
                    toolTip: Theme.tr("Закрыть (Esc)")
                    hintBelow: true
                    hintAlign: "right"
                    onClicked: root.close("close_button")
                }
            }

            // --- path bar --------------------------------------------------
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                MiniButton {
                    icon: "chevronUp"
                    toolTip: Theme.tr("На уровень выше (Backspace)")
                    hintBelow: true
                    enabled: fs.parentOf(root.currentPath).length > 0
                    onClicked: root.goUp()
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    radius: 10
                    color: "#14FFFFFF"
                    border.width: 1
                    border.color: pathField.activeFocus ? "#80FFB45E" : "#22FFFFFF"
                    TextInput {
                        id: pathField
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        verticalAlignment: TextInput.AlignVCenter
                        text: root.currentPath
                        color: Theme.textPrimary
                        selectionColor: Theme.accentDeep
                        font.family: Theme.fontFamily
                        font.pixelSize: 12
                        clip: true
                        selectByMouse: true
                        onAccepted: {
                            root.navigate(text);
                            root.forceActiveFocus();
                        }
                        onActiveFocusChanged: if (!activeFocus) text = root.currentPath
                    }
                }
            }

            // --- sort + type filter ---------------------------------------
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                component Chip: Rectangle {
                    property string text: ""
                    property bool on: false
                    signal clicked()
                    Layout.preferredHeight: 26
                    Layout.preferredWidth: chipText.implicitWidth + 20
                    radius: 9
                    color: on ? "#2BFFB45E" : (chipMouse.containsMouse ? "#1FFFFFFF" : "#0FFFFFFF")
                    Text { id: chipText; anchors.centerIn: parent; text: parent.text; textFormat: Text.PlainText; color: parent.on ? Theme.accentSoft : Theme.textSecondary; font.family: Theme.fontFamily; font.pixelSize: 11 }
                    MouseArea { id: chipMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: parent.clicked() }
                }
                Repeater {
                    model: [["name", "Имя"], ["size", "Размер"], ["date", "Дата"]]
                    Chip {
                        required property var modelData
                        visible: !(root.folderMode && modelData[0] === "size")
                        on: root.sortKey === modelData[0]
                        text: Theme.tr(modelData[1]) + (on ? (root.descending ? " ↓" : " ↑") : "")
                        onClicked: {
                            root.descending = on ? !root.descending : false;
                            root.sortKey = modelData[0];
                            root.resort();
                        }
                    }
                }
                Item { Layout.fillWidth: true }
                Repeater {
                    model: root.filters.length > 1 ? root.filters : []
                    Chip {
                        required property var modelData
                        required property int index
                        text: Theme.tr(modelData.label)
                        on: root.filterIndex === index
                        onClicked: { root.filterIndex = index; root.previewUrl = ""; root.previewName = ""; root.navigate(root.currentPath); }
                    }
                }
            }

            // --- body ------------------------------------------------------
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 12

                // places
                Rectangle {
                    Layout.preferredWidth: 156
                    Layout.fillHeight: true
                    radius: 14
                    color: "#0FFFFFFF"
                    ListView {
                        anchors.fill: parent
                        anchors.margins: 6
                        clip: true
                        spacing: 2
                        model: root.places
                        boundsBehavior: Flickable.StopAtBounds
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 32
                            radius: 9
                            readonly property bool here: root.currentPath.toLowerCase() === modelData.path.toLowerCase()
                            color: here ? "#2BFFB45E" : (placeMouse.containsMouse ? "#18FFFFFF" : "transparent")
                            Behavior on color { ColorAnimation { duration: Theme.animations ? 110 : 0 } }
                            Row {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                spacing: 8
                                IconGlyph {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 15
                                    height: 15
                                    name: modelData.icon === "image" || modelData.icon === "download" ? modelData.icon : "folder"
                                    color: here ? Theme.accent : Theme.textSecondary
                                    lineWidth: 1.6
                                    hovered: placeMouse.containsMouse
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - 36
                                    text: root.placeName(modelData.name)
                                    color: here ? Theme.accentSoft : Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                }
                            }
                            MouseArea {
                                id: placeMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.navigate(modelData.path)
                            }
                        }
                    }
                }

                // listing
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 14
                    color: "#0FFFFFFF"
                    clip: true

                    ListView {
                        id: list
                        anchors.fill: parent
                        anchors.margins: 6
                        clip: true
                        spacing: 2
                        model: root.entries
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        delegate: Rectangle {
                            id: row
                            width: ListView.view.width - 10
                            height: 46
                            radius: 10
                            readonly property bool isSel: !modelData.dir && root.selected[modelData.path] === true
                            color: isSel ? "#33FFB45E" : (rowMouse.containsMouse ? "#18FFFFFF" : "transparent")
                            Behavior on color { ColorAnimation { duration: Theme.animations ? 110 : 0 } }

                            Item {
                                id: thumb
                                x: 8
                                anchors.verticalCenter: parent.verticalCenter
                                width: 34
                                height: 34
                                // Plain Image (no shader mask): also works with the software renderer.
                                Image {
                                    id: thumbImage
                                    anchors.fill: parent
                                    visible: modelData.image && status === Image.Ready
                                    source: modelData.image ? "image://uniThumb/" + encodeURIComponent(modelData.path) : ""
                                    sourceSize.width: 96
                                    sourceSize.height: 96
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    cache: false
                                }
                                IconGlyph {
                                    anchors.centerIn: parent
                                    width: 20
                                    height: 20
                                    visible: !(modelData.image && thumbImage.status === Image.Ready)
                                    name: modelData.dir ? "folder" : (modelData.image ? "image" : "copy")
                                    color: modelData.dir ? Theme.accent : Theme.textSecondary
                                    lineWidth: 1.6
                                    hovered: rowMouse.containsMouse
                                }
                            }
                            Text {
                                anchors.left: thumb.right
                                anchors.leftMargin: 12
                                anchors.right: sizeText.left
                                anchors.rightMargin: 8
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.name
                                color: row.isSel ? Theme.accentSoft : Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                elide: Text.ElideMiddle
                            }
                            Text {
                                id: sizeText
                                anchors.right: parent.right
                                anchors.rightMargin: 12
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.dir ? "" : root.formatSize(modelData.size)
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                            }
                            MouseArea {
                                id: rowMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (modelData.dir) root.navigate(modelData.path);
                                    else root.pickFile(modelData);
                                }
                                onDoubleClicked: {
                                    if (modelData.dir) return;
                                    if (root.mode === "image" || root.mode === "files") {
                                        var one = {};
                                        one[modelData.path] = true;
                                        root.selected = one;
                                        root.selectedCount = 1;
                                        root.confirm();
                                    }
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        width: parent.width - 40
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        visible: root.errorText.length > 0 || (root.entries.length === 0)
                        text: root.errorText.length > 0 ? root.errorText
                              : (root.folderMode ? Theme.tr("Вложенных папок нет") : Theme.tr("Здесь нет подходящих файлов"))
                        color: root.errorText.length > 0 ? Theme.danger : Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                    }
                }

                // preview (pictures)
                Rectangle {
                    visible: root.imagesOnly
                    Layout.preferredWidth: 200
                    Layout.fillHeight: true
                    radius: 14
                    color: "#0FFFFFFF"
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 8
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Image {
                                id: bigPreview
                                anchors.fill: parent
                                source: root.previewUrl
                                fillMode: Image.PreserveAspectFit
                                sourceSize.width: 400
                                sourceSize.height: 400
                                asynchronous: true
                                cache: false
                            }
                            Text {
                                anchors.centerIn: parent
                                visible: root.previewUrl.length === 0
                                text: Theme.tr("Выберите картинку\nдля предпросмотра")
                                horizontalAlignment: Text.AlignHCenter
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: root.previewName
                            visible: root.previewName.length > 0
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                }
            }

            // --- save: name + format ---------------------------------------
            RowLayout {
                visible: root.saveMode
                Layout.fillWidth: true
                spacing: 8
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    radius: 10
                    color: "#14FFFFFF"
                    border.width: 1
                    border.color: nameField.activeFocus ? "#80FFB45E" : "#22FFFFFF"
                    TextInput {
                        id: nameField
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        verticalAlignment: TextInput.AlignVCenter
                        text: root.fileName
                        color: Theme.textPrimary
                        selectionColor: Theme.accentDeep
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        clip: true
                        selectByMouse: true
                        onTextEdited: {
                            root.fileName = text;
                            root.overwriteArmed = false;
                        }
                        onAccepted: root.confirm()
                    }
                }
                Repeater {
                    model: root.formats
                    delegate: Rectangle {
                        readonly property bool on: root.formatIndex === index
                        Layout.preferredHeight: 36
                        Layout.preferredWidth: fmtText.implicitWidth + 24
                        radius: 10
                        color: on ? "#33FFB45E" : (fmtMouse.containsMouse ? "#22FFFFFF" : "#14FFFFFF")
                        border.width: 1
                        border.color: on ? "#80FFB45E" : "#22FFFFFF"
                        Behavior on color { ColorAnimation { duration: Theme.animations ? 110 : 0 } }
                        Text {
                            id: fmtText
                            anchors.centerIn: parent
                            text: Theme.tr(modelData.label)
                            color: on ? Theme.accentSoft : Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: 12
                        }
                        MouseArea {
                            id: fmtMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.formatIndex = index;
                                root.applyExtension();
                                nameField.text = root.fileName;
                            }
                        }
                    }
                }
            }

            // --- status + buttons ------------------------------------------
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    text: root.writeError.length > 0 ? root.writeError
                          : root.overwriteArmed ? Theme.tr("Файл уже существует. Нажмите ещё раз, чтобы заменить.")
                          : root.truncated ? Theme.tr("Показаны первые элементы папки")
                          : (root.mode === "files" && root.selectedCount > 0) ? Theme.tr("Выбрано файлов: ") + root.selectedCount
                          : ""
                    color: root.writeError.length > 0 ? Theme.danger
                           : root.overwriteArmed ? Theme.accent : Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 12
                }
                Rectangle {
                    Layout.preferredWidth: 96
                    Layout.preferredHeight: 38
                    radius: 12
                    color: cancelMouse.containsMouse ? "#22FFFFFF" : "#14FFFFFF"
                    Behavior on color { ColorAnimation { duration: Theme.animations ? 110 : 0 } }
                    Text {
                        anchors.centerIn: parent
                        text: Theme.tr("Отмена")
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                    }
                    MouseArea {
                        id: cancelMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.close("cancel_button")
                    }
                }
                Rectangle {
                    Layout.preferredWidth: Math.max(140, okText.implicitWidth + 36)
                    Layout.preferredHeight: 38
                    radius: 12
                    opacity: root.canConfirm ? 1.0 : 0.4
                    color: okMouse.containsMouse && root.canConfirm ? Theme.accentSoft : Theme.accent
                    Behavior on color { ColorAnimation { duration: Theme.animations ? 110 : 0 } }
                    Text {
                        id: okText
                        anchors.centerIn: parent
                        text: root.overwriteArmed ? Theme.tr("Заменить") : root.confirmText
                        color: "#1A1208"
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                    MouseArea {
                        id: okMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: root.canConfirm
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.confirm()
                    }
                }
            }
        }
    }
}
