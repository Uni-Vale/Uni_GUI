"""UniApp - единственная точка входа обёртки."""
from __future__ import annotations

import logging
import os
import random
import subprocess
import sys
from pathlib import Path
from typing import Any, Callable

from .features import WindowFeatures
from .graphics import apply_to_qt, configure_graphics
from .bridge import safe_call
from .instance import SingleInstance
from .settings import Settings, same_kind
from .settings import config_dir as default_config_dir

log = logging.getLogger(__name__)

_QML = Path(__file__).with_name("qml")
_RADIUS = 24
_AERO = (("aero_haze", "Дымка", 0.60), ("aero_scatter", "Рассеяние", 0.60),
         ("aero_warmth", "Температура света", 0.50), ("aero_grain", "Зерно", 0.50),
         ("aero_blur", "Мягкость дымки", 0.75), ("aero_rim", "Кромка", 0.55),
         ("aero_shine", "Блик", 0.60), ("aero_flow", "Дрейф", 0.50), ("aero_veil", "Вуаль", 0.50))
_VIEW_DEFAULTS: dict[str, Any] = {
    "ui_style": "standard", "glass": True, "glass_opacity": 0.74, "blur": True,
    "rounded": True, "animations": True, "close_animation": True,
    **{key: default for key, _label, default in _AERO},
}


class UniApp:
    """Окно в стиле UNI.

    Порядок: создать -> добавить кнопки/настройки/обработчики -> run().
    Все методы вызываются из GUI-потока; из других потоков - через call_soon().
    """

    def __init__(self, title: str, *, app_id: str = "", subtitle: str = "", icon: str = "image",
                 size: tuple[int, int] = (1000, 680), min_size: tuple[int, int] = (640, 420),
                 gfx: str = "auto", single_instance: bool = False,
                 features: dict[str, bool] | None = None, widget_animations: bool = True,
                 config_dir: str | Path | None = None) -> None:
        self.features = WindowFeatures(**(features or {}))
        self.title = title
        self.app_id = app_id or "-".join(title.lower().split()) or "uniwindow"
        self._size, self._min_size = size, min_size
        self.graphics = configure_graphics(gfx)

        from .effects import configure_redirection_surface
        configure_redirection_surface(self.graphics.backend)

        from PySide6.QtCore import QObject, Qt, Signal
        from .tray import ensure_app

        if os.name == "nt":
            import ctypes
            ctypes.WinDLL("shell32").SetCurrentProcessExplicitAppUserModelID(self.app_id)
        self.qt = ensure_app()          # QApplication: нужен трею
        self.qt.setApplicationName(title)
        apply_to_qt(self.graphics)

        class _Poster(QObject):
            posted = Signal(object)

        self._poster = _Poster()
        self._poster.posted.connect(lambda fn: fn(), Qt.ConnectionType.QueuedConnection)

        # где лежат settings.json окна и файл блокировки; по умолчанию - папка по app_id
        folder = Path(config_dir) if config_dir else default_config_dir(self.app_id)
        folder.mkdir(parents=True, exist_ok=True)
        self.settings = Settings(folder / "settings.json")
        self._instance = SingleInstance(self.app_id, folder) if single_instance else None
        self._open_callback: Callable[[list[str]], None] | None = None
        self._claimed = self._forwarded = False

        from .bridge import Bridge
        view = {k: self.settings.get("view", k, v) for k, v in _VIEW_DEFAULTS.items()}
        self._bridge = Bridge({"title": title, "subtitle": subtitle, "icon": icon}, view)
        self._view_callbacks: list[Callable[[str, Any], None]] = []
        self._bridge.on_view_changed = self._view_changed
        self._bridge.feature_set = self.features
        self._bridge.widget_animations = bool(widget_animations)
        self._bridge.picker_done = self._finish_pick
        self.features.set_listener(self._feature_changed)
        self._state_callbacks: list[Callable[[str], None]] = []
        self._ready_callbacks: list[Callable[[dict], None]] = []
        self._first_frame = False
        self._native_frame = False
        self._pick_counter = 0
        self._locked_size: list[int] = [0, 0]

        self._context: dict[str, Any] = {}
        self._actions: dict[str, Any] = {}
        self._user_items: dict[str, Any] = {}
        self._window: Any = None
        self._engine: Any = None
        self._relaunch = 0
        self._tray: Any = None
        self.close_to_tray = False
        self._bridge.hide_to_tray = self._hide_to_tray

    @property
    def widget_animations(self) -> bool:
        """Анимация появления и удаления виджетов (выключается и общим тумблером анимаций)."""
        return self._bridge.widget_animations

    @widget_animations.setter
    def widget_animations(self, value: bool) -> None:
        self._bridge.widget_animations = bool(value)
        self._bridge.motionChanged.emit()

    # -- трей и скрытие окна ----------------------------------------------------
    def tray(self, *, close_to_tray: bool = True, window_items: bool = True, **kwargs: Any):
        """Значок в трее для этого приложения; kwargs - как у Tray.

        close_to_tray: кнопка закрытия прячет окно, а не завершает программу.
        window_items: внизу меню «Показать окно» / «Скрыть окно» и «Выход».
        Повторный вызов возвращает уже созданный значок.
        """
        from .tray import Tray
        if self._tray is None:
            kwargs.setdefault("app_id", self.app_id)
            kwargs.setdefault("on_click", self.toggle_window)
            tray = self._tray = Tray(kwargs.pop("title", self.title), **kwargs)
            self.close_to_tray = close_to_tray
            if window_items:
                footer = tray.menu.separator()
                show = tray.menu.action("Показать окно", self.show_window, icon="window", default=True)
                hide = tray.menu.action("Скрыть окно", self.hide_window, icon="minimize")
                tray.menu.action("Выход", self.quit, icon="power")
                tray.menu._footer = footer      # пункты пользователя встают выше

                def refresh() -> None:
                    show.visible = not self.window_visible
                    hide.visible = self.window_visible

                tray.on_menu_open(refresh)
                refresh()
        return self._tray

    @property
    def window_visible(self) -> bool:
        return self.state not in ("hidden", "minimized")

    def show_window(self) -> None:
        """Показать скрытое или свёрнутое окно и вывести вперёд."""
        from PySide6.QtCore import Qt
        window = self._window
        if window is None:
            return
        states = window.windowStates()
        if not window.isVisible():
            self._bridge.showRequested.emit()
            if states & Qt.WindowState.WindowMaximized:
                window.showMaximized()
            elif states & Qt.WindowState.WindowFullScreen:
                window.showFullScreen()
            else:
                window.showNormal()
            self._apply_mask()
        elif states & Qt.WindowState.WindowMinimized:
            window.setWindowStates(states & ~Qt.WindowState.WindowMinimized)
        window.raise_()
        window.requestActivate()

    def hide_window(self) -> None:
        """Убрать окно с экрана; программа продолжает работать."""
        if self._window is None or not self._window.isVisible():
            return
        if self._bridge.picker is not None:
            self.cancel_picker()
        self._remember_geometry()
        self._bridge.hideRequested.emit()

    def toggle_window(self) -> None:
        self.hide_window() if self.window_visible else self.show_window()

    def quit(self) -> None:
        """Завершить программу (close_to_tray и on_close не мешают)."""
        if self._window is not None and self._window.isVisible():
            self.close()
        else:
            self.qt.quit()

    def _hide_to_tray(self) -> bool:
        """Пользователь закрывает окно: спрятать вместо выхода?"""
        from PySide6.QtCore import QTimer
        # без значка на панели спрятанное окно было бы не вернуть
        if not (self.close_to_tray and self._tray is not None and self._tray.shown):
            return False
        QTimer.singleShot(0, self.hide_window)
        return True

    # -- вид окна и строки оболочки --------------------------------------------
    def _view_changed(self, key: str, value: Any) -> None:
        self.settings.set("view", key, value)
        for callback in list(self._view_callbacks):
            safe_call(callback, key, value)

    def view(self, key: str) -> Any:
        """Настройка «Вид окна»: ui_style, glass, glass_opacity, blur, rounded, animations,
        close_animation, aero_*."""
        return self._bridge.view_values[key]

    def set_view(self, key: str, value: Any) -> None:
        """Изменить вид из кода (например, из своего хранилища). on_view не вызывается."""
        default = _VIEW_DEFAULTS[key]
        if not same_kind(value, default) or self._bridge.view_values[key] == value:
            return
        self._bridge.view_values[key] = value
        self.settings.set("view", key, value)
        self._bridge.viewChanged.emit()

    def on_view(self, callback: Callable[[str, Any], None]) -> None:
        """Пользователь изменил вид окна в панели настроек: callback(key, value)."""
        self._view_callbacks.append(callback)

    def set_strings(self, strings: dict[str, str]) -> None:
        """Замены строк оболочки (перевод или свои подписи): {"Закрыть": "Close"}.

        Ключи "hint:<настройка вида>" и "hint:drop" добавляют подсказки.
        """
        self._bridge.string_table = dict(strings)
        self._bridge.stringsChanged.emit()

    @property
    def settings_open(self) -> bool:
        return self._bridge.settings_open

    def open_settings(self, open_: bool = True) -> None:
        self._bridge.openSettings(open_)

    # -- кнопки ---------------------------------------------------------------
    def _action(self, zone: list, icon: str, tooltip: str, callback: Callable | None, name: str):
        from .bridge import Action
        action = Action(icon, tooltip, callback)
        zone.append(action)
        if name:
            self._actions[name] = action
        self._bridge.itemsChanged.emit()
        return action

    def title_button(self, icon: str, tooltip: str, callback: Callable | None = None, *, name: str = ""):
        """Кнопка в заголовке (слева от системных). Возвращает Action."""
        return self._action(self._bridge.top, icon, tooltip, callback, name)

    def bottom_button(self, icon: str, tooltip: str, callback: Callable | None = None, *,
                      zone: str = "left", name: str = ""):
        """Кнопка нижней панели; zone: left | center | right."""
        zones = {"left": self._bridge.left, "center": self._bridge.center, "right": self._bridge.right}
        return self._action(zones[zone], icon, tooltip, callback, name)

    def action(self, name: str):
        """Кнопка по имени: app.action("save").enabled = False."""
        return self._actions[name]

    # -- панель настроек -------------------------------------------------------
    def _item(self, key: str, item: Any) -> None:
        self._bridge.items.append(item)
        if key:
            self._user_items[key] = item
        self._bridge.itemsChanged.emit()

    def section(self, text: str) -> None:
        from .bridge import Item
        self._item("", Item("section", text))

    def switch(self, key: str, text: str, default: bool = False, *, hint: str = "",
               on_change: Callable[[bool], None] | None = None) -> None:
        from .bridge import Item
        value = self.settings.get("user", key, bool(default))

        def changed(v: bool) -> None:
            self.settings.set("user", key, bool(v))
            if on_change:
                on_change(bool(v))

        self._item(key, Item("switch", text, value, hint=hint, on_change=changed))

    def slider(self, key: str, text: str, default: float, minimum: float = 0.0, maximum: float = 1.0, *,
               step: float = 0.01, decimals: int = 2, hint: str = "",
               on_change: Callable[[float], None] | None = None) -> None:
        from .bridge import Item
        value = self.settings.get("user", key, float(default))
        value = max(minimum, min(maximum, float(value)))

        def changed(v: float) -> None:
            self.settings.set("user", key, float(v))
            if on_change:
                on_change(float(v))

        self._item(key, Item("slider", text, value, hint=hint, minimum=minimum, maximum=maximum,
                             step=step, decimals=decimals, on_change=changed))

    def button(self, text: str, callback: Callable[[], None]) -> None:
        from .bridge import Item
        self._item("", Item("button", text, on_change=callback))

    def value(self, key: str) -> Any:
        return self._user_items[key].value

    def set_value(self, key: str, value: Any) -> None:
        self._user_items[key].set_value(value)
        self.settings.set("user", key, value)

    # -- содержимое ------------------------------------------------------------
    def set_content(self, qml_file: str | Path, *, bleed: bool = False, **context: Any) -> None:
        """Своя QML-страница между панелями; context - объекты, видимые из QML.

        bleed=True - страница без боковых и нижнего полей: у неё своя разметка
        и, при желании, своя нижняя панель. Новые context-объекты добавляются только до run().
        """
        self._add_context(context)
        self._bridge.page_node = None
        self._bridge.pageChanged.emit()
        self._bridge.set_state(content=self._qml_url(qml_file), bleed="1" if bleed else "")

    def set_settings_content(self, qml_file: str | Path, *, width: int = 0, replace: bool = False,
                             **context: Any) -> None:
        """Свой блок внутри панели настроек, под «Видом окна»; width - ширина панели.

        replace=True - блок заменяет собой и строки switch/slider, и «Вид окна».
        """
        self._add_context(context)
        if width:
            self._bridge.set_info("settingsWidth", int(width))
        self._bridge.set_info("settingsReplace", bool(replace))
        self._bridge.set_state(settings=self._qml_url(qml_file))

    def _add_context(self, context: dict[str, Any]) -> None:
        if context and self._window is not None:
            raise RuntimeError("context objects must be passed before run()")
        self._context.update(context)

    @staticmethod
    def _qml_url(qml_file: str | Path) -> str:
        from PySide6.QtCore import QUrl
        return QUrl.fromLocalFile(str(Path(qml_file).resolve())).toString()

    def placeholder(self, title: str, text: str = "", icon: str = "image") -> None:
        """Заставка в центре окна, пока нет своей страницы."""
        self._bridge.set_state(hintTitle=title, hintText=text, hintIcon=icon)

    def set_header(self, text: str) -> None:
        """Строка в заголовке (имя файла, позиция и т.п.)."""
        self._bridge.set_state(header=text)

    def set_status(self, color: str) -> None:
        """Цвет точки-индикатора возле названия; "" - акцентный."""
        self._bridge.set_state(status=color)

    def set_cover(self, path: str | Path | None) -> None:
        """Картинка, свет которой размывается в фон окна."""
        from PySide6.QtCore import QUrl
        url = QUrl.fromLocalFile(str(Path(path).resolve())).toString() if path else ""
        self._bridge.set_state(cover=url)

    def set_widgets(self, root: Any) -> None:
        """Страница из виджетов uniwindow.ui (None - убрать). Можно менять на лету."""
        self._bridge.page_node = root
        if root is not None:
            self._bridge.set_state(content="")
        self._bridge.pageChanged.emit()

    def dialog(self, title: str, body: Any, on_accept: Callable[[], None] | None = None, *,
               ok_text: str = "OK", cancel_text: str = "Отмена") -> None:
        """Свой диалог с виджетами внутри."""
        self._bridge.dialog_node = body
        self._bridge.dialog_info = {"title": title, "ok": ok_text, "cancel": cancel_text}
        self._bridge.dialog_callback = on_accept
        self._bridge.dialogRequested.emit()

    # -- диалоги и события -----------------------------------------------------
    def toast(self, text: str, *, error: bool = False) -> None:
        self._bridge.toast.emit(text, error)

    def confirm(self, title: str, text: str, on_accept: Callable[[], None], *,
                ok_text: str = "OK", danger: bool = False) -> None:
        """Диалог внутри окна. Не блокирует: результат приходит в on_accept."""
        self._bridge.confirm_callback = on_accept
        self._bridge.confirmRequested.emit(title, text, ok_text, danger)

    def shortcut(self, keys: str, callback: Callable[[], None]) -> None:
        self._bridge.shortcut_callbacks.append((keys, callback))
        self._bridge.itemsChanged.emit()

    def on_drop(self, callback: Callable[[list[str]], None]) -> None:
        self._bridge.drop_callback = callback
        self._bridge.itemsChanged.emit()

    def on_open(self, callback: Callable[[list[str]], None]) -> None:
        """Аргументы командной строки: свои при старте и присланные вторым запуском."""
        self._open_callback = callback

    def call_soon(self, fn: Callable[[], None]) -> None:
        """Выполнить fn в GUI-потоке (безопасно вызывать из любого потока)."""
        self._poster.posted.emit(fn)

    # -- окно --------------------------------------------------------------------
    def minimize(self) -> None:
        self._bridge.minimizeWindow()

    def toggle_maximize(self) -> None:
        self._bridge.toggleMaximize()

    def toggle_fullscreen(self) -> None:
        self._bridge.toggleFullScreen()

    def close(self) -> None:
        """Закрыть из кода: closable и on_close не мешают."""
        self._bridge.force_close = True
        self._bridge.closeWindow()

    def set_size(self, width: int, height: int) -> None:
        """Задать размер из кода (работает и при фиксированных осях)."""
        self._size = (width, height)
        if self._window is not None:
            self._locked_size = [width, height]
            self._release_limits()
            self._window.resize(width, height)
            self._apply_limits()

    @property
    def state(self) -> str:
        """hidden | normal | minimized | maximized | fullscreen"""
        from PySide6.QtCore import Qt
        if self._window is None or not self._window.isVisible():
            return "hidden"
        states = self._window.windowStates()
        for flag, name in ((Qt.WindowState.WindowMinimized, "minimized"),
                           (Qt.WindowState.WindowFullScreen, "fullscreen"),
                           (Qt.WindowState.WindowMaximized, "maximized")):
            if states & flag:
                return name
        return "normal"

    def geometry(self) -> tuple[int, int, int, int]:
        w = self._window
        return (0, 0, *self._size) if w is None else (w.x(), w.y(), w.width(), w.height())

    def on_state(self, callback: Callable[[str], None]) -> None:
        self._state_callbacks.append(callback)

    def on_close(self, callback: Callable[[], bool | None]) -> None:
        """Пользователь закрывает окно; вернуть False - отменить закрытие."""
        self._bridge.close_guard = callback

    # -- диагностика ----------------------------------------------------------------
    def diagnostics(self) -> dict[str, Any]:
        from .diagnostics import collect
        return collect(self)

    def on_ready(self, callback: Callable[[dict], None]) -> None:
        """Вызывается после первого кадра, когда GPU и API уже известны."""
        if self._first_frame:
            callback(self.diagnostics())
        else:
            self._ready_callbacks.append(callback)

    # -- выбор файлов ------------------------------------------------------------------
    def pick_files(self, on_result: Callable | None = None, *, title: str = "Открыть файлы",
                   types: Any = None, multiple: bool = True, folder: str = "", confirm: str = ""):
        """types: None - любые; ["png", "jpg"]; {"Картинки": ["png"], "Все": ["*"]}."""
        return self._pick("files", on_result, title, types, multiple, folder, confirm, "")

    def pick_file(self, on_result: Callable | None = None, *, title: str = "Открыть файл",
                  types: Any = None, folder: str = "", confirm: str = ""):
        return self._pick("files", on_result, title, types, False, folder, confirm, "")

    def pick_folder(self, on_result: Callable | None = None, *, title: str = "Выбрать папку",
                    folder: str = "", confirm: str = ""):
        return self._pick("folder", on_result, title, None, False, folder, confirm, "")

    def pick_save(self, on_result: Callable | None = None, *, title: str = "Сохранить как",
                  types: Any = None, name: str = "", folder: str = "", confirm: str = ""):
        """Только возвращает путь (с подтверждением замены); файл пишет ваш код."""
        return self._pick("save", on_result, title, types, False, folder, confirm, name)

    def cancel_picker(self) -> None:
        if self._bridge.picker is not None:
            self._bridge.pickCancel.emit("programmatic")

    def _pick(self, mode, on_result, title, types, multiple, folder, confirm, name):
        from .files import PickRequest, PickResult, filters_from
        if self._window is None:
            raise RuntimeError("file dialogs need a running window: call them after run() started")
        self.show_window()                  # окно могло быть спрятано в трей
        previous, self._bridge.picker = self._bridge.picker, None
        if previous is not None:
            previous.finish(PickResult(reason="replaced"))
        self._pick_counter += 1
        request = self._bridge.picker = PickRequest(self._pick_counter)
        request.mode = mode
        if on_result:
            request.then(on_result)
        self._bridge.pickRequested.emit({
            "id": request.ident, "mode": mode, "title": title, "filters": filters_from(types),
            "multiple": multiple, "confirm": confirm, "name": name,
            "folder": str(folder) or self.settings.get("window", "dir_" + mode, "")})
        return request

    def _finish_pick(self, paths: list[str], reason: str, label: str) -> None:
        from .files import PickResult
        request, self._bridge.picker = self._bridge.picker, None
        if request is None:
            return
        if paths:
            chosen = paths[0] if request.mode == "folder" else os.path.dirname(paths[0])
            self.settings.set("window", "dir_" + request.mode, chosen)
        request.finish(PickResult(tuple(paths), reason, label))

    # -- ограничения окна ---------------------------------------------------------------
    def _release_limits(self) -> None:
        from PySide6.QtCore import QSize
        self._window.setMinimumSize(QSize(*self._min_size))
        self._window.setMaximumSize(QSize(16777215, 16777215))

    def _apply_limits(self) -> None:
        window, f = self._window, self.features
        if self.state not in ("normal", "hidden"):
            return
        self._release_limits()
        if not f.resizable_width:
            window.setMinimumWidth(self._locked_size[0])
            window.setMaximumWidth(self._locked_size[0])
        if not f.resizable_height:
            window.setMinimumHeight(self._locked_size[1])
            window.setMaximumHeight(self._locked_size[1])

    def _feature_changed(self, name: str) -> None:
        self._bridge.featuresChanged.emit()
        window, f = self._window, self.features
        if window is None:
            return
        from PySide6.QtCore import Qt

        from . import effects
        if name in ("resizable_width", "resizable_height", "maximizable"):
            if not f.can_maximize and self.state == "maximized":
                window.showNormal()
            if self.state == "normal":
                self._locked_size = [window.width(), window.height()]
            self._apply_limits()
        if name == "fullscreen" and not f.fullscreen and self.state == "fullscreen":
            window.showNormal()
        if name == "always_on_top":
            window.setFlag(Qt.WindowType.WindowStaysOnTopHint, f.always_on_top)
        effects.set_frame_features(thickframe=f.snap and f.resizable, maximize=f.snap and f.can_maximize,
                                   minimize=f.minimizable)

    def _state_changed(self, *_: Any) -> None:
        state = self.state
        # WM мог изменить состояние в обход кнопок (Win+Up, панель задач)
        if state == "maximized" and not self.features.can_maximize:
            self._window.showNormal()
        elif state == "minimized" and not self.features.minimizable:
            self._window.showNormal()
        elif state == "normal":
            self._apply_limits()
        if state != getattr(self, "_last_state", None):
            self._last_state = state
            for callback in list(self._state_callbacks):
                safe_call(callback, state)

    def _frame_ready(self) -> None:
        if self._first_frame:
            return
        self._first_frame = True
        info = self.diagnostics()
        log.info("Renderer: %s on %s", info["api"], info["gpu"])
        callbacks, self._ready_callbacks = self._ready_callbacks, []
        for callback in callbacks:
            safe_call(callback, info)

    def screenshot(self, path: str | Path) -> bool:
        return bool(self._window and self._window.grabWindow().save(str(path)))

    # -- запуск --------------------------------------------------------------------
    def claim_instance(self, args: list[str]) -> bool:
        """single_instance: занять место первого экземпляра ещё до run().

        False - уже работает другой: args переданы ему и программе пора выйти.
        Вызывать, если до окна нужно поднять что-то тяжёлое (сеть, устройства).
        """
        if self._instance is None or self._claimed:
            return True
        if self._instance.acquire():
            self._claimed = True
            return True
        self._forwarded = self._instance.send(args)
        if not self._forwarded:
            log.error("Another instance holds the lock but does not answer")
        return False

    def run(self, *, visible: bool = True, args: list[str] | None = None,
            relaunch: list[str] | None = None) -> int:
        """visible=False - запуститься спрятанным (имеет смысл вместе с tray()).

        args - пути для on_open (по умолчанию все аргументы командной строки); программе
        со своими ключами передавать только пути. relaunch - команда перезапуска
        после отказа рендера (по умолчанию [sys.executable, *sys.argv]).
        """
        if not visible and self._tray is None:
            raise RuntimeError("run(visible=False) без tray() оставил бы программу без интерфейса")
        self._start_visible = visible
        args = [str(Path(a).resolve()) if os.path.exists(a) else a
                for a in (sys.argv[1:] if args is None else args)]
        if not self.claim_instance(args):
            return 0 if self._forwarded else 1
        try:
            self._load()
            if self._instance:
                self._instance.listen(self._receive)
            if args and self._open_callback:
                self.call_soon(lambda: self._open_callback(args))
            code = int(self.qt.exec())
        finally:
            if self._bridge.picker is not None:
                self._finish_pick([], "window_closed", "")
            self._engine = self._window = self._bridge.window = None
            from . import ui
            ui._shown.clear()   # QML раньше моста
            if self._tray is not None:
                self._tray.close()
            self.settings.save()
            if self._instance:
                self._instance.release()
        if self._relaunch:
            env = dict(os.environ, UNIWINDOW_GFX_ATTEMPT=str(self._relaunch))
            subprocess.Popen(relaunch or [sys.executable, *sys.argv], env=env)
        return code

    def _receive(self, args: list[str]) -> None:
        self.show_window()
        if args and self._open_callback:
            self._open_callback(args)

    def _load(self) -> None:
        from PySide6.QtCore import Qt, QTimer, QUrl
        from PySide6.QtQml import QQmlApplicationEngine

        from . import effects

        engine = self._engine = QQmlApplicationEngine()
        engine.addImportPath(str(_QML))
        engine.setOutputWarningsToStandardError(False)
        self._quitting = False

        def quitting() -> None:          # при разборке QML свойства уже null - это не ошибки
            self._quitting = True

        self.qt.aboutToQuit.connect(quitting)
        engine.warnings.connect(lambda items: None if self._quitting else
                                [log.warning("QML: %s", w.toString()) for w in items])

        from .bridge import Item
        aero = [Item("slider", label, self._bridge.view_values[key], hint=key,
                     on_change=lambda v, k=key: self._bridge.setView(k, v))
                for key, label, _default in _AERO]
        self._aero_items = aero          # ссылка, иначе объекты соберёт GC
        context = engine.rootContext()
        from .files import FileBrowser, ThumbProvider
        self._fs = FileBrowser()
        engine.addImageProvider("uniThumb", ThumbProvider())
        context.setContextProperty("uniFs", self._fs)
        context.setContextProperty("uni", self._bridge)
        context.setContextProperty("uniAero", aero)
        context.setContextProperty("uniGrain", QUrl.fromLocalFile(str(self._grain())))
        context.setContextProperty("uniSoftware", self.graphics.backend == "software")
        for name, obj in self._context.items():
            context.setContextProperty(name, obj)

        engine.load(str(_QML / "UniKit" / "UniShell.qml"))
        if not engine.rootObjects():
            raise RuntimeError("UniShell.qml failed to load (see QML warnings above)")
        window = self._window = self._bridge.window = engine.rootObjects()[0]
        maximized = self._restore_geometry(window) and self.features.can_maximize
        self._locked_size = [window.width(), window.height()]
        self._apply_limits()
        if self.features.always_on_top:
            window.setFlag(Qt.WindowType.WindowStaysOnTopHint, True)
        window.windowStateChanged.connect(self._state_changed)
        window.visibleChanged.connect(self._state_changed)
        window.frameSwapped.connect(self._frame_ready, Qt.ConnectionType.QueuedConnection)
        effects.prepare_window(window, self.title)
        self._blur = effects.apply_native_blur(window)
        window.sceneGraphError.connect(self._render_failed)

        # Маска окна следует за тем же радиусом, что и QML (0 в развёрнутом окне).
        timer = self._mask_timer = QTimer(window)
        timer.setSingleShot(True)
        timer.setInterval(60)
        timer.timeout.connect(self._apply_mask)
        for signal in (window.widthChanged, window.heightChanged, window.windowStateChanged):
            signal.connect(lambda *_: timer.start(60))
        # маску включаем после того, как углы доедут: иначе она обрежет их сразу
        self._bridge.viewChanged.connect(lambda *_: timer.start(420 if window.mask().isEmpty() else 60))

        if self._start_visible:
            window.showMaximized() if maximized else window.show()
        elif maximized:
            from PySide6.QtCore import Qt
            window.setWindowStates(Qt.WindowState.WindowMaximized)
        f = self.features
        effects.set_frame_features(thickframe=f.snap and f.resizable, maximize=f.snap and f.can_maximize,
                                   minimize=f.minimizable)
        self._native_frame = f.snap and effects.enable_native_frame_animations(window, self.qt, self.graphics.backend)
        self._apply_mask()
        self.qt.aboutToQuit.connect(self._remember_geometry)
        window.visibleChanged.connect(lambda visible: None if visible else self._remember_geometry())

    def _apply_mask(self) -> None:
        from PySide6.QtCore import Qt
        from PySide6.QtGui import QRegion

        from . import effects

        window = self._window
        full = window.windowStates() & (Qt.WindowState.WindowMaximized | Qt.WindowState.WindowFullScreen)
        view = self._bridge.view_values
        if full or not view["rounded"] or view["ui_style"] == "eco":
            window.setMask(QRegion())
        else:
            effects.apply_window_rounding(window, _RADIUS)
        if self._blur.mode == "kwin-x11":
            effects.apply_native_blur(window)

    def _restore_geometry(self, window: Any) -> bool:
        get = lambda key, default: self.settings.get("window", key, default)
        width = max(self._min_size[0], get("width", self._size[0]))
        height = max(self._min_size[1], get("height", self._size[1]))
        height = height if self.features.resizable_height else self._size[1]
        window.resize(int(width), int(height))
        x, y = get("x", -1), get("y", -1)
        # позицию восстанавливаем, только если заголовок попадает на какой-то экран
        if any(s.availableGeometry().contains(int(x + width // 2), int(y + 20)) for s in self.qt.screens()):
            window.setPosition(int(x), int(y))
        return get("maximized", False)

    def _remember_geometry(self) -> None:
        from PySide6.QtCore import Qt
        window = self._window
        if window is None:
            return
        states = window.windowStates()
        if states & (Qt.WindowState.WindowFullScreen | Qt.WindowState.WindowMinimized):
            return
        maximized = bool(states & Qt.WindowState.WindowMaximized)
        self.settings.set("window", "maximized", maximized)
        if not maximized:
            for key, value in (("width", window.width()), ("height", window.height()),
                               ("x", window.x()), ("y", window.y())):
                self.settings.set("window", key, value)

    def _render_failed(self, _error: Any, message: str) -> None:
        log.error("Scene graph error: %s", message)
        if self.graphics.attempt + 1 < len(self.graphics.chain):
            self._relaunch = self.graphics.attempt + 1
            self.qt.quit()

    def _grain(self) -> Path:
        """Зерно Aerogel: генерируется один раз, без numpy/Pillow."""
        from PySide6.QtGui import QImage, qRgba
        path = self.settings.path.parent / "grain.png"
        if not path.exists():
            rng = random.Random(20240607)
            image = QImage(128, 128, QImage.Format.Format_ARGB32)
            for y in range(128):
                for x in range(128):
                    noise = rng.gauss(0, 1)
                    tone = 255 if noise > 0 else 0
                    image.setPixel(x, y, qRgba(tone, tone, tone, min(255, int(abs(noise) * 46))))
            image.save(str(path))
        return path
