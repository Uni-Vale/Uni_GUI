import QtQuick
import QtQuick.Layouts
import "."

// Боковая панель: свои настройки приложения + вид окна.
Rectangle {
    id: root
    readonly property bool isOverlay: true
    readonly property var view: uni.view
    readonly property bool eco: view.ui_style === "eco"
    readonly property bool aerogel: view.ui_style === "aerogel"

    width: 360
    radius: 20
    color: Qt.rgba(0.035, 0.047, 0.069, 0.96)
    border.width: 1
    border.color: "#2EFFFFFF"

    component Caption: Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: 10
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 1.4
    }
    component ToggleRow: RowLayout {
        id: row
        property string text: ""
        property string hint: ""
        property bool checked: false
        signal toggled()
        Layout.fillWidth: true
        spacing: 10
        Text {
            Layout.fillWidth: true
            text: row.text
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: 12
            elide: Text.ElideRight
        }
        PillSwitch { checked: row.checked; toolTip: row.hint; hintBelow: false; onToggled: row.toggled() }
    }
    component PushButton: Rectangle {
        id: push
        property string text: ""
        property bool selected: false
        signal clicked()
        Layout.fillWidth: true
        Layout.preferredHeight: 30
        radius: 9
        color: selected ? "#2BFFB45E" : (area.containsMouse ? "#1FFFFFFF" : "#0FFFFFFF")
        border.width: 1
        border.color: selected ? "#80FFB45E" : "#14FFFFFF"
        Text {
            anchors.centerIn: parent
            text: push.text
            color: push.selected ? Theme.accent : Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: 12
        }
        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: push.clicked() }
    }

    Flickable {
        anchors.fill: parent
        anchors.margins: 16
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 10

            // приложение может нарисовать эти разделы само: set_settings_content(replace=True)
            ColumnLayout {
            visible: !uni.info.settingsReplace
            Layout.fillWidth: true
            spacing: 10

            Repeater {
                model: uni.info.settingsReplace ? [] : uni.settingsItems
                Loader {
                    id: entry
                    required property var modelData
                    Layout.fillWidth: true
                    sourceComponent: ({ "section": sectionRow, "switch": switchRow,
                                        "slider": sliderRow, "button": buttonRow })[modelData.kind]
                    Component { id: sectionRow; Caption { text: Theme.tr(entry.modelData.text) } }
                    Component {
                        id: switchRow
                        ToggleRow {
                            text: Theme.tr(entry.modelData.text)
                            hint: Theme.tr(entry.modelData.hint)
                            checked: entry.modelData.value
                            onToggled: entry.modelData.commit(!entry.modelData.value)
                        }
                    }
                    Component {
                        id: sliderRow
                        ParamSlider {
                            label: Theme.tr(entry.modelData.text)
                            toolTip: Theme.tr(entry.modelData.hint)
                            from: entry.modelData.minimum
                            to: entry.modelData.maximum
                            stepSize: entry.modelData.step
                            decimals: entry.modelData.decimals
                            backendValue: entry.modelData.value
                            onCommitted: function (v) { entry.modelData.commit(v) }
                        }
                    }
                    Component { id: buttonRow; PushButton { text: Theme.tr(entry.modelData.text); onClicked: entry.modelData.commit(true) } }
                }
            }

            Caption { text: Theme.tr("Вид окна") }
            RowLayout {
                Layout.fillWidth: true
                Repeater {
                    model: [["standard", "Standard"], ["aerogel", "Aerogel"], ["eco", "Eco"]]
                    PushButton {
                        required property var modelData
                        text: modelData[1]
                        selected: root.view.ui_style === modelData[0]
                        onClicked: if (!selected) Theme.crossfade(() => uni.setView("ui_style", modelData[0]), true)
                    }
                }
            }
            ToggleRow { visible: !root.eco && !root.aerogel; text: Theme.tr("Прозрачность"); hint: Theme.hint("glass"); checked: root.view.glass; onToggled: uni.setView("glass", !root.view.glass) }
            ParamSlider {
                Layout.fillWidth: true
                visible: !root.eco && (root.aerogel || root.view.glass)
                label: Theme.tr("Плотность стекла")
                toolTip: Theme.hint("glass_opacity")
                from: 0.35; to: 0.95
                displayScale: 100; suffix: "%"
                backendValue: root.view.glass_opacity
                onMoved: function (v) { uni.setView("glass_opacity", v) }
            }
            ToggleRow { visible: !root.eco && !root.aerogel; text: Theme.tr("Размытие фона"); hint: Theme.hint("blur"); checked: root.view.blur; onToggled: uni.setView("blur", !root.view.blur) }
            ToggleRow { visible: !root.eco; text: Theme.tr("Скруглённые углы"); hint: Theme.hint("rounded"); checked: root.view.rounded; onToggled: uni.setView("rounded", !root.view.rounded) }
            ToggleRow { visible: !root.eco; text: Theme.tr("Анимации"); hint: Theme.hint("animations"); checked: root.view.animations; onToggled: uni.setView("animations", !root.view.animations) }
            ToggleRow { visible: !root.eco && root.view.animations; text: Theme.tr("Анимация закрытия"); hint: Theme.hint("close_animation"); checked: root.view.close_animation; onToggled: uni.setView("close_animation", !root.view.close_animation) }

            Repeater {
                model: root.aerogel ? uniAero : []
                ParamSlider {
                    required property var modelData
                    Layout.fillWidth: true
                    label: Theme.tr(modelData.text)
                    toolTip: Theme.hint(modelData.hint)
                    displayScale: 100; suffix: "%"
                    backendValue: root.view[modelData.hint]
                    onMoved: function (v) { modelData.commit(v) }
                }
            }

            }

            // свой блок настроек приложения (UniApp.set_settings_content)
            Loader {
                Layout.fillWidth: true
                visible: source.toString().length > 0
                source: uni.ui.settings
            }
        }
    }
}
