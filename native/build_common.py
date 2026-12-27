"""Общая часть build_windows.py и build_linux.py (только стандартная библиотека)."""

from __future__ import annotations

import argparse
import locale
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from deps_bootstrap import (DEFAULT_QT_VERSION, ensure_qt, find_qt, qt_missing_modules,
                            qt_version_string)

ROOT = Path(__file__).resolve().parent
QML_DIR = ROOT.parent / "uniwindow" / "qml"          # QML общий с Python-версией
EXAMPLES = ("demo", "demo_qml", "gallery", "tray_only", "tray_window")
DIST_MARKER = ".uniwindow-dist"
ANSI = sys.stdout.isatty() and os.environ.get("NO_COLOR") is None
ENCODING = locale.getpreferredencoding(False) or "utf-8"


class BuildError(RuntimeError):
    pass


def paint(text: str, code: str) -> str:
    return f"\033[{code}m{text}\033[0m" if ANSI else text


def step(no: int, text: str) -> None:
    print(f"\n{paint(f'== {no}. {text}', '1;36')}", flush=True)


def ok(text: str) -> None:
    print(f"   {paint('OK', '1;32')}  {text}", flush=True)


def warn(text: str) -> None:
    print(f"   {paint('WARN', '1;33')}  {text}", flush=True)


def configure_streams() -> None:
    """Русские сообщения MSVC/CMake должны печататься и в консоли cp866."""
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(encoding="utf-8", errors="replace")
        except Exception:
            pass


def output(cmd: list) -> str:
    try:
        proc = subprocess.run([str(c) for c in cmd], capture_output=True, text=True,
                              encoding=ENCODING, errors="replace")
    except OSError as error:
        raise BuildError(f"cannot run {cmd[0]}: {error}") from error
    if proc.returncode != 0:
        raise BuildError(f"command failed ({proc.returncode}): {cmd[0]}\n{proc.stderr.strip()[-2000:]}")
    return proc.stdout


def run(cmd: list, env: dict | None = None) -> None:
    """Долгая команда: вывод идёт сразу."""
    cmd = [str(c) for c in cmd]
    print("   $ " + " ".join(cmd), flush=True)
    try:
        code = subprocess.run(cmd, env=env).returncode
    except OSError as error:
        raise BuildError(f"cannot run {cmd[0]}: {error}") from error
    if code != 0:
        raise BuildError(f"command failed ({code}): {' '.join(cmd)}")


def check_cmake(cmake: Path) -> str:
    match = re.search(r"cmake version (\d+)\.(\d+)\.(\d+)", output([cmake, "--version"]))
    if not match:
        raise BuildError(f"cannot parse '{cmake} --version'")
    version = tuple(int(part) for part in match.groups())
    text = ".".join(match.groups())
    if version < (3, 21, 0):
        raise BuildError(f"CMake {text} is too old, 3.21+ is required")
    return text


def parser(description: str) -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description=description,
                                formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    p.add_argument("--qt-dir", type=Path, help="Qt 6.5+ installation (auto-detected when omitted)")
    p.add_argument("--qt-version", default=DEFAULT_QT_VERSION,
                   help="Qt version to download when no usable Qt is installed")
    p.add_argument("--qt-mirror", help="Qt repository mirror base URL")
    p.add_argument("--no-download", action="store_true", help="never download anything")
    p.add_argument("--deps-dir", type=Path, default=ROOT / ".deps", help="downloaded dependencies")
    p.add_argument("--build-dir", type=Path, default=ROOT / "build", help="CMake build tree")
    p.add_argument("--dist-dir", type=Path, default=ROOT / "dist", help="folder with the result")
    p.add_argument("--config", choices=("Release", "Debug"), default="Release")
    p.add_argument("--tray-only", action="store_true", help="build only the tray library (no Qt Quick)")
    p.add_argument("--tests", action="store_true", help="also build and run the tests")
    p.add_argument("--clean", action="store_true", help="delete the build tree first")
    p.add_argument("--no-deploy", action="store_true", help="build only, skip dist/")
    p.add_argument("--check-only", action="store_true", help="check the tools and exit")
    p.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4)
    return p


def parse(p: argparse.ArgumentParser, argv: list[str]) -> argparse.Namespace:
    args = p.parse_args(argv)
    if args.tests and args.tray_only:
        p.error("--tests needs the window library, drop --tray-only")
    for name in ("qt_dir", "deps_dir", "build_dir", "dist_dir"):
        value = getattr(args, name)
        if value is not None:
            setattr(args, name, value.expanduser().resolve())
    if not args.tray_only and not (QML_DIR / "UniKit" / "UniShell.qml").is_file():
        raise BuildError(f"UniKit QML not found in {QML_DIR}: keep native/ next to uniwindow/")
    return args


def locate_qt(args: argparse.Namespace) -> Path | None:
    """None - только для --check-only, когда Qt ещё предстоит скачать."""
    if args.check_only and args.qt_dir is None:
        qt = find_qt(args.deps_dir)
        if qt is None:
            warn(f"Qt is not installed; a build downloads Qt {args.qt_version} into {args.deps_dir / 'qt'}")
            return None
    else:
        qt = ensure_qt(args.deps_dir, version=args.qt_version, explicit=args.qt_dir,
                       allow_download=not (args.no_download or args.check_only),
                       mirror=args.qt_mirror)
    missing = qt_missing_modules(qt)
    if missing:
        raise BuildError("Qt is missing required modules: " + ", ".join(missing))
    ok(f"Qt {qt_version_string(qt)}: {qt}")
    return qt


def clean(build: Path) -> None:
    if not build.exists():
        return
    if not (build / "CMakeCache.txt").is_file():
        raise BuildError(f"--clean: {build} is not a CMake build tree, not deleting it")
    shutil.rmtree(build)


def prepare_dist(dist: Path) -> None:
    """Очищает только папку, созданную этими скриптами, или пустую."""
    if dist.exists():
        if not (dist / DIST_MARKER).is_file() and any(dist.iterdir()):
            raise BuildError(f"{dist} is not empty and was not created by this script")
        shutil.rmtree(dist)
    dist.mkdir(parents=True)
    (dist / DIST_MARKER).touch()


def cmake_options(args: argparse.Namespace, qt: Path) -> list[str]:
    return [f"-DCMAKE_PREFIX_PATH={qt}",
            f"-DCMAKE_BUILD_TYPE={args.config}",
            f"-DUNI_BUILD_WINDOW={'OFF' if args.tray_only else 'ON'}",
            "-DUNI_BUILD_EXAMPLES=ON",
            f"-DUNI_BUILD_TESTS={'ON' if args.tests else 'OFF'}"]


def built_examples(args: argparse.Namespace) -> tuple[str, ...]:
    return ("tray_only",) if args.tray_only else EXAMPLES


def entry(main) -> None:
    """Запуск main с понятными сообщениями об ошибках."""
    from deps_bootstrap import BootstrapError
    configure_streams()
    try:
        sys.exit(main(sys.argv[1:]))
    except (BuildError, BootstrapError) as error:
        print(f"\n{paint('ERROR:', '1;31')} {error}")
        hint = getattr(error, "hint", None)
        if hint:
            print(f"       {hint}")
        sys.exit(1)
    except KeyboardInterrupt:
        print("\ninterrupted")
        sys.exit(130)
