"""Выбор файлов и папок: результат, запрос и чтение каталогов для UniBrowser.qml.

Основано на fs_browser.py из UNI Image.
"""
from __future__ import annotations

import os
import string
import tempfile
import threading
from collections import OrderedDict
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Callable, Iterable
from urllib.parse import unquote

from PySide6.QtCore import QEventLoop, QObject, QSize, QStandardPaths, Qt, Slot
from PySide6.QtGui import QImage, QImageReader
from PySide6.QtQuick import QQuickImageProvider

from .bridge import safe_call

MAX_ENTRIES = 4000
IMAGE_EXTS = {".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif", ".ico", ".svg", ".tif", ".tiff"}
_SL = QStandardPaths.StandardLocation


@dataclass(frozen=True)
class PickResult:
    """reason: accepted | close_button | cancel_button | escape | outside_click |
    replaced | window_closed | programmatic"""

    paths: tuple[str, ...] = field(default=())
    reason: str = "accepted"
    type_label: str = ""          # выбранный фильтр / формат

    @property
    def cancelled(self) -> bool:
        return self.reason != "accepted"

    @property
    def path(self) -> str | None:
        return self.paths[0] if self.paths else None

    def __bool__(self) -> bool:
        return not self.cancelled


class PickRequest:
    """Открытый диалог. Результат: then(fn) - без блокировки, wait() - дождаться."""

    def __init__(self, ident: int) -> None:
        self.ident = ident
        self.result: PickResult | None = None
        self._callbacks: list[Callable[[PickResult], None]] = []

    @property
    def done(self) -> bool:
        return self.result is not None

    def then(self, fn: Callable[[PickResult], None]) -> "PickRequest":
        if self.done:
            safe_call(fn, self.result)
        else:
            self._callbacks.append(fn)
        return self

    def wait(self) -> PickResult:
        """Крутит вложенный цикл событий: окно остаётся живым. Только GUI-поток."""
        if not self.done:
            loop = QEventLoop()
            self.then(lambda _result: loop.quit())
            loop.exec()
        if not self.done:                       # цикл прерван выходом из программы
            self.finish(PickResult(reason="window_closed"))
        return self.result

    def finish(self, result: PickResult) -> None:
        if self.done:
            return
        self.result = result
        callbacks, self._callbacks = self._callbacks, []
        for fn in callbacks:
            safe_call(fn, result)


def filters_from(types: Any) -> list[dict[str, Any]]:
    """None -> любые; ["png", ".jpg"] -> один фильтр; {"Название": [...]} -> несколько."""
    def clean(exts: Iterable[str]) -> list[str]:
        exts = [str(e).lower().lstrip("*").lstrip(".") for e in exts]
        return [] if "" in exts else ["." + e for e in exts]

    if not types:
        return []
    if isinstance(types, str):
        types = [types]
    if isinstance(types, dict):
        result = [{"label": str(k), "exts": clean(v)} for k, v in types.items()]
    else:
        exts = clean(types)
        result = [{"label": ", ".join(exts) or "Все файлы", "exts": exts}]
    for item in result:
        item["images"] = bool(item["exts"]) and all(e in IMAGE_EXTS for e in item["exts"])
        item["ext"] = item["exts"][0].lstrip(".") if item["exts"] else ""
    return result


def _norm(path: str) -> str:
    return os.path.normpath(path) if path else ""


class FileBrowser(QObject):
    @Slot(result="QVariantList")
    def places(self) -> list[dict[str, str]]:
        items: list[dict[str, str]] = []
        seen: set[str] = set()

        def add(name: str, path: str | None, icon: str) -> None:
            if path and os.path.isdir(path) and _norm(path).lower() not in seen:
                seen.add(_norm(path).lower())
                items.append({"name": name, "path": _norm(path), "icon": icon})

        std = QStandardPaths.writableLocation
        add("Изображения", std(_SL.PicturesLocation), "image")
        add("Загрузки", std(_SL.DownloadLocation), "download")
        add("Рабочий стол", std(_SL.DesktopLocation), "folder")
        add("Документы", std(_SL.DocumentsLocation), "folder")
        add("Музыка", std(_SL.MusicLocation), "folder")
        add("Видео", std(_SL.MoviesLocation), "folder")
        add("Домашняя папка", str(Path.home()), "folder")
        if os.name == "nt":
            for letter in string.ascii_uppercase:
                add(f"Диск {letter}:", f"{letter}:\\", "drive")
        else:
            add("Корень", "/", "drive")
        return items

    @Slot(str, result=str)
    def parentOf(self, path: str) -> str:
        path = _norm(path)
        parent = os.path.dirname(path.rstrip("\\/")) if path else ""
        return parent if parent and parent != path else ""

    @Slot(str, result=str)
    def startFolder(self, preferred: str) -> str:
        for candidate in (preferred, str(Path.home())):
            if candidate and os.path.isdir(candidate):
                return _norm(candidate)
        return _norm(tempfile.gettempdir())

    @Slot(str, "QVariantList", bool, str, bool, result="QVariantMap")
    def listing(self, path: str, exts: list, dirs_only: bool, sort: str, descending: bool) -> dict[str, Any]:
        path = _norm(path)
        result: dict[str, Any] = {"path": path, "entries": [], "error": "", "truncated": False}
        suffixes = tuple(str(e) for e in exts)
        folders: list[dict] = []
        files: list[dict] = []
        try:
            with os.scandir(path) as it:
                for entry in it:
                    if len(folders) + len(files) >= MAX_ENTRIES:
                        result["truncated"] = True
                        break
                    try:
                        name = entry.name
                        if name.startswith(".") and os.name != "nt":
                            continue
                        is_dir = entry.is_dir()
                        if not is_dir and (dirs_only or (suffixes and not name.lower().endswith(suffixes))):
                            continue
                        stat = entry.stat()
                        (folders if is_dir else files).append({
                            "name": name, "path": entry.path, "dir": is_dir,
                            "image": not is_dir and os.path.splitext(name)[1].lower() in IMAGE_EXTS,
                            "size": 0 if is_dir else float(stat.st_size), "mtime": float(stat.st_mtime)})
                    except OSError:
                        continue
        except PermissionError:
            result["error"] = "Нет доступа к этой папке"
        except FileNotFoundError:
            result["error"] = "Папка не найдена"
        except OSError as exc:
            result["error"] = f"Не удалось прочитать папку: {exc.strerror or exc}"
        keys = {"size": lambda e: (e["size"], e["name"].lower()), "date": lambda e: (e["mtime"], e["name"].lower())}
        key = keys.get(sort, lambda e: e["name"].lower())
        folders.sort(key=key, reverse=descending)          # папки всегда сверху
        files.sort(key=key, reverse=descending)
        result["entries"] = folders + files
        return result

    @Slot(str, result=str)
    def checkWritable(self, folder: str) -> str:
        folder = _norm(folder)
        if not folder or not os.path.isdir(folder):
            return "Папка не существует"
        try:
            handle, probe = tempfile.mkstemp(prefix="uni-write-test-", dir=folder)
            os.write(handle, b"test")
            os.close(handle)
        except OSError as exc:
            return f"Нельзя создать файл в этой папке: {exc.strerror or exc}"
        try:
            os.remove(probe)
        except OSError:
            pass
        return ""

    @Slot(str, result=bool)
    def exists(self, path: str) -> bool:
        return os.path.exists(_norm(path))

    @Slot(str, str, result=str)
    def join(self, folder: str, name: str) -> str:
        name = "".join("_" if ch in '<>:"/\\|?*' or ord(ch) < 32 else ch for ch in name).strip(" .")
        return os.path.join(_norm(folder), name) if name else ""


class ThumbProvider(QQuickImageProvider):
    """Миниатюры средствами Qt, с небольшим LRU-кэшем."""

    def __init__(self, limit: int = 128) -> None:
        super().__init__(QQuickImageProvider.ImageType.Image)
        self._lock = threading.Lock()
        self._cache: "OrderedDict[tuple, QImage]" = OrderedDict()
        self._limit = limit

    def requestImage(self, ident: str, size: QSize, requested: QSize) -> QImage:
        try:
            path = unquote(ident.split("?", 1)[0], errors="surrogatepass")
            side = 420 if max(requested.width(), requested.height()) > 192 else 192
            key = (path, side, os.stat(path).st_mtime_ns)
            with self._lock:
                if key in self._cache:
                    return self._cache[key]
            reader = QImageReader(path)
            reader.setAutoTransform(True)
            full = reader.size()
            if full.isValid() and max(full.width(), full.height()) > side:
                reader.setScaledSize(full.scaled(side, side, Qt.AspectRatioMode.KeepAspectRatio))
            image = reader.read()
            with self._lock:
                self._cache[key] = image
                while len(self._cache) > self._limit:
                    self._cache.popitem(last=False)
            return image
        except Exception:
            return QImage()
