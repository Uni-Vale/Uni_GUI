"""Что реально происходит с графическим конвейером."""
from __future__ import annotations

import platform
import sys
from typing import Any

import PySide6
from PySide6.QtCore import qVersion

_VENDORS = {0x10DE: "NVIDIA", 0x1002: "AMD", 0x8086: "Intel", 0x1414: "Microsoft", 0x5143: "Qualcomm",
            0x106B: "Apple", 0x10005: "Mesa"}


def collect(app: Any) -> dict[str, Any]:
    graphics, window = app.graphics, app._window
    info: dict[str, Any] = {
        # выбор бэкенда
        "requested": graphics.requested, "selected": graphics.backend, "candidates": list(graphics.chain),
        "fallback": graphics.is_fallback, "attempt": graphics.attempt, "notes": list(graphics.notes),
        # заполняется после первого кадра
        "ready": False, "api": None, "gpu": None, "gpu_vendor": None, "gpu_vendor_id": None,
        "gpu_device_id": None, "gpu_type": None, "software": graphics.backend == "software",
        # окружение
        "os": platform.platform(), "python": sys.version.split()[0], "qt": qVersion(),
        "pyside": PySide6.__version__, "qpa": app.qt.platformName(),
        "screen": None, "scale": None, "refresh_hz": None,
        "alpha_bits": None, "blur": None, "native_frame": False,
    }
    if window is None:
        return info
    screen = window.screen()
    if screen is not None:
        size = screen.size()
        info.update(screen=f"{size.width()}x{size.height()}", scale=window.devicePixelRatio(),
                    refresh_hz=round(screen.refreshRate(), 1))
    info.update(alpha_bits=window.format().alphaBufferSize(), blur=app._blur.mode,
                native_frame=app._native_frame, ready=app._first_frame)
    api = window.rendererInterface().graphicsApi()
    info["api"] = str(getattr(api, "name", api)).replace("Rhi", "")
    rhi = None if info["software"] else window.rhi()
    if rhi is not None:
        driver = rhi.driverInfo()
        name = driver.deviceName
        kind = driver.deviceType
        info.update(api=rhi.backendName(),
                    gpu=bytes(name).decode("utf-8", "replace") if not isinstance(name, str) else name,
                    gpu_vendor_id=int(driver.vendorId), gpu_device_id=int(driver.deviceId),
                    gpu_vendor=_VENDORS.get(int(driver.vendorId)),
                    gpu_type=str(getattr(kind, "name", kind)).replace("Device", "").lower())
    if info["gpu"] and not info["gpu_vendor"]:        # OpenGL часто не сообщает vendorId
        lower = info["gpu"].lower()
        for marker, vendor in (("nvidia", "NVIDIA"), ("geforce", "NVIDIA"), ("radeon", "AMD"),
                               ("amd", "AMD"), ("intel", "Intel"), ("llvmpipe", "Mesa")):
            if marker in lower:
                info["gpu_vendor"] = vendor
                break
    return info
