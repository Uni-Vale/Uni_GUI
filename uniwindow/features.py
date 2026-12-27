"""Переключатели функций окна. Меняются до run() и на лету: app.features.movable = False."""
from __future__ import annotations

from typing import Any, Callable

_DEFAULTS = {
    "resizable_width": True,     # тянуть за левый/правый край
    "resizable_height": True,    # тянуть за верхний/нижний край
    "movable": True,             # перетаскивать за заголовок
    "minimizable": True,
    "maximizable": True,         # кнопка, двойной клик, Win+Up
    "fullscreen": True,          # F11 и toggle_fullscreen()
    "closable": True,            # кнопка и Alt+F4 (app.close() работает всегда)
    "always_on_top": False,
    "snap": True,                # Windows: прилипание и системные анимации
    "settings_button": True,
    "title_bar": True,
    "drag_and_drop": True,
}


class WindowFeatures:
    def __init__(self, **values: bool) -> None:
        self.__dict__["_values"] = dict(_DEFAULTS)
        self.__dict__["_listener"] = None
        for key, value in values.items():
            setattr(self, key, value)

    def __getattr__(self, name: str) -> bool:
        values = self.__dict__.get("_values", {})
        if name in values:
            return values[name]
        raise AttributeError(name)

    def __setattr__(self, name: str, value: Any) -> None:
        if name not in self._values:
            raise AttributeError(f"unknown window feature: {name}")
        if self._values[name] != bool(value):
            self._values[name] = bool(value)
            if self._listener:
                self._listener(name)

    @property
    def resizable(self) -> bool:
        return self.resizable_width or self.resizable_height

    @property
    def can_maximize(self) -> bool:
        """Развёрнутое окно меняет оба размера, поэтому нужны обе оси."""
        return self.maximizable and self.resizable_width and self.resizable_height

    def set_listener(self, listener: Callable[[str], None]) -> None:
        self.__dict__["_listener"] = listener

    def as_dict(self) -> dict[str, bool]:
        return {**self._values, "can_maximize": self.can_maximize}
