"""Один экземпляр программы: второй запуск передаёт аргументы первому и выходит."""
from __future__ import annotations

import getpass
import hashlib
import json
import os
from pathlib import Path
from typing import Callable

from PySide6.QtCore import QLockFile
from PySide6.QtNetwork import QLocalServer, QLocalSocket


class SingleInstance:
    def __init__(self, app_id: str, folder: Path) -> None:
        user = hashlib.sha1(getpass.getuser().encode()).hexdigest()[:8]
        self.name = f"{app_id}-{user}"
        self.lock = QLockFile(str(folder / "ui.lock"))
        self.lock.setStaleLockTime(30_000)
        self.server: QLocalServer | None = None

    def acquire(self) -> bool:
        return self.lock.tryLock(0)

    def send(self, args: list[str]) -> bool:
        if os.name == "nt":          # разрешить первому экземпляру выйти на передний план
            try:
                import ctypes
                ctypes.WinDLL("user32").AllowSetForegroundWindow(-1)
            except OSError:
                pass
        for _ in range(15):          # первый экземпляр может ещё запускаться
            socket = QLocalSocket()
            socket.connectToServer(self.name)
            if socket.waitForConnected(200):
                socket.write(json.dumps(args).encode("utf-8") + b"\n")
                socket.waitForBytesWritten(500)
                socket.disconnectFromServer()
                return True
        return False

    def listen(self, on_args: Callable[[list[str]], None]) -> None:
        QLocalServer.removeServer(self.name)
        self.server = QLocalServer()
        self.server.setSocketOptions(QLocalServer.SocketOption.UserAccessOption)

        def connected() -> None:
            socket = self.server.nextPendingConnection()

            def read() -> None:
                while socket.canReadLine():
                    try:
                        data = json.loads(bytes(socket.readLine()).decode("utf-8"))
                    except ValueError:
                        continue
                    if isinstance(data, list):
                        on_args([str(item) for item in data])

            socket.readyRead.connect(read)
            socket.disconnected.connect(socket.deleteLater)
            read()

        self.server.newConnection.connect(connected)
        self.server.listen(self.name)

    def release(self) -> None:
        if self.server is not None:
            self.server.close()
            self.server = None
        self.lock.unlock()
