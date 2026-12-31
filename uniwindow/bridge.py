"""Объекты, через которые QML-оболочка общается с Python."""
from __future__ import annotations

import logging
from typing import Any, Callable

from PySide6.QtCore import Property, QObject, QSize, Qt, Signal, Slot

log = logging.getLogger(__name__)


def safe_call(callback: Callable | None, *args: Any) -> None:
    """Ошибка в пользовательском обработчике не должна ломать окно."""
    if callback is None:
        return
    try:
        callback(*args)
    except Exception:
        log.exception("Callback failed: %r", callback)


class Action(QObject):
    """Кнопка верхней или нижней панели. Свойства можно менять во время работы."""

    changed = Signal()

    def __init__(self, icon: str, tooltip: str, callback: Callable | None) -> None:
        super().__init__()
        self._icon, self._tooltip, self._callback = icon, tooltip, callback
        self._enabled, self._active = True, False

    def _set(self, attr: str, value: Any) -> None:
        if getattr(self, attr) != value:
            setattr(self, attr, value)
            self.changed.emit()

    icon = Property(str, lambda s: s._icon, lambda s, v: s._set("_icon", v), notify=changed)
    tooltip = Property(str, lambda s: s._tooltip, lambda s, v: s._set("_tooltip", v), notify=changed)
    enabled = Property(bool, lambda s: s._enabled, lambda s, v: s._set("_enabled", v), notify=changed)
    active = Property(bool, lambda s: s._active, lambda s, v: s._set("_active", v), notify=changed)

    @Slot()
    def trigger(self) -> None:
        safe_call(self._callback)


class Item(QObject):
    """Строка панели настроек: section / switch / slider / button."""

    changed = Signal()

    def __init__(self, kind: str, text: str, value: Any = False, *, hint: str = "",
                 minimum: float = 0.0, maximum: float = 1.0, step: float = 0.01,
                 decimals: int = 2, on_change: Callable | None = None) -> None:
        super().__init__()
        self._kind, self._text, self._hint, self._value = kind, text, hint, value
        self._min, self._max, self._step, self._decimals = minimum, maximum, step, decimals
        self._on_change = on_change

    kind = Property(str, lambda s: s._kind, constant=True)
    text = Property(str, lambda s: s._text, constant=True)
    hint = Property(str, lambda s: s._hint, constant=True)
    minimum = Property(float, lambda s: s._min, constant=True)
    maximum = Property(float, lambda s: s._max, constant=True)
    step = Property(float, lambda s: s._step, constant=True)
    decimals = Property(int, lambda s: s._decimals, constant=True)
    value = Property("QVariant", lambda s: s._value, notify=changed)

    def set_value(self, value: Any) -> None:
        if value != self._value:
            self._value = value
            self.changed.emit()

    @Slot("QVariant")
    def commit(self, value: Any) -> None:
        """Значение изменил пользователь."""
        if self._kind == "button":
            safe_call(self._on_change)
            return
        if value != self._value:
            self.set_value(value)
            safe_call(self._on_change, value)


class Bridge(QObject):
    viewChanged = Signal()
    itemsChanged = Signal()
    stateChanged = Signal()
    toast = Signal(str, bool)
    confirmRequested = Signal(str, str, str, bool)
    pageChanged = Signal()
    featuresChanged = Signal()
    motionChanged = Signal()
    hideRequested = Signal()
    showRequested = Signal()
    pickRequested = Signal("QVariantMap")
    pickCancel = Signal(str)
    dialogRequested = Signal()
    stringsChanged = Signal()
    overlayChanged = Signal()
    settingsOpenChanged = Signal()
    settingsRequested = Signal(bool)
    escaped = Signal()

    def __init__(self, info: dict[str, str], view: dict[str, Any]) -> None:
        super().__init__()
        self._info = info
        self.view_values = view
        self.top: list[Action] = []
        self.left: list[Action] = []
        self.center: list[Action] = []
        self.right: list[Action] = []
        self.items: list[Item] = []
        self.state: dict[str, str] = {"header": "", "status": "", "cover": "", "content": "",
                                      "hintIcon": "image", "hintTitle": "", "hintText": "",
                                      "bleed": "", "settings": ""}
        self.string_table: dict[str, str] = {}
        self.overlay_blocked = False
        self.overlay_modal = False
        self.settings_open = False
        self.shortcut_callbacks: list[tuple[str, Callable]] = []
        self.drop_callback: Callable | None = None
        self.confirm_callback: Callable | None = None
        self.on_view_changed: Callable[[str, Any], None] | None = None
        self.window: Any = None
        self.page_node: Any = None
        self.widget_animations = True
        self.hide_to_tray: Callable[[], bool] | None = None
        self.feature_set: Any = None
        self.picker: Any = None               # открытый PickRequest
        self.picker_done: Callable | None = None
        self.close_guard: Callable | None = None
        self.force_close = False
        self.dialog_node: Any = None
        self.dialog_info: dict[str, Any] = {}
        self.dialog_callback: Callable | None = None
        self._was_maximized = False

    info = Property("QVariantMap", lambda s: s._info, constant=True)
    strings = Property("QVariantMap", lambda s: dict(s.string_table), notify=stringsChanged)
    overlayBlocked = Property(bool, lambda s: s.overlay_blocked, notify=overlayChanged)
    overlayModal = Property(bool, lambda s: s.overlay_modal, notify=overlayChanged)
    settingsOpen = Property(bool, lambda s: s.settings_open, notify=settingsOpenChanged)
    view = Property("QVariantMap", lambda s: dict(s.view_values), notify=viewChanged)
    ui = Property("QVariantMap", lambda s: dict(s.state), notify=stateChanged)
    topActions = Property("QVariantList", lambda s: list(s.top), notify=itemsChanged)
    leftActions = Property("QVariantList", lambda s: list(s.left), notify=itemsChanged)
    centerActions = Property("QVariantList", lambda s: list(s.center), notify=itemsChanged)
    rightActions = Property("QVariantList", lambda s: list(s.right), notify=itemsChanged)
    settingsItems = Property("QVariantList", lambda s: list(s.items), notify=itemsChanged)
    shortcuts = Property("QVariantList", lambda s: [k for k, _ in s.shortcut_callbacks], notify=itemsChanged)
    acceptsDrop = Property(bool, lambda s: s.drop_callback is not None, notify=itemsChanged)

    widgetAnimations = Property(bool, lambda s: s.widget_animations, notify=motionChanged)
    page = Property(QObject, lambda s: s.page_node, notify=pageChanged)
    dialogNode = Property(QObject, lambda s: s.dialog_node, notify=dialogRequested)
    dialogInfo = Property("QVariantMap", lambda s: dict(s.dialog_info), notify=dialogRequested)

    @Slot()
    def dialogAccepted(self) -> None:
        callback, self.dialog_callback = self.dialog_callback, None
        safe_call(callback)

    features = Property("QVariantMap", lambda s: s.feature_set.as_dict(), notify=featuresChanged)

    @Slot(result=bool)
    def closeAllowed(self) -> bool:
        if self.force_close:
            return True
        if not self.feature_set.closable:
            return False
        if self.hide_to_tray is not None and self.hide_to_tray():
            return False
        if self.close_guard is None:
            return True
        try:
            return self.close_guard() is not False
        except Exception:
            log.exception("on_close failed")
            return True

    @Slot(int, "QVariantList", str)
    def pickAccepted(self, ident: int, paths: list, label: str) -> None:
        if self.picker is not None and self.picker.ident == ident:
            self.picker_done([str(p) for p in paths], "accepted", label)

    @Slot(int, str)
    def pickCancelled(self, ident: int, reason: str) -> None:
        if self.picker is not None and self.picker.ident == ident:
            self.picker_done([], reason, "")

    def set_info(self, key: str, value: Any) -> None:
        """Постоянные свойства оболочки; задаются до загрузки QML."""
        self._info = {**self._info, key: value}

    def set_state(self, **values: str) -> None:
        self.state.update(values)
        self.stateChanged.emit()

    # -- своя страница и слой приложения ---------------------------------------
    @Slot(bool, bool)
    def overlayState(self, blocked: bool, modal: bool) -> None:
        """blocked - открыта своя панель, modal - свой диалог (клавиши и drop молчат)."""
        if (blocked or modal, modal) != (self.overlay_blocked, self.overlay_modal):
            self.overlay_blocked, self.overlay_modal = blocked or modal, modal
            self.overlayChanged.emit()

    @Slot(bool)
    def settingsStateChanged(self, open_: bool) -> None:
        if open_ != self.settings_open:
            self.settings_open = open_
            self.settingsOpenChanged.emit()

    @Slot(bool)
    def openSettings(self, open_: bool) -> None:
        self.settingsRequested.emit(open_)

    @Slot()
    def escape(self) -> None:
        self.escaped.emit()

    @Slot(str)
    def setHeader(self, text: str) -> None:
        if text != self.state["header"]:
            self.set_state(header=text)

    @Slot(str)
    def setCover(self, url: str) -> None:
        """Картинка фона по URL (file:, data:, image:)."""
        if url != self.state["cover"]:
            self.set_state(cover=url)

    @Slot(str)
    def setStatus(self, color: str) -> None:
        if color != self.state["status"]:
            self.set_state(status=color)

    @Slot(str, "QVariant")
    def setView(self, key: str, value: Any) -> None:
        if key in self.view_values and self.view_values[key] != value:
            self.view_values[key] = value
            self.viewChanged.emit()
            if self.on_view_changed:
                self.on_view_changed(key, value)

    @Slot(int)
    def triggerShortcut(self, index: int) -> None:
        if 0 <= index < len(self.shortcut_callbacks):
            safe_call(self.shortcut_callbacks[index][1])

    @Slot("QVariantList")
    def drop(self, urls: list) -> None:
        paths = [u.toLocalFile() for u in urls if u.isLocalFile()]
        if paths:
            safe_call(self.drop_callback, paths)

    @Slot()
    def confirmAccepted(self) -> None:
        callback, self.confirm_callback = self.confirm_callback, None
        safe_call(callback)

    # -- окно ----------------------------------------------------------------
    @Slot()
    def closeWindow(self) -> None:
        if self.window is not None:
            self.window.close()

    @Slot()
    def minimizeWindow(self) -> None:
        if self.window is not None and self.feature_set.minimizable:
            from . import effects

            effects.ensure_frame_style()
            self.window.showMinimized()

    @Slot()
    def toggleMaximize(self) -> None:
        if self.window is None:
            return
        if self.window.windowStates() & (Qt.WindowState.WindowMaximized | Qt.WindowState.WindowFullScreen):
            self.window.showNormal()
        elif self.feature_set.can_maximize:
            self.window.showMaximized()

    @Slot()
    def toggleFullScreen(self) -> None:
        if self.window is None:
            return
        if self.window.windowStates() & Qt.WindowState.WindowFullScreen:
            self.window.showMaximized() if self._was_maximized else self.window.showNormal()
        elif self.feature_set.fullscreen:
            self._was_maximized = bool(self.window.windowStates() & Qt.WindowState.WindowMaximized)
            self.window.setMaximumSize(QSize(16777215, 16777215))   # снять фиксацию оси
            self.window.showFullScreen()

    @Slot()
    def startMove(self) -> None:
        if self.window is not None and self.feature_set.movable:
            self.window.startSystemMove()

    @Slot(int)
    def startResize(self, edges: int) -> None:
        allowed = 0
        if self.feature_set.resizable_width:
            allowed |= (Qt.Edge.LeftEdge | Qt.Edge.RightEdge).value
        if self.feature_set.resizable_height:
            allowed |= (Qt.Edge.TopEdge | Qt.Edge.BottomEdge).value
        if self.window is not None and edges & allowed:
            self.window.startSystemResize(Qt.Edge(edges & allowed))
