"""Значки для трея и меню, нарисованные QPainter (QML и окно не нужны)."""
from __future__ import annotations

import math
from pathlib import Path
from typing import Any

from PySide6.QtCore import QByteArray, QPointF, QRectF, Qt
from PySide6.QtGui import QColor, QFont, QIcon, QPainter, QPainterPath, QPen, QPixmap, QPolygonF

ACCENT, TEXT, MUTED, DANGER = "#FFB45E", "#F4F7FC", "#6E7A8E", "#FF7A7A"
TILE = "#121824"


def _draw(p: QPainter, name: str, color: QColor) -> None:
    """Значок name в квадрате 24x24."""
    pen = QPen(color, 2.0, Qt.PenStyle.SolidLine, Qt.PenCapStyle.RoundCap, Qt.PenJoinStyle.RoundJoin)

    def stroke() -> None:
        p.setPen(pen)
        p.setBrush(Qt.BrushStyle.NoBrush)

    def fill() -> None:
        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(color)

    def line(x1, y1, x2, y2) -> None:
        stroke()
        p.drawLine(QPointF(x1, y1), QPointF(x2, y2))

    def poly(*points, solid=False, close=True) -> None:
        fill() if solid else stroke()
        shape = QPolygonF([QPointF(x, y) for x, y in points])
        p.drawPolygon(shape) if close else p.drawPolyline(shape)

    def circle(x, y, r, solid=False) -> None:
        fill() if solid else stroke()
        p.drawEllipse(QPointF(x, y), r, r)

    def rect(x, y, w, h, solid=False, radius=1.0) -> None:
        fill() if solid else stroke()
        p.drawRoundedRect(QRectF(x, y, w, h), radius, radius)

    if name == "play":
        poly((8, 4.5), (20, 12), (8, 19.5), solid=True)
    elif name == "pause":
        rect(7, 5, 3.6, 14, True)
        rect(13.4, 5, 3.6, 14, True)
    elif name == "stop":
        rect(6.5, 6.5, 11, 11, True)
    elif name == "next":
        poly((5, 5), (15.5, 12), (5, 19), solid=True)
        rect(17, 5, 2.6, 14, True)
    elif name == "prev":
        poly((19, 5), (8.5, 12), (19, 19), solid=True)
        rect(4.4, 5, 2.6, 14, True)
    elif name in ("volume", "speaker", "mute"):
        poly((3, 9.5), (7, 9.5), (12, 5), (12, 19), (7, 14.5), (3, 14.5), solid=True)
        if name == "mute":
            line(15.5, 9, 21, 15)
            line(21, 9, 15.5, 15)
        else:
            stroke()
            p.drawArc(QRectF(9, 7.5, 9, 9), -50 * 16, 100 * 16)
            p.drawArc(QRectF(6.5, 4.5, 15, 15), -50 * 16, 100 * 16)
    elif name == "close":
        line(6, 6, 18, 18)
        line(6, 18, 18, 6)
    elif name == "plus":
        line(12, 5, 12, 19)
        line(5, 12, 19, 12)
    elif name == "minimize":
        line(5, 12, 19, 12)
    elif name == "check":
        poly((5, 12.5), (10, 17.5), (19.5, 7), close=False)
    elif name == "dot":
        circle(12, 12, 4, True)
    elif name == "folder":
        poly((3.5, 19), (3.5, 6), (9.5, 6), (11.5, 8.5), (20.5, 8.5), (20.5, 19))
    elif name == "copy":
        rect(8, 8, 12, 12, radius=2)
        poly((5, 16), (4, 15), (4, 4), (15, 4), (16, 5), close=False)
    elif name == "download":
        poly((5, 15), (5, 19), (19, 19), (19, 15), close=False)
        line(12, 4, 12, 14)
        poly((7.8, 10.6), (12, 14.8), (16.2, 10.6), close=False)
    elif name == "settings":
        circle(12, 12, 3.2)
        circle(12, 12, 6.6)
        for i in range(8):
            a = i * math.pi / 4
            line(12 + math.cos(a) * 6.6, 12 + math.sin(a) * 6.6, 12 + math.cos(a) * 9.4, 12 + math.sin(a) * 9.4)
    elif name == "power":
        stroke()
        p.drawArc(QRectF(4.5, 5, 15, 15), 125 * 16, 290 * 16)
        line(12, 3, 12, 11)
    elif name == "info":
        circle(12, 12, 8.5)
        line(12, 11, 12, 16)
        circle(12, 7.8, 1.2, True)
    elif name == "clock":
        circle(12, 12, 8)
        line(12, 7.5, 12, 12)
        line(12, 12, 16, 14)
    elif name == "image":
        rect(3.5, 5, 17, 14)
        circle(15.5, 9.5, 1.7, True)
        poly((4, 18), (9, 12), (12.5, 16), (15, 13.5), (20, 18), close=False)
    elif name == "window":
        rect(3.5, 5, 17, 14, radius=2.5)
        line(3.5, 9, 20.5, 9)
    elif name == "queue":
        line(4, 7, 20, 7)
        line(4, 12, 20, 12)
        line(4, 17, 14, 17)
    else:
        raise ValueError(f"unknown glyph: {name!r}")


GLYPHS = ("play", "pause", "stop", "next", "prev", "volume", "speaker", "mute", "close", "plus", "minimize",
          "check", "dot", "folder", "copy", "download", "settings", "power", "info", "clock", "image",
          "window", "queue")


def _canvas(size: int) -> QPixmap:
    pixmap = QPixmap(size, size)
    pixmap.fill(Qt.GlobalColor.transparent)
    return pixmap


def glyph(name: str, color: str = TEXT, size: int = 64) -> QPixmap:
    pixmap = _canvas(size)
    p = QPainter(pixmap)
    p.setRenderHint(QPainter.RenderHint.Antialiasing)
    p.scale(size / 24, size / 24)
    _draw(p, name, QColor(color))
    p.end()
    return pixmap


def tile(name: str = "", *, letter: str = "U", color: str = ACCENT, size: int = 128) -> QPixmap:
    """Значок приложения: тёмная плитка с рисунком (виден и на светлой, и на тёмной панели)."""
    pixmap = _canvas(size)
    p = QPainter(pixmap)
    p.setRenderHint(QPainter.RenderHint.Antialiasing)
    p.setPen(Qt.PenStyle.NoPen)
    p.setBrush(QColor(TILE))
    p.drawRoundedRect(QRectF(0, 0, size, size), size * 0.24, size * 0.24)
    if name:
        p.translate(size * 0.12, size * 0.12)
        p.scale(size * 0.76 / 24, size * 0.76 / 24)
        _draw(p, name, QColor(color))
    else:
        font = QFont()
        font.setPixelSize(int(size * 0.66))
        font.setWeight(QFont.Weight.Bold)
        p.setFont(font)
        p.setPen(QColor(color))
        p.drawText(QRectF(0, 0, size, size), Qt.AlignmentFlag.AlignCenter, (letter or "U")[:1].upper())
    p.end()
    return pixmap


def load_pixmap(source: Any) -> QPixmap:
    """QPixmap из QPixmap, пути, bytes или data:-URL; пустой, если не получилось."""
    pixmap = QPixmap()
    if isinstance(source, QPixmap):
        return source
    if isinstance(source, (bytes, bytearray)):
        pixmap.loadFromData(bytes(source))
    elif isinstance(source, str) and source.startswith("data:") and "," in source:
        pixmap.loadFromData(QByteArray.fromBase64(source.split(",", 1)[1].encode("ascii")))
    elif source:
        pixmap.load(str(source))
    return pixmap


def resolve_icon(source: Any, *, color: str = TEXT, app_tile: bool = False) -> QIcon:
    """source: имя значка, путь к файлу, bytes, QPixmap или QIcon; None/"" - пусто."""
    if source is None or (isinstance(source, str) and not source):
        return QIcon()
    if isinstance(source, QIcon):
        return source
    if isinstance(source, str) and source in GLYPHS:
        return QIcon(tile(source) if app_tile else glyph(source, color))
    if isinstance(source, Path) or (isinstance(source, str) and not source.startswith("data:")):
        if not Path(source).is_file():
            raise ValueError(f"icon: {source!r} - не файл и не один из значков {GLYPHS}")
        return QIcon(str(source))
    return QIcon(load_pixmap(source))
