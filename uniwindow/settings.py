"""JSON-настройки: атомарная запись, битый файл -> значения по умолчанию."""
from __future__ import annotations

import json
import logging
import math
import os
import tempfile
from pathlib import Path
from typing import Any

log = logging.getLogger(__name__)


def config_dir(app_id: str) -> Path:
    if os.name == "nt":
        base = Path(os.environ.get("APPDATA", Path.home() / "AppData" / "Roaming"))
    else:
        base = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
    path = base / app_id
    try:
        path.mkdir(parents=True, exist_ok=True)
    except OSError:
        path = Path(tempfile.gettempdir()) / app_id
        path.mkdir(parents=True, exist_ok=True)
    return path


def same_kind(value: Any, default: Any) -> bool:
    """Можно ли использовать сохранённое значение вместо значения по умолчанию."""
    if isinstance(default, bool):
        return isinstance(value, bool)
    if isinstance(default, (int, float)):
        return (not isinstance(value, bool) and isinstance(value, (int, float))
                and math.isfinite(value))
    return isinstance(value, type(default))


class Settings:
    def __init__(self, path: Path) -> None:
        self.path = path
        self.data: dict[str, Any] = {"view": {}, "user": {}, "window": {}}
        try:
            raw = json.loads(path.read_text(encoding="utf-8"))
            for key in self.data:
                if isinstance(raw.get(key), dict):
                    self.data[key] = raw[key]
        except FileNotFoundError:
            pass
        except (OSError, ValueError, AttributeError):
            log.warning("Cannot read settings %s", path, exc_info=True)

    def get(self, group: str, key: str, default: Any) -> Any:
        value = self.data[group].get(key, default)
        return value if same_kind(value, default) else default

    def set(self, group: str, key: str, value: Any) -> None:
        self.data[group][key] = value

    def save(self) -> None:
        try:
            fd, temp = tempfile.mkstemp(prefix="settings-", suffix=".json", dir=self.path.parent)
            with os.fdopen(fd, "w", encoding="utf-8") as handle:
                json.dump(self.data, handle, ensure_ascii=False, indent=2)
            os.replace(temp, self.path)
        except OSError:
            log.warning("Cannot save settings to %s", self.path, exc_info=True)
