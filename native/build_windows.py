#!/usr/bin/env python3
"""uniwindow (Window & Tray) - сборка под Windows x64: MSVC + Qt 6.5+.

    python build_windows.py                       # найти или скачать Qt, собрать, положить в dist\\
    python build_windows.py --qt-dir C:\\Qt\\6.8.2\\msvc2022_64 --tests --clean
    python build_windows.py --check-only
"""

from __future__ import annotations

import os
import re
import shutil
import sys
import time
from pathlib import Path

import build_common as common
from build_common import BuildError, ok, output, run, step, warn


def program_files(x86: bool = False) -> Path:
    name, default = (("ProgramFiles(x86)", r"C:\Program Files (x86)") if x86
                     else ("ProgramFiles", r"C:\Program Files"))
    return Path(os.environ.get(name, default))


def visual_studio() -> tuple[Path, str]:
    tail = Path("Microsoft Visual Studio") / "Installer" / "vswhere.exe"
    vswhere = next((p for p in (program_files(True) / tail, program_files() / tail) if p.is_file()), None)
    hint = "Install Visual Studio 2022+ with the 'Desktop development with C++' workload."
    if vswhere is None:
        raise BuildError(f"vswhere.exe not found. {hint}")
    query = [vswhere, "-latest", "-products", "*", "-property"]
    path = output(query + ["installationPath"]).strip()
    if not path:
        raise BuildError(f"Visual Studio not found. {hint}")
    if not list(Path(path).glob("VC/Tools/MSVC/*/bin/Hostx64/x64/cl.exe")):
        raise BuildError(f"MSVC C++ tools are missing in {path}. {hint}")
    return Path(path), output(query + ["installationVersion"]).strip()


def find_cmake(vs: Path) -> Path:
    candidates = [shutil.which("cmake"),
                  vs / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe",
                  program_files() / "CMake/bin/cmake.exe"]
    for candidate in candidates:
        if candidate and Path(candidate).is_file():
            return Path(candidate)
    raise BuildError("cmake.exe not found. Install CMake 3.21+ or the 'C++ CMake tools' component.")


def detect_generator(cmake: Path, vs_version: str) -> str:
    text = output([cmake, "--help"])
    match = re.match(r"(\d+)\.", vs_version)
    if match and int(match.group(1)) >= 18 and "Visual Studio 18 2026" in text:
        return "Visual Studio 18 2026"
    if "Visual Studio 17 2022" in text:
        return "Visual Studio 17 2022"
    raise BuildError("this CMake has no Visual Studio 2022/2026 generator; update CMake")


def windows_sdk() -> str:
    include = program_files(True) / "Windows Kits/10/Include"
    versions = sorted(p for p in include.glob("10.*") if (p / "um/windows.h").is_file())
    if not versions:
        raise BuildError("Windows SDK not found. Add it in the Visual Studio Installer.")
    return versions[-1].name


def use_local_temp(deps: Path) -> None:
    """%TEMP% бывает недоступен для записи (перенесённый профиль, песочница, длинный путь) -
    тогда windeployqt падает с "Error creating stdout temporary file". Как и в UNI Player,
    временная папка для всех дочерних программ переносится в папку зависимостей."""
    scratch = deps / "tmp"
    try:
        scratch.mkdir(parents=True, exist_ok=True)
    except OSError as error:
        warn(f"cannot use {scratch} as the temporary directory: {error}")
        return
    os.environ["TMP"] = os.environ["TEMP"] = str(scratch)


def main(argv: list[str]) -> int:
    args = common.parse(common.parser("Build uniwindow for Windows x64 / MSVC."), argv)
    if os.name != "nt":
        raise BuildError("this script is for Windows; use build_linux.py on Linux")
    started = time.time()
    print(common.paint("uniwindow - Windows build", "1;32"))

    if not args.check_only:
        use_local_temp(args.deps_dir)

    step(1, "Checking the toolchain")
    vs, vs_version = visual_studio()
    ok(f"Visual Studio: {vs} ({vs_version})")
    ok(f"Windows SDK: {windows_sdk()}")
    cmake = find_cmake(vs)
    ok(f"CMake {common.check_cmake(cmake)}: {cmake}")
    generator = detect_generator(cmake, vs_version)
    ok(f"generator: {generator}")

    step(2, "Locating Qt")
    qt = common.locate_qt(args)
    if args.check_only:
        print(common.paint("\nChecks passed.", "1;32"))
        return 0

    step(3, "Configuring")
    if args.clean:
        common.clean(args.build_dir)
    run([cmake, "-S", common.ROOT, "-B", args.build_dir, "-G", generator, "-A", "x64",
         *common.cmake_options(args, qt)])

    step(4, f"Building ({args.config})")
    run([cmake, "--build", args.build_dir, "--config", args.config, "--parallel", args.jobs])

    if args.tests:
        step(5, "Running tests")
        env = dict(os.environ, PATH=f"{qt / 'bin'};{os.environ.get('PATH', '')}")
        run([cmake.with_name("ctest.exe"), "--test-dir", args.build_dir, "-C", args.config,
             "--output-on-failure"], env=env)

    if not args.no_deploy:
        step(6, f"Deploying to {args.dist_dir}")
        common.prepare_dist(args.dist_dir)
        run([cmake, "--install", args.build_dir, "--config", args.config, "--prefix", args.dist_dir])
        deploy = [qt / "bin" / "windeployqt.exe", f"--{args.config.lower()}", "--no-translations",
                  "--compiler-runtime", "--dir", args.dist_dir]
        for name in common.built_examples(args):
            qml = [] if name == "tray_only" else ["--qmldir", common.QML_DIR,
                                                  "--qmldir", common.ROOT / "examples"]
            run(deploy + qml + [args.dist_dir / f"{name}.exe"])
        ok(f"deployed: {len(list(args.dist_dir.rglob('*.dll')))} DLLs")

    print()
    print(common.paint("Build finished", "1;32") + f" in {time.time() - started:.1f}s")
    if not args.no_deploy:
        for name in common.built_examples(args):
            print(f"Run: {args.dist_dir / (name + '.exe')}")
    return 0


if __name__ == "__main__":
    common.entry(main)
