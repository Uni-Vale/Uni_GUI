"""Виджеты UNI на Python.

Виджет - объект со свойствами. Свойства меняются на лету (label.text = "..."),
контейнеры принимают детей позиционными аргументами и методами add/remove/clear.
Менять виджеты можно только из GUI-потока (из других - app.call_soon).

Цвета задаются именем темы: accent, accent_soft, blue, danger, success, text,
text2, muted, surface, raised, track, border, glass, none - или "#RRGGBB".
"""
from __future__ import annotations

import re
from pathlib import Path
from typing import Any, Callable, Iterable

from PySide6.QtCore import Property, QObject, QTimer, QUrl, Signal, Slot

from .bridge import safe_call

_WIDGETS = Path(__file__).with_name("qml") / "UniKit" / "widgets"

# Виджеты, которые сейчас показывает QML. Пока элемент QML существует, объект Python
# удалять нельзя - даже если программа уже убрала его из дерева.
_shown: dict[int, list] = {}


def _forget(widget: "Widget") -> None:
    entry = _shown.get(id(widget))
    if entry:
        entry[1] -= 1
        if entry[1] <= 0:
            del _shown[id(widget)]


class Widget(QObject):
    """Базовый класс. Общие свойства: visible, enabled, tooltip, stretch, width, height."""

    changed = Signal()
    kidsChanged = Signal()
    qml = ""

    def __init__(self, *kids: "Widget", on_change: Callable | None = None,
                 on_click: Callable | None = None, **props: Any) -> None:
        super().__init__()
        base = {"visible": True, "enabled": True, "tooltip": "", "stretch": None,
                "width": 0, "height": 0, "animate": True, "clickable": on_click is not None}
        self.__dict__["_props"] = {**base, **props}
        self.__dict__["_kids"] = []
        self.on_change, self.on_click = on_change, on_click
        self.add(*kids)

    # -- свойства как обычные атрибуты -----------------------------------------
    def __getattr__(self, name: str) -> Any:
        props = self.__dict__.get("_props", {})
        if name in props:
            return props[name]
        raise AttributeError(name)

    def __setattr__(self, name: str, value: Any) -> None:
        props = self.__dict__.get("_props", {})
        if name in props:
            if props[name] != value:
                props[name] = value
                self.changed.emit()
        else:
            if name == "on_click" and "_props" in self.__dict__:
                props["clickable"] = value is not None
            super().__setattr__(name, value)

    def update(self, **props: Any) -> None:
        self._props.update(props)
        self.changed.emit()

    # -- дети -------------------------------------------------------------------
    def add(self, *kids: "Widget") -> "Widget":
        for kid in kids:
            if not isinstance(kid, Widget):
                raise TypeError(f"child must be a Widget, got {type(kid).__name__}")
        if kids:
            self._kids.extend(kids)
            self.kidsChanged.emit()
        return self

    def insert(self, index: int, kid: "Widget") -> "Widget":
        if not isinstance(kid, Widget):
            raise TypeError(f"child must be a Widget, got {type(kid).__name__}")
        self._kids.insert(index, kid)
        self.kidsChanged.emit()
        return self

    def remove(self, kid: "Widget") -> None:
        self._kids.remove(kid)
        self.kidsChanged.emit()

    def clear(self) -> None:
        self._kids.clear()
        self.kidsChanged.emit()

    def __iter__(self):
        return iter(list(self._kids))

    # -- для QML ------------------------------------------------------------------
    def _source(self) -> str:
        return QUrl.fromLocalFile(str(_WIDGETS / f"{self.qml or type(self).__name__}.qml")).toString()

    p = Property("QVariantMap", lambda s: dict(s._props), notify=changed)
    kids = Property("QVariantList", lambda s: list(s._kids), notify=kidsChanged)
    source = Property(str, lambda s: s._source(), constant=True)

    @Slot("QVariant")
    def commit(self, value: Any) -> None:
        """Пользователь изменил значение."""
        value = self._coerce(value)
        if value != self._props.get("value"):
            self._props["value"] = value
            self.changed.emit()
            safe_call(self.on_change, value)

    def _coerce(self, value: Any) -> Any:
        old = self._props.get("value")
        if isinstance(old, bool):
            return bool(value)
        if isinstance(old, int):
            return int(round(value))
        if isinstance(old, float):
            return float(value)
        return value

    @Slot()
    def retain(self) -> None:
        _shown.setdefault(id(self), [self, 0])[1] += 1

    @Slot()
    def release(self) -> None:
        # отпускаем на следующем обороте цикла: дочерние элементы ещё разбираются
        QTimer.singleShot(0, lambda: _forget(self))

    @Slot()
    def click(self) -> None:
        safe_call(self.on_click)


def _named(cls: type, base: type) -> None:
    cls.qml = base.__name__


class _Builtin(Widget):
    def __init_subclass__(cls, **kw: Any) -> None:
        super().__init_subclass__(**kw)
        # пользовательский наследник готового виджета рисуется тем же QML
        if cls.__module__ == __name__:
            _named(cls, cls)


# ---------------------------------------------------------------- контейнеры --
class Column(_Builtin):
    def __init__(self, *kids: Widget, spacing: int = 10, padding: int = 0, **kw: Any) -> None:
        super().__init__(*kids, spacing=spacing, padding=padding, **kw)


class Row(_Builtin):
    def __init__(self, *kids: Widget, spacing: int = 10, padding: int = 0, **kw: Any) -> None:
        super().__init__(*kids, spacing=spacing, padding=padding, **kw)


class Grid(_Builtin):
    def __init__(self, *kids: Widget, columns: int = 2, spacing: int = 10, **kw: Any) -> None:
        super().__init__(*kids, columns=columns, spacing=spacing, **kw)


class Card(_Builtin):
    def __init__(self, *kids: Widget, title: str = "", spacing: int = 10, **kw: Any) -> None:
        super().__init__(*kids, title=title, spacing=spacing, **kw)


class Box(_Builtin):
    """Примитив для своих виджетов: прямоугольник с детьми, цветом и кликом."""

    def __init__(self, *kids: Widget, color: str = "none", border: str = "none", radius: int = 10,
                 padding: int = 10, spacing: int = 6, horizontal: bool = False,
                 hover: str = "", **kw: Any) -> None:
        super().__init__(*kids, color=color, border=border, radius=radius, padding=padding,
                         spacing=spacing, horizontal=horizontal, hover=hover, **kw)


class Scroll(_Builtin):
    def __init__(self, *kids: Widget, height: int = 200, spacing: int = 8, **kw: Any) -> None:
        super().__init__(*kids, height=height, spacing=spacing, **kw)


class Tabs(_Builtin):
    """Tabs({"Общие": Column(...), "Ещё": Column(...)})"""

    def __init__(self, pages: dict[str, Widget], value: int = 0, **kw: Any) -> None:
        super().__init__(*pages.values(), titles=list(pages), value=value, **kw)


class Expander(_Builtin):
    def __init__(self, title: str, *kids: Widget, value: bool = False, **kw: Any) -> None:
        super().__init__(*kids, title=title, value=value, **kw)


class Spacer(_Builtin):
    def __init__(self, **kw: Any) -> None:
        kw.setdefault("stretch", True)
        super().__init__(**kw)


class Divider(_Builtin):
    pass


TRANSITIONS = ("none", "fade", "slide", "slide_up", "cover", "zoom", "fold")
BAR_STYLES = ("pill", "line", "outline")


def _one_of(name: str, value: str, allowed: tuple) -> str:
    if value not in allowed:
        raise ValueError(f"{name}: {value!r}, ожидалось одно из {allowed}")
    return value


class Pages(_Builtin):
    """Контейнер страниц: видна одна, переключение с переходом.

    Pages({"Главная": Column(...), "Ещё": Column(...)}, transition="slide")
    value - номер текущей страницы; show() принимает номер, название или виджет.
    on_change срабатывает при переключении пользователем (через PageBar).
    """

    def __init__(self, pages: dict[str, Widget] | None = None, *, value: int = 0,
                 transition: str = "fade", duration: int = 260, icons: list[str] | None = None,
                 **kw: Any) -> None:
        pages = pages or {}
        icons = list(icons or [])
        super().__init__(*pages.values(), titles=list(pages), value=value, duration=duration,
                         icons=(icons + [""] * len(pages))[:len(pages)],
                         transition=_one_of("transition", transition, TRANSITIONS), **kw)
        self.__dict__["_built"] = True

    def _index(self, key: Any) -> int:
        if isinstance(key, Widget):
            return self._kids.index(key)
        if isinstance(key, str):
            return self.titles.index(key)
        if not -len(self._kids) <= key < len(self._kids):
            raise IndexError(f"page {key}")
        return key % len(self._kids)

    @property
    def current(self) -> Widget | None:
        return self._kids[self.value] if 0 <= self.value < len(self._kids) else None

    def show(self, key: Any) -> None:
        self.value = self._index(key)

    def add_page(self, title: str, page: Widget, *, icon: str = "", index: int | None = None) -> Widget:
        if not isinstance(page, Widget):
            raise TypeError(f"page must be a Widget, got {type(page).__name__}")
        current = self.current
        index = len(self._kids) if index is None else max(0, min(index, len(self._kids)))
        titles, icons = list(self.titles), list(self.icons)
        titles.insert(index, title)
        icons.insert(index, icon)
        self._kids.insert(index, page)
        self._apply(titles, icons, current)
        return page

    def remove_page(self, key: Any) -> None:
        index = self._index(key)
        current = self.current
        titles, icons = list(self.titles), list(self.icons)
        del titles[index], icons[index], self._kids[index]
        self._apply(titles, icons, current)

    def _apply(self, titles: list, icons: list, current: Widget | None) -> None:
        if current in self._kids:
            value = self._kids.index(current)
        else:
            value = max(0, min(self.value, len(self._kids) - 1))
        self._props.update(titles=titles, icons=icons, value=value)
        self.kidsChanged.emit()
        self.changed.emit()

    def add(self, *kids: Widget) -> "Widget":
        if not self.__dict__.get("_built"):     # страницы из конструктора: названия уже есть
            return super().add(*kids)
        for kid in kids:
            self.add_page(f"Страница {len(self._kids) + 1}", kid)
        return self

    def insert(self, index: int, kid: Widget) -> "Widget":
        self.add_page(f"Страница {len(self._kids) + 1}", kid, index=index)
        return self

    def remove(self, kid: Widget) -> None:
        self.remove_page(kid)

    def clear(self) -> None:
        self._kids.clear()
        self._apply([], [], None)


class PageBar(_Builtin):
    """Переключатель страниц. PageBar(pages) следит за Pages сам;
    PageBar(["A", "B"], on_change=...) работает отдельно.

    orientation: horizontal | vertical; style: pill | line | outline;
    animated - выделение плавно переезжает на новую страницу.
    """

    def __init__(self, pages: Pages | list[str], *, orientation: str = "horizontal", style: str = "pill",
                 animated: bool = True, value: int = 0, icons: list[str] | None = None, **kw: Any) -> None:
        linked = pages if isinstance(pages, Pages) else None
        titles = list(linked.titles if linked else pages)
        super().__init__(titles=titles, icons=list(linked.icons if linked else icons or []),
                         value=linked.value if linked else value, animated=animated,
                         orientation=_one_of("orientation", orientation, ("horizontal", "vertical")),
                         style=_one_of("style", style, BAR_STYLES), **kw)
        self.pages = linked
        if linked:
            linked.changed.connect(self._follow)

    @Slot()
    def _follow(self) -> None:
        self.update(titles=list(self.pages.titles), icons=list(self.pages.icons), value=self.pages.value)

    @Slot("QVariant")
    def commit(self, value: Any) -> None:
        if self.pages is None:
            super().commit(value)
            return
        self.pages.commit(value)
        safe_call(self.on_change, self.pages.value)


# ---------------------------------------------------------------- показ данных --
class Label(_Builtin):
    """style: body | title | heading | caption | mono"""

    def __init__(self, text: str = "", *, style: str = "body", color: str = "",
                 align: str = "left", **kw: Any) -> None:
        super().__init__(text=str(text), style=style, color=color, align=align, **kw)


class Icon(_Builtin):
    def __init__(self, name: str, *, size: int = 20, color: str = "text2", **kw: Any) -> None:
        super().__init__(name=name, size=size, color=color, **kw)


class Badge(_Builtin):
    def __init__(self, text: str, *, color: str = "accent", **kw: Any) -> None:
        super().__init__(text=text, color=color, **kw)


class Picture(_Builtin):
    def __init__(self, path: str | Path = "", *, height: int = 160, **kw: Any) -> None:
        super().__init__(url="", height=height, **kw)
        self.load(path)

    def load(self, path: str | Path) -> None:
        self.url = QUrl.fromLocalFile(str(Path(path).resolve())).toString() if path else ""


class ProgressBar(_Builtin):
    """value 0..1; None - неизвестная длительность."""

    def __init__(self, value: float | None = 0.0, *, color: str = "accent", **kw: Any) -> None:
        super().__init__(value=-1.0 if value is None else float(value), color=color, **kw)


class ProgressRing(_Builtin):
    def __init__(self, value: float = 0.0, *, size: int = 72, color: str = "accent", **kw: Any) -> None:
        super().__init__(value=float(value), size=size, color=color, **kw)


class Spinner(_Builtin):
    def __init__(self, *, size: int = 28, **kw: Any) -> None:
        super().__init__(size=size, **kw)


class Chart(_Builtin):
    """style: line | bar"""

    def __init__(self, values: Iterable[float] = (), *, style: str = "line", color: str = "accent",
                 height: int = 120, **kw: Any) -> None:
        super().__init__(values=[float(v) for v in values], style=style, color=color, height=height, **kw)

    def push(self, value: float, keep: int = 60) -> None:
        self.values = (self.values + [float(value)])[-keep:]


class Canvas(_Builtin):
    """Своё рисование командами (координаты в пикселях виджета):

        ("rect", x, y, w, h, color, radius=0)   ("circle", x, y, r, color)
        ("line", x1, y1, x2, y2, color, width=1)
        ("arc", x, y, r, start_deg, end_deg, color, width=4)
        ("text", x, y, text, color, size=12)
    """

    def __init__(self, commands: Iterable[tuple] = (), *, height: int = 120, **kw: Any) -> None:
        super().__init__(commands=[list(c) for c in commands], height=height, **kw)

    def draw(self, commands: Iterable[tuple]) -> None:
        self.commands = [list(c) for c in commands]


def _sort_key(cell: Any) -> tuple:
    if isinstance(cell, (int, float)):
        return (0, cell, [])
    parts = re.split(r"(\d+)", str(cell).casefold())
    return (1, 0, [(0, int(p), "") if p.isdigit() else (1, 0, p) for p in parts])


class Table(_Builtin):
    """value - номер выбранной строки в исходном списке (-1 - нет).

    Клик по заголовку сортирует: по возрастанию -> по убыванию -> как было.
    Числа (int/float) сравниваются как числа, текст - с учётом чисел внутри.
    """

    def __init__(self, columns: list[str], rows: Iterable[Iterable[Any]] = (), *, height: int = 220,
                 value: int = -1, sortable: bool = True, **kw: Any) -> None:
        super().__init__(columns=list(columns), rows=[], order=[], sort_column=-1, descending=False,
                         sortable=sortable, height=height, value=value, **kw)
        self.set_rows(rows)
        self._props["value"] = value

    def set_rows(self, rows: Iterable[Iterable[Any]]) -> None:
        self._raw = [list(row) for row in rows]
        self._props.update(rows=[[str(c) for c in row] for row in self._raw], value=-1)
        self.update(order=self._order())

    def row(self, index: int) -> list[Any]:
        return list(self._raw[index])

    def _order(self) -> list[int]:
        order = list(range(len(self._raw)))
        column = self._props["sort_column"]
        if 0 <= column < len(self._props["columns"]):
            order.sort(key=lambda i: _sort_key(self._raw[i][column]), reverse=self._props["descending"])
        return order

    def sort_by(self, column: int, descending: bool = False) -> None:
        self._props.update(sort_column=column, descending=descending)
        self.update(order=self._order())

    @Slot(int)
    def toggleSort(self, column: int) -> None:
        if not self.sortable:
            return
        if column != self.sort_column:
            self.sort_by(column)
        elif not self.descending:
            self.sort_by(column, True)
        else:
            self.sort_by(-1)


class ListView(_Builtin):
    """items: строки или dict(title=, subtitle=, icon=). value - выбранный номер."""

    def __init__(self, items: Iterable[Any] = (), *, height: int = 220, value: int = -1, **kw: Any) -> None:
        super().__init__(items=self._items(items), height=height, value=value, **kw)

    @staticmethod
    def _items(items: Iterable[Any]) -> list[dict]:
        return [{"title": "", "subtitle": "", "icon": "",
                 **(item if isinstance(item, dict) else {"title": str(item)})} for item in items]

    def set_items(self, items: Iterable[Any]) -> None:
        self.update(items=self._items(items), value=-1)


# ---------------------------------------------------------------------- ввод --
class Button(_Builtin):
    """variant: default | primary | danger | ghost"""

    def __init__(self, text: str = "", on_click: Callable | None = None, *, icon: str = "",
                 variant: str = "default", **kw: Any) -> None:
        super().__init__(on_click=on_click, text=text, icon=icon, variant=variant, **kw)


class IconButton(_Builtin):
    def __init__(self, icon: str, on_click: Callable | None = None, *, active: bool = False, **kw: Any) -> None:
        super().__init__(on_click=on_click, icon=icon, active=active, **kw)


class Switch(_Builtin):
    def __init__(self, text: str = "", value: bool = False, **kw: Any) -> None:
        super().__init__(text=text, value=bool(value), **kw)


class CheckBox(_Builtin):
    def __init__(self, text: str = "", value: bool = False, **kw: Any) -> None:
        super().__init__(text=text, value=bool(value), **kw)


class Radio(_Builtin):
    """value - номер выбранного варианта."""

    def __init__(self, options: list[str], value: int = 0, **kw: Any) -> None:
        super().__init__(options=list(options), value=value, **kw)


class Segmented(_Builtin):
    def __init__(self, options: list[str], value: int = 0, **kw: Any) -> None:
        super().__init__(options=list(options), value=value, **kw)


class ComboBox(_Builtin):
    def __init__(self, options: list[str], value: int = 0, **kw: Any) -> None:
        super().__init__(options=list(options), value=value, **kw)


class Slider(_Builtin):
    def __init__(self, text: str = "", value: float = 0.0, minimum: float = 0.0, maximum: float = 1.0, *,
                 step: float = 0.01, decimals: int = 2, suffix: str = "", **kw: Any) -> None:
        super().__init__(text=text, value=float(value), minimum=minimum, maximum=maximum,
                         step=step, decimals=decimals, suffix=suffix, **kw)


class NumberBox(_Builtin):
    def __init__(self, value: int = 0, minimum: int = 0, maximum: int = 100, *, step: int = 1, **kw: Any) -> None:
        super().__init__(value=int(value), minimum=minimum, maximum=maximum, step=step, **kw)


class TextField(_Builtin):
    """on_change - при каждой правке, on_submit - по Enter."""

    def __init__(self, value: str = "", *, placeholder: str = "", password: bool = False,
                 on_submit: Callable[[str], None] | None = None, **kw: Any) -> None:
        super().__init__(value=value, placeholder=placeholder, password=password, **kw)
        self.on_submit = on_submit

    @Slot()
    def submit(self) -> None:
        safe_call(self.on_submit, self.value)


class TextArea(_Builtin):
    def __init__(self, value: str = "", *, placeholder: str = "", height: int = 100, **kw: Any) -> None:
        super().__init__(value=value, placeholder=placeholder, height=height, **kw)


# ---------------------------------------------------------------- свой QML --
class Custom(Widget):
    """Свой QML-файл как обычный виджет. Внутри: property var node; node.p.<свойство>."""

    def __init__(self, qml_file: str | Path, *kids: Widget, **kw: Any) -> None:
        super().__init__(*kids, **kw)
        self._file = Path(qml_file).resolve()

    def _source(self) -> str:
        return QUrl.fromLocalFile(str(self._file)).toString()
