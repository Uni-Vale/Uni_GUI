"""Значок в трее и меню в стиле UNI. Окно для этого не нужно.

    tray = Tray("Мой инструмент", icon="play")
    tray.menu.action("Сделать", do_something, icon="check")
    tray.menu.action("Выход", tray.quit, icon="power")
    tray.run()

Вместе с окном: tray = app.tray(...), см. TRAY.md.
"""
from __future__ import annotations

import logging
import os
import signal
import sys
from typing import Any, Callable, Iterable

from PySide6.QtCore import QEvent, QObject, QRectF, QSize, Qt, QTimer, Signal
from PySide6.QtGui import QAction, QColor, QCursor, QGuiApplication, QIcon, QPainter, QPainterPath, QPen, QPixmap
from PySide6.QtWidgets import (QApplication, QHBoxLayout, QLabel, QMenu, QProgressBar, QSlider, QSystemTrayIcon,
                               QToolButton, QVBoxLayout, QWidget, QWidgetAction)

from . import glyphs
from .bridge import safe_call

log = logging.getLogger(__name__)

_STYLE = """
QMenu { background: #181D27; border: 1px solid #2E3647; border-radius: 12px; padding: 6px; }
QMenu::item { color: #F4F7FC; padding: 7px 26px 7px 12px; border-radius: 8px; margin: 1px 2px; }
QMenu::icon { padding-left: 8px; }
QMenu::item:selected { background: #2A3345; }
QMenu::item:disabled { color: #6E7A8E; background: transparent; }
QMenu::separator { height: 1px; background: #2A3242; margin: 5px 8px; }
QMenu QLabel { background: transparent; color: #F4F7FC; }
QMenu QLabel#muted { color: #8A95A8; font-size: 10px; }
QMenu QLabel#header { color: #6E7A8E; font-size: 10px; font-weight: 600; padding: 4px 12px 2px 12px; }
QMenu QLabel#title { font-size: 14px; font-weight: 600; }
QMenu QLabel#subtitle { color: #A9B3C4; font-size: 12px; }
QMenu QToolButton { background: #242B3A; border: none; border-radius: 10px; }
QMenu QToolButton:hover { background: #323C50; }
QMenu QToolButton:pressed { background: #3B4760; }
QMenu QToolButton:disabled { background: #1D2330; }
QMenu QProgressBar { background: #2B3445; border: none; border-radius: 3px; max-height: 6px; min-height: 6px; }
QMenu QProgressBar::chunk { background: #FFB45E; border-radius: 3px; }
QMenu QSlider::groove:horizontal { height: 4px; background: #2B3445; border-radius: 2px; }
QMenu QSlider::sub-page:horizontal { background: #FFB45E; border-radius: 2px; }
QMenu QSlider::handle:horizontal { width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; background: #FFD39A; }
"""


def ensure_app() -> QApplication:
    """QApplication процесса: существующий или новый."""
    app = QGuiApplication.instance()
    if app is None:
        return QApplication(sys.argv[:1])
    if not isinstance(app, QApplication):
        raise RuntimeError("для трея нужен QApplication, а уже создан " + type(app).__name__)
    return app


def _new_menu(parent: QWidget | None = None) -> QMenu:
    menu = QMenu(parent)
    menu.setStyleSheet(_STYLE)
    if sys.platform == "win32":     # без этого у скруглённого меню чёрные углы и чужая тень
        menu.setWindowFlags(menu.windowFlags() | Qt.WindowType.FramelessWindowHint
                            | Qt.WindowType.NoDropShadowWindowHint)
        menu.setAttribute(Qt.WidgetAttribute.WA_TranslucentBackground, True)
    return menu


# ------------------------------------------------------------------ пункты меню
class MenuItem:
    """Пункт меню. Свойства меняются на лету: item.text = "...", item.enabled = False."""

    def __init__(self, menu: "Menu", actions: list[QAction]) -> None:
        self._menu, self._actions = menu, actions
        self._visible = True

    @property
    def text(self) -> str:
        return self._actions[0].text()

    @text.setter
    def text(self, value: str) -> None:
        self._actions[0].setText(value)

    @property
    def enabled(self) -> bool:
        return self._actions[0].isEnabled()

    @enabled.setter
    def enabled(self, value: bool) -> None:
        for action in self._actions:
            action.setEnabled(bool(value))

    @property
    def visible(self) -> bool:
        return self._visible

    @visible.setter
    def visible(self, value: bool) -> None:
        self._visible = bool(value)
        for action in self._actions:
            action.setVisible(self._visible)

    def remove(self) -> None:
        self._menu._drop(self)


class Action(MenuItem):
    def __init__(self, menu: "Menu", action: QAction, callback: Callable | None, icon: Any) -> None:
        super().__init__(menu, [action])
        self.callback = callback
        self.icon = icon
        action.triggered.connect(self.trigger)

    @property
    def icon(self) -> Any:
        return self._icon

    @icon.setter
    def icon(self, value: Any) -> None:
        self._icon = value
        self._actions[0].setIcon(glyphs.resolve_icon(value))

    def trigger(self, *_: Any) -> None:
        if self.enabled:
            safe_call(self.callback)


class Toggle(Action):
    """Пункт с галочкой; меню после щелчка остаётся открытым."""

    def __init__(self, menu: "Menu", action: QAction, value: bool, on_change: Callable | None) -> None:
        self._value, self.on_change = bool(value), on_change
        super().__init__(menu, action, None, "")
        self._paint()

    def _paint(self) -> None:
        pixmap = glyphs.glyph("check", glyphs.ACCENT) if self._value else QPixmap(64, 64)
        if not self._value:
            pixmap.fill(Qt.GlobalColor.transparent)
        self._actions[0].setIcon(QIcon(pixmap))

    @property
    def value(self) -> bool:
        return self._value

    @value.setter
    def value(self, value: bool) -> None:
        self._value = bool(value)
        self._paint()

    def trigger(self, *_: Any) -> None:
        if self.enabled:
            self.value = not self._value
            safe_call(self.on_change, self._value)


class Radio(MenuItem):
    """Группа из одного выбранного варианта; value - его номер."""

    def __init__(self, menu: "Menu", actions: list[QAction], value: int, on_change: Callable | None) -> None:
        super().__init__(menu, actions)
        self.on_change = on_change
        self.value = value
        for i, action in enumerate(actions):
            action.triggered.connect(lambda *_, i=i: self._choose(i))

    @property
    def value(self) -> int:
        return self._value

    @value.setter
    def value(self, value: int) -> None:
        self._value = value
        empty = QPixmap(64, 64)
        empty.fill(Qt.GlobalColor.transparent)
        for i, action in enumerate(self._actions):
            action.setIcon(QIcon(glyphs.glyph("dot", glyphs.ACCENT) if i == value else empty))

    def _choose(self, index: int) -> None:
        if index != self._value:
            self.value = index
            safe_call(self.on_change, index)


class Submenu(MenuItem):
    def __init__(self, menu: "Menu", child: "Menu") -> None:
        super().__init__(menu, [child.qmenu.menuAction()])
        self.menu = child

    def __getattr__(self, name: str) -> Any:      # submenu.action(...) и т.п.
        return getattr(self.__dict__["menu"], name)


class Header(MenuItem):
    def __init__(self, menu: "Menu", action: QWidgetAction, label: QLabel) -> None:
        super().__init__(menu, [action])
        self._label = label

    @property
    def text(self) -> str:
        return self._label.text()

    @text.setter
    def text(self, value: str) -> None:
        self._label.setText(value)


class Slider(MenuItem):
    def __init__(self, menu: "Menu", action: QWidgetAction, text: str, value: float, minimum: float,
                 maximum: float, step: float, decimals: int, suffix: str, on_change: Callable | None) -> None:
        super().__init__(menu, [action])
        self.minimum, self.step, self.decimals, self.suffix = minimum, step, decimals, suffix
        self.on_change = on_change
        body = QWidget()
        body.setMinimumWidth(230)
        layout = QVBoxLayout(body)
        layout.setContentsMargins(14, 4, 14, 6)
        head = QHBoxLayout()
        self._label, self._number = QLabel(text), QLabel()
        self._number.setObjectName("muted")
        head.addWidget(self._label)
        head.addStretch(1)
        head.addWidget(self._number)
        layout.addLayout(head)
        self._bar = QSlider(Qt.Orientation.Horizontal)
        self._bar.setRange(0, max(1, round((maximum - minimum) / step)))
        layout.addWidget(self._bar)
        action.setDefaultWidget(body)
        self.value = value
        self._bar.valueChanged.connect(self._moved)

    def _show(self) -> None:
        self._number.setText(f"{self.value:.{self.decimals}f}{self.suffix}")

    @property
    def text(self) -> str:
        return self._label.text()

    @text.setter
    def text(self, value: str) -> None:
        self._label.setText(value)

    @property
    def value(self) -> float:
        return self.minimum + self._bar.value() * self.step

    @value.setter
    def value(self, value: float) -> None:
        self._bar.blockSignals(True)
        self._bar.setValue(round((value - self.minimum) / self.step))
        self._bar.blockSignals(False)
        self._show()

    def _moved(self, _: int) -> None:
        self._show()
        safe_call(self.on_change, self.value)


class Progress(MenuItem):
    """value 0..1; None - неизвестная длительность."""

    def __init__(self, menu: "Menu", action: QWidgetAction, text: str, value: float | None) -> None:
        super().__init__(menu, [action])
        body = QWidget()
        body.setMinimumWidth(230)
        layout = QVBoxLayout(body)
        layout.setContentsMargins(14, 4, 14, 8)
        self._label = QLabel(text)
        self._label.setVisible(bool(text))
        self._bar = QProgressBar()
        self._bar.setTextVisible(False)
        layout.addWidget(self._label)
        layout.addWidget(self._bar)
        action.setDefaultWidget(body)
        self.value = value

    @property
    def text(self) -> str:
        return self._label.text()

    @text.setter
    def text(self, value: str) -> None:
        self._label.setText(value)
        self._label.setVisible(bool(value))

    @property
    def value(self) -> float | None:
        return None if self._bar.maximum() == 0 else self._bar.value() / 1000

    @value.setter
    def value(self, value: float | None) -> None:
        self._bar.setRange(0, 0 if value is None else 1000)
        if value is not None:
            self._bar.setValue(round(max(0.0, min(1.0, value)) * 1000))


class _Buttons(QWidget):
    """Ряд кнопок-значков: (значок, обработчик[, подсказка])."""

    def __init__(self, specs: Iterable[tuple]) -> None:
        super().__init__()
        self.buttons: list[QToolButton] = []
        layout = QHBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(10)
        layout.addStretch(1)
        for icon, callback, *rest in specs:
            button = QToolButton()
            button.setIcon(glyphs.resolve_icon(icon))
            button.setIconSize(QSize(20, 20))
            button.setFixedSize(40, 32)
            button.setCursor(Qt.CursorShape.PointingHandCursor)
            button.setToolTip(rest[0] if rest else "")
            button.clicked.connect(lambda _=False, fn=callback: safe_call(fn))
            layout.addWidget(button)
            self.buttons.append(button)
        layout.addStretch(1)


class ButtonRow(MenuItem):
    def __init__(self, menu: "Menu", action: QWidgetAction, specs: Iterable[tuple]) -> None:
        super().__init__(menu, [action])
        row = _Buttons(specs)
        row.setContentsMargins(10, 4, 10, 4)
        action.setDefaultWidget(row)
        self.buttons = row.buttons

    def set_icon(self, index: int, icon: Any) -> None:
        self.buttons[index].setIcon(glyphs.resolve_icon(icon))


class Card(MenuItem):
    """Карточка: обложка, заголовок, подписи и кнопки (как медиа-карточка плеера).

    card.update(title=..., subtitle=..., caption=..., cover=...)
    cover: путь, bytes, data:-URL или QPixmap.
    """

    def __init__(self, menu: "Menu", action: QWidgetAction, title: str, subtitle: str, caption: str,
                 cover: Any, buttons: Iterable[tuple]) -> None:
        super().__init__(menu, [action])
        body = QWidget()
        body.setFixedWidth(272)
        root = QVBoxLayout(body)
        root.setContentsMargins(10, 8, 10, 6)
        root.setSpacing(8)
        head = QHBoxLayout()
        head.setSpacing(10)
        texts = QVBoxLayout()
        texts.setSpacing(2)
        self._labels = {}
        for name, object_name in (("caption", "muted"), ("title", "title"), ("subtitle", "subtitle")):
            label = self._labels[name] = QLabel()
            label.setObjectName(object_name)
            label.setTextFormat(Qt.TextFormat.PlainText)
            label.setWordWrap(True)
            texts.addWidget(label)
        texts.addStretch(1)
        head.addLayout(texts, 1)
        self._cover = QLabel()
        self._cover.setFixedSize(64, 64)
        head.addWidget(self._cover, 0, Qt.AlignmentFlag.AlignTop)
        root.addLayout(head)
        row = _Buttons(buttons)
        row.setVisible(bool(row.buttons))
        root.addWidget(row)
        self.buttons = row.buttons
        action.setDefaultWidget(body)
        self._cover_source: Any = object()
        self.update(title=title, subtitle=subtitle, caption=caption, cover=cover)

    def update(self, *, title: str | None = None, subtitle: str | None = None, caption: str | None = None,
               cover: Any = ...) -> None:
        for name, value in (("title", title), ("subtitle", subtitle), ("caption", caption)):
            if value is not None:
                self._labels[name].setText(value)
                self._labels[name].setVisible(bool(value))
        if cover is not ... and cover != self._cover_source:
            self._cover_source = cover
            self._paint(cover)

    def set_icon(self, index: int, icon: Any) -> None:
        self.buttons[index].setIcon(glyphs.resolve_icon(icon))

    @property
    def text(self) -> str:
        return self._labels["title"].text()

    @text.setter
    def text(self, value: str) -> None:
        self.update(title=value)

    def _paint(self, source: Any) -> None:
        pixmap = glyphs.load_pixmap(source)
        self._cover.setVisible(not pixmap.isNull())
        if pixmap.isNull():
            return
        ratio = max([screen.devicePixelRatio() for screen in QGuiApplication.screens()] + [1.0])
        px = round(64 * ratio)
        pixmap = pixmap.scaled(px, px, Qt.AspectRatioMode.KeepAspectRatioByExpanding,
                               Qt.TransformationMode.SmoothTransformation)
        out = QPixmap(px, px)
        out.fill(Qt.GlobalColor.transparent)
        painter = QPainter(out)
        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
        clip = QPainterPath()
        clip.addRoundedRect(QRectF(0, 0, px, px), 8 * ratio, 8 * ratio)
        painter.setClipPath(clip)
        painter.drawPixmap((px - pixmap.width()) // 2, (px - pixmap.height()) // 2, pixmap)
        painter.end()
        out.setDevicePixelRatio(ratio)
        self._cover.setPixmap(out)


class Custom(MenuItem):
    """Любой QWidget внутри меню."""

    def __init__(self, menu: "Menu", action: QWidgetAction, widget: QWidget) -> None:
        super().__init__(menu, [action])
        self.widget = widget
        action.setDefaultWidget(widget)


# ------------------------------------------------------------------------- меню
class Menu(QObject):
    """Меню. Все методы добавления принимают before=пункт (вставить перед ним)."""

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__()
        self.qmenu = _new_menu(parent)
        self.items: list[MenuItem] = []
        self._footer: MenuItem | None = None      # новые пункты встают перед ним
        self._keep_open: dict[QAction, MenuItem] = {}
        self.qmenu.installEventFilter(self)

    def eventFilter(self, watched: QObject, event: QEvent) -> bool:
        if event.type() == QEvent.Type.MouseButtonRelease:
            action = self.qmenu.actionAt(event.position().toPoint())
            if action in self._keep_open and action.isEnabled():
                action.trigger()
                return True                       # не даём меню закрыться
        return False

    def _insert(self, item: MenuItem, before: MenuItem | None) -> Any:
        before = before or self._footer
        anchor = before._actions[0] if before else None
        for action in item._actions:
            self.qmenu.insertAction(anchor, action) if anchor else self.qmenu.addAction(action)
        self.items.insert(self.items.index(before) if before else len(self.items), item)
        return item

    def _drop(self, item: MenuItem) -> None:
        if item not in self.items:
            return
        self.items.remove(item)
        if item is self._footer:
            self._footer = None
        for action in item._actions:
            self._keep_open.pop(action, None)
            self.qmenu.removeAction(action)
            if isinstance(item, Submenu):
                item.menu.qmenu.deleteLater()
            else:
                action.deleteLater()

    def clear(self) -> None:
        for item in list(self.items):
            if item is not self._footer:
                self._drop(item)

    def action(self, text: str, callback: Callable | None = None, *, icon: Any = "", enabled: bool = True,
               default: bool = False, shortcut: str = "", before: MenuItem | None = None) -> Action:
        """default - выделить жирным; shortcut - только подпись справа."""
        action = QAction(f"{text}\t{shortcut}" if shortcut else text, self.qmenu)
        action.setIconVisibleInMenu(True)
        item = Action(self, action, callback, icon)
        item.enabled = enabled
        self._insert(item, before)
        if default:
            self.qmenu.setDefaultAction(action)
        return item

    def toggle(self, text: str, value: bool = False, on_change: Callable[[bool], None] | None = None, *,
               before: MenuItem | None = None) -> Toggle:
        item = Toggle(self, QAction(text, self.qmenu), value, on_change)
        self._keep_open[item._actions[0]] = item
        return self._insert(item, before)

    def radio(self, options: list[str], value: int = 0, on_change: Callable[[int], None] | None = None, *,
              before: MenuItem | None = None) -> Radio:
        item = Radio(self, [QAction(text, self.qmenu) for text in options], value, on_change)
        for action in item._actions:
            self._keep_open[action] = item
        return self._insert(item, before)

    def submenu(self, text: str, *, icon: Any = "", before: MenuItem | None = None) -> Submenu:
        child = Menu(self.qmenu)
        child.qmenu.setTitle(text)
        child.qmenu.setIcon(glyphs.resolve_icon(icon))
        return self._insert(Submenu(self, child), before)

    def separator(self, *, before: MenuItem | None = None) -> MenuItem:
        action = QAction(self.qmenu)
        action.setSeparator(True)
        return self._insert(MenuItem(self, [action]), before)

    def header(self, text: str, *, before: MenuItem | None = None) -> Header:
        action, label = QWidgetAction(self.qmenu), QLabel(text)
        label.setObjectName("header")
        action.setDefaultWidget(label)
        action.setEnabled(False)
        return self._insert(Header(self, action, label), before)

    def slider(self, text: str, value: float = 0.0, minimum: float = 0.0, maximum: float = 1.0,
               on_change: Callable[[float], None] | None = None, *, step: float = 0.01, decimals: int = 2,
               suffix: str = "", before: MenuItem | None = None) -> Slider:
        return self._insert(Slider(self, QWidgetAction(self.qmenu), text, value, minimum, maximum, step,
                                   decimals, suffix, on_change), before)

    def progress(self, text: str = "", value: float | None = 0.0, *, before: MenuItem | None = None) -> Progress:
        return self._insert(Progress(self, QWidgetAction(self.qmenu), text, value), before)

    def buttons(self, specs: Iterable[tuple], *, before: MenuItem | None = None) -> ButtonRow:
        return self._insert(ButtonRow(self, QWidgetAction(self.qmenu), specs), before)

    def card(self, title: str = "", subtitle: str = "", *, caption: str = "", cover: Any = None,
             buttons: Iterable[tuple] = (), before: MenuItem | None = None) -> Card:
        return self._insert(Card(self, QWidgetAction(self.qmenu), title, subtitle, caption, cover, buttons),
                            before)

    def widget(self, widget: QWidget, *, before: MenuItem | None = None) -> Custom:
        return self._insert(Custom(self, QWidgetAction(self.qmenu), widget), before)


# ------------------------------------------------------------------------- трей
class _Poster(QObject):
    posted = Signal(object)


class Tray:
    """Значок в трее.

    icon: имя значка (glyphs.GLYPHS), путь, bytes, QPixmap, QIcon; "" - буква названия.
    on_click / on_double_click / on_middle_click: функция или "menu" (открыть меню).
    """

    def __init__(self, title: str, *, icon: Any = "", tooltip: str = "", app_id: str = "",
                 on_click: Any = None, on_double_click: Any = None, on_middle_click: Any = None,
                 visible: bool = True, single_instance: bool = False) -> None:
        self.app_id = app_id or "-".join(title.lower().split()) or "uniwindow"
        if os.name == "nt":
            import ctypes
            ctypes.WinDLL("shell32").SetCurrentProcessExplicitAppUserModelID(self.app_id)
        self.qt = ensure_app()
        self.title = title
        self.on_click, self.on_double_click, self.on_middle_click = on_click, on_double_click, on_middle_click
        self.on_open: Callable[[list[str]], None] | None = None     # аргументы второго запуска
        self._menu_callbacks: list[Callable] = []
        self._message_callback: Callable | None = None
        self._visible = visible
        self._badge: Any = None
        self._progress: float | None = None
        self._blink: QTimer | None = None
        self._frames: list[QIcon] = []
        self._instance = None
        self.already_running = False
        if single_instance:
            from .instance import SingleInstance
            from .settings import config_dir
            self._instance = SingleInstance(self.app_id + "-tray", config_dir(self.app_id))
            self.already_running = not self._instance.acquire()

        self._poster = _Poster()
        self._poster.posted.connect(lambda fn: fn(), Qt.ConnectionType.QueuedConnection)
        self.icon_widget = QSystemTrayIcon()
        self.menu = Menu()
        self.menu.qmenu.aboutToShow.connect(self._menu_opening)
        self.icon_widget.setContextMenu(self.menu.qmenu)
        self.icon_widget.activated.connect(self._activated)
        self.icon_widget.messageClicked.connect(lambda: safe_call(self._message_callback))
        self._click_timer = QTimer()
        self._click_timer.setSingleShot(True)
        self._click_timer.timeout.connect(lambda: self._run(self.on_click))
        self._skip_trigger = False
        self.icon = icon
        self.tooltip = tooltip or title
        if visible and not self.already_running:
            self._show()

    @staticmethod
    def available() -> bool:
        ensure_app()
        return QSystemTrayIcon.isSystemTrayAvailable()

    # -- значок -------------------------------------------------------------------
    @property
    def icon(self) -> Any:
        return self._icon

    @icon.setter
    def icon(self, value: Any) -> None:
        if value is None or (isinstance(value, str) and not value):
            self._base = QIcon(glyphs.tile(letter=self.title))
        else:
            self._base = glyphs.resolve_icon(value, app_tile=True)
        self._icon = value
        self._paint()

    @property
    def badge(self) -> Any:
        return self._badge

    @badge.setter
    def badge(self, value: Any) -> None:
        """None/False/0 - нет; True - точка; число или короткий текст."""
        self._badge = value
        self._paint()

    @property
    def progress(self) -> float | None:
        return self._progress

    @progress.setter
    def progress(self, value: float | None) -> None:
        self._progress = None if value is None else max(0.0, min(1.0, float(value)))
        self._paint()

    def _paint(self, base: QIcon | None = None) -> None:
        base = base or self._base
        if not self._badge and self._progress is None:
            self.icon_widget.setIcon(base)
            return
        pixmap = QPixmap(64, 64)
        pixmap.fill(Qt.GlobalColor.transparent)
        p = QPainter(pixmap)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        base.paint(p, 0, 0, 64, 64)
        if self._progress is not None:
            p.setPen(Qt.PenStyle.NoPen)
            p.setBrush(QColor("#2B3445"))
            p.drawRoundedRect(QRectF(2, 50, 60, 12), 6, 6)
            if self._progress > 0:
                p.setBrush(QColor(glyphs.ACCENT))
                p.drawRoundedRect(QRectF(2, 50, max(12.0, 60 * self._progress), 12), 6, 6)
        if self._badge:
            dot = self._badge is True
            rect = QRectF(38, 0, 26, 26) if dot else QRectF(24, 0, 40, 40)
            p.setPen(QPen(QColor(glyphs.TILE), 3))
            p.setBrush(QColor(glyphs.DANGER))
            p.drawEllipse(rect)
            if not dot:
                text = str(self._badge)
                text = "99+" if text.isdigit() and int(text) > 99 else text[:3]
                font = p.font()
                font.setPixelSize(30 if len(text) < 2 else (24 if len(text) == 2 else 18))
                font.setBold(True)
                p.setFont(font)
                p.setPen(QColor("#FFFFFF"))
                p.drawText(rect, Qt.AlignmentFlag.AlignCenter, text)
        p.end()
        self.icon_widget.setIcon(QIcon(pixmap))

    def animate(self, frames: Iterable[Any], interval: int = 150) -> None:
        """Сменять значки по кругу; stop_animation() возвращает обычный."""
        self.stop_animation()
        self._frames = [glyphs.resolve_icon(frame, app_tile=True) for frame in frames]
        if not self._frames:
            return
        step = [0]

        def tick() -> None:
            self._paint(self._frames[step[0] % len(self._frames)])
            step[0] += 1

        self._blink = QTimer()
        self._blink.timeout.connect(tick)
        self._blink.start(interval)
        tick()

    def blink(self, interval: int = 500) -> None:
        empty = QPixmap(64, 64)
        empty.fill(Qt.GlobalColor.transparent)
        self.animate([self._base, QIcon(empty)], interval)

    def stop_animation(self) -> None:
        if self._blink is not None:
            self._blink.stop()
            self._blink = None
            self._paint()

    # -- видимость и текст ---------------------------------------------------------
    @property
    def tooltip(self) -> str:
        return self.icon_widget.toolTip()

    @tooltip.setter
    def tooltip(self, value: str) -> None:
        self.icon_widget.setToolTip(value)

    @property
    def visible(self) -> bool:
        return self._visible

    @visible.setter
    def visible(self, value: bool) -> None:
        self._visible = bool(value)
        self._show() if value else self.icon_widget.hide()

    def show(self) -> None:
        self.visible = True

    def hide(self) -> None:
        self.visible = False

    @property
    def shown(self) -> bool:
        """Значок действительно есть на панели (пользователь может до него добраться)."""
        return self.icon_widget.isVisible() and QSystemTrayIcon.isSystemTrayAvailable()

    def _show(self) -> None:
        if not self._visible:
            return
        self.icon_widget.show()
        if not QSystemTrayIcon.isSystemTrayAvailable():
            # при автозапуске панель может появиться позже программы
            log.warning("System tray is not available yet")
            QTimer.singleShot(2000, self._retry)

    def _retry(self) -> None:
        if not self._visible or self.already_running:
            return
        if QSystemTrayIcon.isSystemTrayAvailable():
            self.icon_widget.hide()
            self.icon_widget.show()
        else:
            QTimer.singleShot(2000, self._retry)

    # -- события -------------------------------------------------------------------
    def on_menu_open(self, callback: Callable[[], None]) -> None:
        """Перед показом меню: удобно обновить пункты."""
        self._menu_callbacks.append(callback)

    def _menu_opening(self) -> None:
        for callback in self._menu_callbacks:
            safe_call(callback)

    def open_menu(self) -> None:
        self.menu.qmenu.popup(QCursor.pos())
        self.menu.qmenu.activateWindow()

    def _run(self, handler: Any) -> None:
        if handler == "menu":
            self.open_menu()
        elif handler is not None:
            safe_call(handler)

    def _activated(self, reason: QSystemTrayIcon.ActivationReason) -> None:
        kind = QSystemTrayIcon.ActivationReason
        if reason == kind.Trigger:
            if self._skip_trigger:           # второй щелчок двойного (Windows)
                self._skip_trigger = False
            elif self.on_double_click is None:
                self._run(self.on_click)
            else:                            # ждём, не окажется ли щелчок двойным
                self._click_timer.start(QApplication.doubleClickInterval())
        elif reason == kind.DoubleClick:
            if self.on_double_click is not None:
                self._click_timer.stop()
                self._skip_trigger = sys.platform == "win32"
                self._run(self.on_double_click)
        elif reason == kind.MiddleClick:
            self._run(self.on_middle_click)

    def notify(self, title: str, text: str = "", *, icon: Any = None, timeout: int = 5000,
               on_click: Callable | None = None) -> None:
        """Системное уведомление. icon: None, "info", "warning", "error", значок или файл."""
        self._message_callback = on_click
        kind = QSystemTrayIcon.MessageIcon
        standard = {"info": kind.Information, "warning": kind.Warning, "error": kind.Critical}
        if icon is None or (isinstance(icon, str) and icon in standard):
            shown = standard.get(icon, self.icon_widget.icon())
        else:
            shown = glyphs.resolve_icon(icon, app_tile=True)
        self.icon_widget.showMessage(title, text, shown, timeout)

    # -- жизненный цикл -----------------------------------------------------------------
    def call_soon(self, fn: Callable[[], None]) -> None:
        """Выполнить fn в GUI-потоке (из любого потока)."""
        self._poster.posted.emit(fn)

    def run(self) -> int:
        """Цикл событий без окна. С UniApp вместо этого вызывайте app.run()."""
        if self.already_running:
            self._instance.send(sys.argv[1:])
            return 0
        self.qt.setQuitOnLastWindowClosed(False)
        if self._instance:
            self._instance.listen(lambda args: safe_call(self.on_open, args))
        previous = signal.signal(signal.SIGINT, lambda *_: self.quit())
        wake = QTimer()                     # чтобы Python успевал обрабатывать Ctrl+C
        wake.timeout.connect(lambda: None)
        wake.start(300)
        try:
            return int(self.qt.exec())
        finally:
            wake.stop()
            signal.signal(signal.SIGINT, previous)
            self.close()

    def close(self) -> None:
        """Убрать значок."""
        self.stop_animation()
        self._visible = False
        self.icon_widget.hide()
        if self._instance and not self.already_running:
            self._instance.release()
            self._instance = None

    def quit(self) -> None:
        self.qt.quit()
