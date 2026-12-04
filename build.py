# c:/Users/Athyx/Desktop/decs/build.py
"""Unified build and staging runner connecting engine/, cstrike/, dedicated_server/, and server_gamedll/."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
ENGINE_DIR = ROOT / "engine"
CSTRIKE_DIR = ROOT / "cstrike"
DEDICATED_DIR = ROOT / "dedicated_server"
SERVER_GAMEDLL_DIR = ROOT / "server_gamedll"
DEFAULT_DIST = ROOT / "dist"


def find_vs_install() -> Path | None:
    if os.name != "nt":
        return None
    vswhere = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / (
        r"Microsoft Visual Studio\Installer\vswhere.exe"
    )
    if not vswhere.exists():
        return None
    res = subprocess.run(
        [
            str(vswhere),
            "-prerelease",
            "-latest",
            "-products",
            "*",
            "-requires",
            "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
            "-property",
            "installationPath",
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    path = res.stdout.strip()
    return Path(path) if path else None


def load_msvc_env(vs_path: Path, arch: str) -> dict[str, str]:
    vcvars = vs_path / "VC" / "Auxiliary" / "Build" / "vcvarsall.bat"
    if not vcvars.exists():
        raise RuntimeError(f"vcvarsall.bat not found at {vcvars}")
    vcvars_arch = "x86" if arch == "x86" else "amd64"
    cmd = f'"{vcvars}" {vcvars_arch} >nul && set'
    res = subprocess.run(cmd, shell=True, capture_output=True, text=True, check=True)
    env: dict[str, str] = {}
    for line in res.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            env[k] = v
    extra_bins = [
        vs_path / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake" / "CMake" / "bin",
        vs_path / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake" / "Ninja",
    ]
    existing_extra = [str(p) for p in extra_bins if p.exists()]
    if existing_extra:
        path_key = next((k for k in env if k.upper() == "PATH"), "PATH")
        env[path_key] = os.pathsep.join(existing_extra + [env.get(path_key, "")])
    return env


def find_sdl2(cli_arg: str | None) -> Path | None:
    candidates = [
        Path(cli_arg) if cli_arg else None,
        Path(os.environ["SDL2_DIR"]) if "SDL2_DIR" in os.environ else None,
        ROOT / "deps" / "SDL2",
        ROOT / "SDL2",
    ]
    for cand in candidates:
        if cand and cand.exists():
            return cand.resolve()
    return None


def run_step(cmd: list[str], cwd: Path, env: dict[str, str], label: str) -> None:
    print(f"\n==> [{label}] {' '.join(cmd)}")
    subprocess.run(cmd, cwd=str(cwd), env=env, check=True)


def check_toolchain(arch: str, sdl2_arg: str | None) -> int:
    print("== Toolchain Check ==")
    print(f"Python : {sys.executable} ({sys.version.split()[0]})")
    vs = find_vs_install() if os.name == "nt" else None
    env = dict(os.environ)
    if vs:
        print(f"MSVC   : {vs}")
        try:
            env = load_msvc_env(vs, arch)
        except Exception as exc:
            print(f"MSVC   : failed to load vcvarsall ({exc})")
    elif os.name == "nt":
        print("MSVC   : NOT FOUND (install Visual Studio Build Tools with Desktop C++)")

    for tool in ("cmake", "ninja", "msbuild", "cl"):
        found = shutil.which(tool, path=env.get("PATH"))
        print(f"{tool:<7}: {found or 'NOT FOUND'}")

    sdl2 = find_sdl2(sdl2_arg)
    print(f"SDL2   : {sdl2 or 'NOT FOUND (pass --sdl2 <path> or place in deps/SDL2)'}")

    print("\n== Connected Components ==")
    for name, path in (
        ("engine", ENGINE_DIR),
        ("cstrike", CSTRIKE_DIR),
        ("dedicated_server", DEDICATED_DIR),
        ("server_gamedll", SERVER_GAMEDLL_DIR),
    ):
        status = "OK" if path.exists() else "MISSING"
        print(f"{name:<17}: {status} ({path})")
    return 0


def build_engine(env: dict[str, str], arch: str, config: str, dist: Path, sdl2: Path | None) -> None:
    waf = [sys.executable, str(ENGINE_DIR / "waf")]
    cfg = waf + ["configure", "-T", "debug" if config == "Debug" else "release"]
    if arch == "x64":
        cfg.append("-8")
    if os.name == "nt":
        if not sdl2:
            raise RuntimeError(
                "SDL2 dev package required for Windows engine build. Pass --sdl2 <path> or place it in deps/SDL2."
            )
        cfg.extend(["--msvc_prerelease", f"--msvc_targets={'x64' if arch == 'x64' else 'x86'}", f"--sdl2={sdl2}"])
    run_step(cfg, ENGINE_DIR, env, "engine:configure")
    run_step(waf + ["build"], ENGINE_DIR, env, "engine:build")
    run_step(waf + ["install", f"--destdir={dist}"], ENGINE_DIR, env, "engine:install")
    if os.name == "nt" and sdl2:
        sdl2_dll = sdl2 / "lib" / ("x64" if arch == "x64" else "x86") / "SDL2.dll"
        if sdl2_dll.exists() and not (dist / "SDL2.dll").exists():
            shutil.copy2(sdl2_dll, dist / "SDL2.dll")


def build_cstrike(env: dict[str, str], arch: str, config: str, dist: Path) -> None:
    cmake = shutil.which("cmake", path=env.get("PATH"))
    if not cmake:
        raise RuntimeError("cmake not found in PATH or MSVC environment.")
    build_dir = CSTRIKE_DIR / "build" / f"{arch}-{config.lower()}"
    cfg = [
        cmake,
        "-S",
        str(CSTRIKE_DIR),
        "-B",
        str(build_dir),
        f"-DCMAKE_BUILD_TYPE={config}",
        f"-DCMAKE_INSTALL_PREFIX={dist}",
        "-DBUILD_CLIENT=ON",
        "-DBUILD_SERVER=ON",
        "-DBUILD_MAINUI=ON",
        f"-DXASH_64BIT={'ON' if arch == 'x64' else 'OFF'}",
    ]
    if shutil.which("ninja", path=env.get("PATH")):
        cfg += ["-G", "Ninja"]
    run_step(cfg, CSTRIKE_DIR, env, "cstrike:configure")
    run_step([cmake, "--build", str(build_dir), "--config", config], CSTRIKE_DIR, env, "cstrike:build")
    run_step(
        [cmake, "--install", str(build_dir), "--config", config, "--prefix", str(dist)],
        CSTRIKE_DIR,
        env,
        "cstrike:install",
    )


def build_dedicated(env: dict[str, str], config: str, dist: Path) -> None:
    ded_dist = dist / "dedicated_server"
    ded_dist.mkdir(parents=True, exist_ok=True)
    if os.name == "nt":
        msbuild = shutil.which("msbuild", path=env.get("PATH"))
        if not msbuild:
            raise RuntimeError("msbuild not found (install Visual Studio Build Tools).")
        rehlds_sln = DEDICATED_DIR / "msvc" / "ReHLDS.sln"
        regame_sln = SERVER_GAMEDLL_DIR / "msvc" / "ReGameDLL.sln"
        run_step(
            [msbuild, str(rehlds_sln), f"/p:Configuration={config}", "/p:Platform=Win32", "/m"],
            DEDICATED_DIR,
            env,
            "dedicated_server:build",
        )
        run_step(
            [msbuild, str(regame_sln), f"/p:Configuration={config}", "/p:Platform=Win32", "/m"],
            SERVER_GAMEDLL_DIR,
            env,
            "server_gamedll:build",
        )
        # Stage built DLLs/EXEs into dist/dedicated_server
        for bin_root, target_dir in (
            (DEDICATED_DIR / "msvc", ded_dist),
            (SERVER_GAMEDLL_DIR / "msvc", ded_dist / "cstrike" / "dlls"),
        ):
            target_dir.mkdir(parents=True, exist_ok=True)
            for ext in ("*.exe", "*.dll"):
                for artifact in bin_root.rglob(ext):
                    if config.lower() in str(artifact.parent).lower():
                        shutil.copy2(artifact, target_dir / artifact.name)
    else:
        cmake = shutil.which("cmake", path=env.get("PATH"))
        if not cmake:
            raise RuntimeError("cmake not found.")
        for label, src in (("dedicated_server", DEDICATED_DIR), ("server_gamedll", SERVER_GAMEDLL_DIR)):
            bdir = src / "build"
            run_step([cmake, "-S", str(src), "-B", str(bdir), f"-DCMAKE_BUILD_TYPE={config}"], src, env, f"{label}:configure")
            run_step([cmake, "--build", str(bdir)], src, env, f"{label}:build")


def main() -> int:
    parser = argparse.ArgumentParser(description="Build and connect all CS 1.6 components into dist/.")
    parser.add_argument("--check", action="store_true", help="Inspect toolchain and connected folders without building.")
    parser.add_argument(
        "--target",
        choices=("game", "engine", "cstrike", "dedicated", "all"),
        default="game",
        help="What to build: game (engine+cstrike), engine, cstrike, dedicated (hlds+server_gamedll), or all.",
    )
    parser.add_argument("--arch", choices=("x86", "x64"), default="x86", help="Target architecture (default: x86).")
    parser.add_argument("--config", choices=("Release", "Debug"), default="Release", help="Build configuration.")
    parser.add_argument("--sdl2", default=None, help="Path to SDL2 development package (Windows engine build).")
    parser.add_argument("--dist", type=Path, default=DEFAULT_DIST, help="Output staging directory (default: dist/).")
    args = parser.parse_args()

    if args.check:
        return check_toolchain(args.arch, args.sdl2)

    env = dict(os.environ)
    if os.name == "nt":
        vs = find_vs_install()
        if not vs:
            print("ERROR: Visual Studio C++ Build Tools not found. Run `python build.py --check` for details.", file=sys.stderr)
            return 1
        env = load_msvc_env(vs, args.arch)

    dist = args.dist.resolve()
    dist.mkdir(parents=True, exist_ok=True)
    sdl2 = find_sdl2(args.sdl2)

    if args.target in ("engine", "game", "all"):
        build_engine(env, args.arch, args.config, dist, sdl2)
    if args.target in ("cstrike", "game", "all"):
        build_cstrike(env, args.arch, args.config, dist)
    if args.target in ("dedicated", "all"):
        build_dedicated(env, args.config, dist)

    print(f"\nDone. Staged output in: {dist}")
    print("Copy your original `valve/` and `cstrike/` game assets into `dist/`, then run `play.bat`.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
