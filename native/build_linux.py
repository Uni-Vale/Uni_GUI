#!/usr/bin/env python3
"""uniwindow (Window & Tray) - сборка под Linux (Wayland/X11): GCC или Clang + Qt 6.5+.

    python3 build_linux.py                        # найти или скачать Qt, собрать, положить в dist/
    python3 build_linux.py --qt-dir ~/Qt/6.8.2/gcc_64 --tests --clean
    python3 build_linux.py --check-only
"""

from __future__ import annotations

import os
import shutil
import sys
import time
from pathlib import Path

import build_common as common
from build_common import BuildError, ok, run, step, warn
from deps_bootstrap import qt_has_wayland

PACKAGES_HINT = ("Debian/Ubuntu: sudo apt install build-essential cmake ninja-build libgl-dev "
                 "libegl-dev libxkbcommon-dev\n"
                 "       Fedora: sudo dnf install gcc-c++ cmake ninja-build mesa-libGL-devel "
                 "mesa-libEGL-devel libxkbcommon-devel\n"
                 "       Arch: sudo pacman -S base-devel cmake ninja mesa libxkbcommon")


def main(argv: list[str]) -> int:
    args = common.parse(common.parser("Build uniwindow for Linux."), argv)
    if not sys.platform.startswith("linux"):
        raise BuildError("this script is for Linux; use build_windows.py on Windows")
    started = time.time()
    print(common.paint("uniwindow - Linux build", "1;32"))

    step(1, "Checking the toolchain")
    compiler = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")
    cmake = shutil.which("cmake")
    if not compiler or not cmake:
        raise BuildError(f"C++ compiler or CMake not found. Install:\n       {PACKAGES_HINT}")
    ok(f"compiler: {compiler}")
    ok(f"CMake {common.check_cmake(Path(cmake))}")
    generator = ["-G", "Ninja"] if shutil.which("ninja") else []
    ok("generator: " + ("Ninja" if generator else "CMake default (install ninja-build for faster builds)"))

    step(2, "Locating Qt")
    qt = common.locate_qt(args)
    if qt is not None and not qt_has_wayland(qt):
        warn("this Qt has no Wayland platform plugin: programs will run through XWayland only "
             "(install the qt6-wayland package)")
    if args.check_only:
        print(common.paint("\nChecks passed.", "1;32"))
        return 0

    step(3, "Configuring")
    if args.clean:
        common.clean(args.build_dir)
    # ранее выбранный генератор менять нельзя
    if (args.build_dir / "CMakeCache.txt").is_file():
        generator = []
    try:
        run([cmake, "-S", common.ROOT, "-B", args.build_dir, *generator,
             "-DCMAKE_INSTALL_RPATH_USE_LINK_PATH=ON", *common.cmake_options(args, qt)])
    except BuildError as error:
        raise BuildError(f"{error}\n       Missing development packages?\n       {PACKAGES_HINT}") from error

    step(4, f"Building ({args.config})")
    run([cmake, "--build", args.build_dir, "--parallel", args.jobs])

    if args.tests:
        step(5, "Running tests")
        run([Path(cmake).with_name("ctest"), "--test-dir", args.build_dir, "--output-on-failure"])

    if not args.no_deploy:
        step(6, f"Installing to {args.dist_dir}")
        common.prepare_dist(args.dist_dir)
        run([cmake, "--install", args.build_dir, "--prefix", args.dist_dir])
        ok("programs use the Qt they were built with: " + str(qt))

    print()
    print(common.paint("Build finished", "1;32") + f" in {time.time() - started:.1f}s")
    if not args.no_deploy:
        for name in common.built_examples(args):
            print(f"Run: {args.dist_dir / name}")
    return 0


if __name__ == "__main__":
    common.entry(main)
