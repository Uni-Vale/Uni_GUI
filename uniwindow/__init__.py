"""uniwindow - окно в стиле UNI (frameless, glass / aerogel) одним объектом Python."""
from importlib import import_module
from typing import TYPE_CHECKING

# Импорт по требованию: программе с одним треем не нужны QML и Qt Quick.
_LAZY = {"UniApp": ".app", "ui": ".ui", "WindowFeatures": ".features", "PickRequest": ".files",
         "PickResult": ".files", "Tray": ".tray", "Menu": ".tray", "MenuItem": ".tray"}

if TYPE_CHECKING:          # для подсказок редактора
    from . import ui
    from .app import UniApp
    from .features import WindowFeatures
    from .files import PickRequest, PickResult
    from .tray import Menu, MenuItem, Tray


def __getattr__(name: str):
    if name not in _LAZY:
        raise AttributeError(f"module {__name__!r} has no attribute {name!r}")
    module = import_module(_LAZY[name], __name__)
    value = module if name == "ui" else getattr(module, name)
    globals()[name] = value
    return value


__all__ = ["UniApp", "ui", "WindowFeatures", "PickRequest", "PickResult", "Tray", "Menu", "MenuItem"]
__version__ = "0.5.0"
