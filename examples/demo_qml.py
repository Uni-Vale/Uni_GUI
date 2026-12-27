"""Своя QML-страница внутри общей оболочки."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from PySide6.QtCore import Property, QObject, Signal, Slot

from uniwindow import UniApp


class Counter(QObject):
    changed = Signal()

    def __init__(self) -> None:
        super().__init__()
        self._value = 0

    value = Property(int, lambda self: self._value, notify=changed)

    @Slot()
    def add(self) -> None:
        self._value += 1
        self.changed.emit()


app = UniApp("Uni QML")
app.set_content(Path(__file__).with_name("Page.qml"), counter=Counter())
raise SystemExit(app.run())
