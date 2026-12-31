"""Native window effects: transparency and compositor blur.

Qt windows are translucent by themselves (the QML root paints with alpha).

* Windows: **no system backdrop at all** (no acrylic / mica / accent blur).
  The glass look is drawn entirely inside the app (translucent surface plus
  blurred artwork), so it behaves the same on every machine.  Only the border
  / corner attributes that keep the alpha surface clean are set.
* KDE/X11: set the ``_KDE_NET_WM_BLUR_BEHIND_REGION`` window property.
* Wayland: no standard client-side "blur behind" protocol; the in-app blur is
  used and compositor blur rules still work.

The UI's "background blur" switch controls the in-app blurred artwork.
"""

from __future__ import annotations

import ctypes
import logging
import os
import sys
from dataclasses import dataclass

from PySide6.QtCore import QRectF, Qt
from PySide6.QtGui import QColor, QPainterPath, QRegion
from PySide6.QtQuick import QQuickWindow

log = logging.getLogger(__name__)

# Keep this in sync with Theme.radiusLarge in QML.  The native window region
# and the QML background mask intentionally use one radius so DWM/accent blur
# cannot paint a differently-rounded rectangle behind the glass surface.
WINDOW_CORNER_RADIUS = 24


def rounded_region(width: float, height: float, radius: float = WINDOW_CORNER_RADIUS) -> QRegion:
    """A QRegion with the same rounded geometry as the QML glass surface."""
    width = max(1.0, float(width))
    height = max(1.0, float(height))
    effective = max(0.0, min(float(radius), min(width, height) / 2.0))
    path = QPainterPath()
    path.addRoundedRect(QRectF(0.0, 0.0, width, height), effective, effective)
    return QRegion(path.toFillPolygon().toPolygon())


def apply_window_rounding(
    window: QQuickWindow,
    radius: float = WINDOW_CORNER_RADIUS,
) -> bool:
    """Clip the native window to the same rounded rect as the QML surface.

    ``QWindow.setMask`` maps to ``SetWindowRgn`` on Windows and the X11 shape
    extension on Linux.  Wayland has no client-side window-region protocol, so
    it may be ignored there; in that case the compositor already sees the
    rounded alpha surface produced by the QML OpacityMask.
    """
    if os.environ.get("UNIWINDOW_NO_WINDOW_MASK", "0").strip() in ("1", "true", "yes"):
        return False
    if sys.platform.startswith("win") and not _env_flag("UNIWINDOW_WINDOW_MASK"):
        # On Windows the window is a per-pixel-alpha surface and the QML glass
        # is already rounded and anti-aliased.  A SetWindowRgn mask on top of
        # it only adds aliased edges (and is not applied to the DWM backdrop),
        # so make sure no stale region is left on the window.
        try:
            window.setMask(QRegion())
        except Exception:
            log.debug("Could not clear native window mask", exc_info=True)
        return False
    try:
        width = window.width()
        height = window.height()
        if width <= 0 or height <= 0:
            return False
        window.setMask(rounded_region(width, height, radius))
        log.debug("Native window mask set to %dx%d radius %.1f", width, height, radius)
        return True
    except Exception:
        log.debug("Could not apply native window mask", exc_info=True)
        return False


def _env_flag(name: str) -> bool:
    return os.environ.get(name, "0").strip().lower() in ("1", "true", "yes", "on")


@dataclass(slots=True)
class BlurResult:
    native: bool
    mode: str
    message: str


class _MARGINS(ctypes.Structure):
    _fields_ = [("cxLeftWidth", ctypes.c_int), ("cxRightWidth", ctypes.c_int), ("cyTopHeight", ctypes.c_int), ("cyBottomHeight", ctypes.c_int)]


_REDIRECTION_ENV = "QT_QPA_DISABLE_REDIRECTION_SURFACE"
_REDIRECTION_MARK = "UNIWINDOW_NO_REDIRECTION"     # we set it, not the user
_D3D_BACKENDS = ("d3d11", "d3d12")


def configure_redirection_surface(backend: str, platform: str = sys.platform) -> None:
    """Create the Direct3D window without a GDI surface underneath it.

    Direct3D reaches the screen through DirectComposition, on top of the
    window's redirection bitmap.  Windows paints a classic frame and title
    into that bitmap (on every title change, for one), and a translucent
    window shows it from below.  Without the bitmap there is nowhere to paint.
    OpenGL and the software renderer draw *into* it, so they keep theirs.

    Must run before QGuiApplication is created.
    """
    if os.environ.pop(_REDIRECTION_MARK, None):        # inherited by a relaunch
        os.environ.pop(_REDIRECTION_ENV, None)
    if platform.startswith("win") and backend in _D3D_BACKENDS and _REDIRECTION_ENV not in os.environ:
        os.environ[_REDIRECTION_ENV] = "1"
        os.environ[_REDIRECTION_MARK] = "1"


def prepare_window(window: QQuickWindow, title: str) -> None:
    """Set frameless/translucent flags *before* the window is shown."""
    try:
        window.setFlags(Qt.WindowType.Window | Qt.WindowType.FramelessWindowHint)
        # QQuickWindow has no QWidget attributes.  A transparent clear colour
        # plus the QML root's transparent background produces an alpha surface
        # on both Windows and Wayland.
        window.setColor(QColor(0, 0, 0, 0))
        # Ask for an alpha-capable surface explicitly instead of relying on
        # the clear colour alone (must happen before the window is shown).
        fmt = window.format()
        fmt.setAlphaBufferSize(8)
        window.setFormat(fmt)
        window.setTitle(title)
    except Exception:
        log.exception("Could not configure transparent frameless window")


def apply_native_blur(window: QQuickWindow) -> BlurResult:
    """Request blur behind the (already created) native window."""
    if os.environ.get("UNIWINDOW_NO_NATIVE_BLUR", "0").strip() in ("1", "true", "yes"):
        return BlurResult(False, "in-app", "Нативный blur отключён диагностической переменной.")
    if sys.platform.startswith("win"):
        return _apply_windows_blur(window)
    if sys.platform.startswith("linux"):
        return _apply_linux_blur(window)
    return BlurResult(False, "in-app", "Системный blur на этой платформе не поддерживается; используется внутренний blur.")


def _apply_windows_blur(window: QQuickWindow) -> BlurResult:
    """Clean-alpha window attributes only; no DWM backdrop is ever requested."""
    try:
        hwnd = int(window.winId())
    except Exception:
        log.debug("Native window handle not available yet", exc_info=True)
        return BlurResult(False, "in-app", "Не удалось получить HWND окна; используется внутренний blur.")
    if not hwnd:
        return BlurResult(False, "in-app", "HWND окна недоступен; используется внутренний blur.")

    try:
        dwmapi = ctypes.WinDLL("dwmapi", use_last_error=True)
    except OSError:
        return BlurResult(False, "in-app", "Внутренний blur (системный не используется).")

    def set_attr(attribute: int, value: int, unsigned: bool = False) -> None:
        try:
            v = ctypes.c_uint(value) if unsigned else ctypes.c_int(value)
            dwmapi.DwmSetWindowAttribute(ctypes.c_void_p(hwnd), ctypes.c_uint(attribute), ctypes.byref(v), ctypes.sizeof(v))
        except Exception:
            pass  # optional, ignored on older Windows builds

    set_attr(20, 1)  # DWMWA_USE_IMMERSIVE_DARK_MODE
    # DWMWA_WINDOW_CORNER_PREFERENCE = DWMWCP_DONOTROUND: the rounded shape
    # comes from the QML surface's alpha channel.
    set_attr(33, 1)
    # DWMWA_BORDER_COLOR = DWMWA_COLOR_NONE: no 1 px rectangular frame.
    set_attr(34, 0xFFFFFFFE, unsigned=True)
    return BlurResult(False, "in-app", "Внутренний blur (системный не используется).")


def log_window_diagnostics(window: QQuickWindow) -> None:
    """One log block that explains a missing-transparency report.

    Compare these lines between a machine where the window is translucent and
    one where it is not.
    """
    try:
        fmt = window.format()
        log.info(
            "Window: alphaBuffer=%d hasAlpha=%s color=%s flags=%s",
            fmt.alphaBufferSize(), fmt.hasAlpha(), window.color().name(QColor.NameFormat.HexArgb), int(window.flags()),
        )
        if sys.platform.startswith("win"):
            hwnd = int(window.winId())
            _user32, get_long, _set_long = _win_style_api()
            style = int(get_long(ctypes.c_void_p(hwnd), _GWL_STYLE)) & 0xFFFFFFFF
            exstyle = int(get_long(ctypes.c_void_p(hwnd), _GWL_EXSTYLE)) & 0xFFFFFFFF
            enabled = ctypes.c_int(0)
            try:
                ctypes.WinDLL("dwmapi").DwmIsCompositionEnabled(ctypes.byref(enabled))
            except Exception:
                pass
            log.info(
                "Window (Windows build %s): style=%#010x exstyle=%#010x dwm_composition=%s native_frame=%s",
                getattr(sys.getwindowsversion(), "build", "?"), style, exstyle, bool(enabled.value),
                os.environ.get("UNIWINDOW_NATIVE_FRAME", "1"),
            )
    except Exception:
        log.debug("Window diagnostics failed", exc_info=True)


def _apply_linux_blur(window: QQuickWindow) -> BlurResult:
    session = os.environ.get("XDG_SESSION_TYPE", "").lower()
    desktop = os.environ.get("XDG_CURRENT_DESKTOP", "").lower()
    if session == "wayland" or os.environ.get("WAYLAND_DISPLAY"):
        # Blur behind is compositor policy on Wayland (KWin window rules,
        # some compositor-specific protocols).  Clients cannot rely on it.
        log.info(
            "Wayland session: client-side blur request is not standardized; "
            "using in-app blur (compositor=%s)",
            desktop or "unknown",
        )
        return BlurResult(
            False,
            "in-app",
            "Wayland не предоставляет стандартного запроса blur; используется GPU-blur внутри окна.",
        )

    if "kde" not in desktop and "plasma" not in desktop:
        log.info("Compositor %r does not expose a supported blur property", desktop or "unknown")
        return BlurResult(False, "in-app", "Композитор не поддерживает запрос blur; используется внутренний blur.")

    # KDE/X11: _KDE_NET_WM_BLUR_BEHIND_REGION with the full window rectangle.
    try:
        return _apply_kwin_x11_blur(window)
    except Exception:
        log.debug("KWin X11 blur request failed", exc_info=True)
        return BlurResult(False, "in-app", "Не удалось запросить blur у KWin; используется внутренний blur.")


def _apply_kwin_x11_blur(window: QQuickWindow) -> BlurResult:
    libx11 = ctypes.CDLL("libX11.so.6")
    libx11.XOpenDisplay.argtypes = [ctypes.c_char_p]
    libx11.XOpenDisplay.restype = ctypes.c_void_p
    libx11.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
    libx11.XInternAtom.restype = ctypes.c_ulong
    libx11.XChangeProperty.argtypes = [
        ctypes.c_void_p,
        ctypes.c_ulong,
        ctypes.c_ulong,
        ctypes.c_ulong,
        ctypes.c_int,
        ctypes.c_int,
        ctypes.c_void_p,
        ctypes.c_int,
    ]
    libx11.XFlush.argtypes = [ctypes.c_void_p]
    libx11.XCloseDisplay.argtypes = [ctypes.c_void_p]

    display = libx11.XOpenDisplay(None)
    if not display:
        return BlurResult(False, "in-app", "X11 display недоступен; внутренний blur.")
    try:
        hwnd = int(window.winId())
        atom = libx11.XInternAtom(display, b"_KDE_NET_WM_BLUR_BEHIND_REGION", 0)
        card = libx11.XInternAtom(display, b"CARDINAL", 0)
        width = max(1, int(window.width()))
        height = max(1, int(window.height()))
        # Send the rounded region, not the full rectangle, so the blur does
        # not leak into the transparent corners.  A region is an array of
        # x/y/w/h CARDINAL quadruples.
        region = rounded_region(width, height)
        rectangles = list(region)
        values = (ctypes.c_uint32 * (len(rectangles) * 4))()
        for index, rect in enumerate(rectangles):
            values[index * 4 + 0] = max(0, int(rect.x()))
            values[index * 4 + 1] = max(0, int(rect.y()))
            values[index * 4 + 2] = max(1, int(rect.width()))
            values[index * 4 + 3] = max(1, int(rect.height()))
        libx11.XChangeProperty(
            display,
            hwnd,
            atom,
            card,
            32,
            0,
            ctypes.byref(values),
            len(rectangles) * 4,
        )
        libx11.XFlush(display)
        log.info(
            "Requested KWin blur region via _KDE_NET_WM_BLUR_BEHIND_REGION (%d rects)",
            len(rectangles),
        )
        return BlurResult(True, "kwin-x11", "KWin blur запрошен для X11-окна.")
    finally:
        libx11.XCloseDisplay(display)


def set_window_opacity(window: QQuickWindow, opacity: float) -> None:
    """Set overall window opacity where the platform supports it.

    The QML glass surface also uses alpha, so transparency remains visible on
    Wayland compositors that ignore ``QWindow.opacity``.
    """
    value = max(0.2, min(1.0, float(opacity)))
    try:
        window.setOpacity(value)
    except Exception:
        log.debug("Native window opacity is unsupported", exc_info=True)


# ---------------------------------------------------------------------------
# Windows: native animations and window management for the frameless window
# ---------------------------------------------------------------------------
#
# DWM animates minimize / maximize / restore, and Windows offers snapping and
# Win+arrows, only for windows with a caption and a sizing frame.  A plain Qt
# frameless window is a bare WS_POPUP.  So the style bits are added, and the
# frame they imply is kept from ever being drawn - a per-pixel-alpha window
# would show it through:
#   * no WS_SYSMENU, so there are no system buttons or icon;
#   * DWM non-client rendering is switched off;
#   * the non-client messages are answered here, and the client area is the
#     whole window.

_GWL_STYLE = -16
_GWL_EXSTYLE = -20
_WS_CAPTION = 0x00C00000
_WS_SYSMENU = 0x00080000
_WS_THICKFRAME = 0x00040000
_WS_MINIMIZEBOX = 0x00020000
_WS_MAXIMIZEBOX = 0x00010000
_WM_NCCALCSIZE = 0x0083
_WM_NCPAINT = 0x0085
_WM_NCACTIVATE = 0x0086
_WM_NCUAHDRAWCAPTION = 0x00AE
_WM_NCUAHDRAWFRAME = 0x00AF
_WM_ACTIVATE = 0x0006
_WM_SYSCOMMAND = 0x0112
_SC_MINIMIZE = 0xF020
_SC_RESTORE = 0xF120
_DWMWA_NCRENDERING_POLICY = 2
_DWMNCRP_DISABLED = 1
_SWP_FLAGS = 0x0002 | 0x0001 | 0x0004 | 0x0010 | 0x0020  # NOMOVE|NOSIZE|NOZORDER|NOACTIVATE|FRAMECHANGED

_native_frame_filter = None  # keeps the Python filter object alive
_frame_reapply = None
_frame_allow = {"thickframe": True, "maximize": True, "minimize": True}


def set_frame_features(*, thickframe: bool, maximize: bool, minimize: bool) -> None:
    """Which Windows frame abilities (snap, Win+arrows) stay enabled."""
    _frame_allow.update(thickframe=thickframe, maximize=maximize, minimize=minimize)
    if _frame_reapply is not None:
        _frame_reapply()


def ensure_frame_style() -> None:
    """Put the frame style back if something dropped it: without it Windows does
    not animate the next minimize / restore."""
    if _frame_reapply is not None:
        _frame_reapply()


def _win_style_api():
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    get_long = getattr(user32, "GetWindowLongPtrW", None) or user32.GetWindowLongW
    set_long = getattr(user32, "SetWindowLongPtrW", None) or user32.SetWindowLongW
    get_long.argtypes = [ctypes.c_void_p, ctypes.c_int]
    get_long.restype = ctypes.c_ssize_t
    set_long.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_ssize_t]
    set_long.restype = ctypes.c_ssize_t
    user32.SetWindowPos.argtypes = [
        ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int,
        ctypes.c_int, ctypes.c_int, ctypes.c_uint,
    ]
    user32.SetWindowPos.restype = ctypes.c_int
    return user32, get_long, set_long


def frame_style(style: int) -> int:
    """Caption and sizing frame for Windows, no system menu (so no buttons)."""
    bits = 0
    for name, bit in (("thickframe", _WS_THICKFRAME), ("maximize", _WS_MAXIMIZEBOX), ("minimize", _WS_MINIMIZEBOX)):
        if _frame_allow[name]:
            bits |= bit
    style &= ~(_WS_THICKFRAME | _WS_MAXIMIZEBOX | _WS_MINIMIZEBOX | _WS_SYSMENU)
    return style | _WS_CAPTION | bits


def _apply_frame_style(hwnd: int) -> None:
    user32, get_long, set_long = _win_style_api()
    handle = ctypes.c_void_p(hwnd)
    try:
        policy = ctypes.c_int(_DWMNCRP_DISABLED)
        ctypes.WinDLL("dwmapi").DwmSetWindowAttribute(
            handle, _DWMWA_NCRENDERING_POLICY, ctypes.byref(policy), ctypes.sizeof(policy))
    except Exception:
        log.debug("Could not disable non-client rendering", exc_info=True)
    style = int(get_long(handle, _GWL_STYLE))
    wanted = frame_style(style)
    if wanted != style:
        log.debug("Frame style was 0x%08x, restoring 0x%08x", style & 0xFFFFFFFF, wanted & 0xFFFFFFFF)
        set_long(handle, _GWL_STYLE, wanted)
        user32.SetWindowPos(handle, None, 0, 0, 0, 0, _SWP_FLAGS)


def _set_frame_margins(window: QQuickWindow, hwnd: int) -> None:
    """Qt derives frame margins from the style; tell it the frame is empty."""
    from ctypes import wintypes

    from PySide6.QtCore import QMargins

    try:
        user32 = ctypes.WinDLL("user32")
        _u, get_long, _s = _win_style_api()
        rect = wintypes.RECT(0, 0, 0, 0)
        user32.AdjustWindowRectEx(
            ctypes.byref(rect), ctypes.c_uint(get_long(ctypes.c_void_p(hwnd), _GWL_STYLE) & 0xFFFFFFFF),
            False, ctypes.c_uint(get_long(ctypes.c_void_p(hwnd), _GWL_EXSTYLE) & 0xFFFFFFFF))
        window.setProperty("_q_windowsCustomMargins",
                           QMargins(rect.left, rect.top, -rect.right, -rect.bottom))
    except Exception:
        log.debug("Could not set custom frame margins", exc_info=True)


def _fit_maximized(hwnd: int, address: int) -> None:
    """A maximized framed window overhangs the screen: clip to the work area."""
    from ctypes import wintypes

    class _MonitorInfo(ctypes.Structure):
        _fields_ = [("cbSize", wintypes.DWORD), ("rcMonitor", wintypes.RECT),
                    ("rcWork", wintypes.RECT), ("dwFlags", wintypes.DWORD)]

    user32 = ctypes.WinDLL("user32")
    user32.IsZoomed.argtypes = [ctypes.c_void_p]
    if not user32.IsZoomed(hwnd):
        return
    user32.MonitorFromWindow.argtypes = [ctypes.c_void_p, wintypes.DWORD]
    user32.MonitorFromWindow.restype = ctypes.c_void_p
    user32.GetMonitorInfoW.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    info = _MonitorInfo(cbSize=ctypes.sizeof(_MonitorInfo))
    if user32.GetMonitorInfoW(user32.MonitorFromWindow(hwnd, 2), ctypes.byref(info)):
        # The first RECT of NCCALCSIZE_PARAMS becomes the client area.
        ctypes.memmove(address, ctypes.byref(info.rcWork), ctypes.sizeof(wintypes.RECT))


def enable_native_frame_animations(window: QQuickWindow, app, backend: str) -> bool:
    """Native minimize / maximize animations and snapping, without a frame.

    Disable with ``UNIWINDOW_NATIVE_FRAME=0`` if it misbehaves on some setup.
    """
    global _native_frame_filter, _frame_reapply
    if not sys.platform.startswith("win"):
        return False
    if os.environ.get("UNIWINDOW_NATIVE_FRAME", "1").strip().lower() in ("0", "false", "no"):
        return False
    if backend not in _D3D_BACKENDS:
        log.info("Native window animations are off with the %s renderer", backend)
        return False
    try:
        from ctypes import wintypes

        from PySide6.QtCore import QAbstractNativeEventFilter, QTimer

        hwnd = int(window.winId())
        if not hwnd:
            return False

        class _FrameFilter(QAbstractNativeEventFilter):
            def __init__(self, target: int) -> None:
                super().__init__()
                self._target = target

            def nativeEventFilter(self, event_type, message):  # noqa: N802 - Qt API
                try:
                    if bytes(event_type) != b"windows_generic_MSG":
                        return False, 0
                    msg = wintypes.MSG.from_address(int(message))
                    if (msg.hwnd or 0) != self._target:
                        return False, 0
                    if msg.message == _WM_ACTIVATE or (
                            msg.message == _WM_SYSCOMMAND and (msg.wParam & 0xFFF0) in (_SC_MINIMIZE, _SC_RESTORE)):
                        ensure_frame_style()    # then let Windows carry on
                        return False, 0
                    if msg.message == _WM_NCCALCSIZE:
                        if msg.wParam:
                            _fit_maximized(self._target, msg.lParam)
                        return True, 0          # client area == whole window
                    if msg.message == _WM_NCACTIVATE:
                        return True, 1          # activate, but paint no frame
                    if msg.message in (_WM_NCPAINT, _WM_NCUAHDRAWCAPTION, _WM_NCUAHDRAWFRAME):
                        return True, 0
                except Exception:
                    pass
                return False, 0

        _native_frame_filter = _FrameFilter(hwnd)
        app.installNativeEventFilter(_native_frame_filter)

        def _apply() -> None:
            try:
                # Full screen is Qt's own popup style: leave it alone.
                if window.windowStates() & Qt.WindowState.WindowFullScreen:
                    return
                _apply_frame_style(int(window.winId()))
                _set_frame_margins(window, int(window.winId()))
            except Exception:
                log.debug("Could not apply the frame style", exc_info=True)

        _apply()
        _frame_reapply = _apply
        # Qt rewrites the style around full screen and when it rebuilds the window.
        window.windowStateChanged.connect(lambda *_: QTimer.singleShot(0, _apply))
        window.visibleChanged.connect(lambda *_: QTimer.singleShot(0, _apply))
        log.info("Native Windows window animations enabled")
        return True
    except Exception:
        log.debug("Native frame animations unavailable", exc_info=True)
        return False
