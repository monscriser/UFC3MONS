#!/usr/bin/env python3
"""Prepares the private 1.13+ Windows ZIP or Linux AppImage folder. Nothing is published or sent anywhere.

usage: package_113.py windows|linux --baseline 1.9_PACKAGE --reborn EXE --original EXE --plugin LIB --runtime LIB --output PATH
                      [--reborn-avx2 EXE --original-avx2 EXE]
                      --reborn-standard EXE --original-standard EXE
                      [--vendors FOLDER] [--python-zip ZIP --python-sha256 SHA]
The baseline (1.9 or later) supplies what did not change (Legacy renderer, Steam art, entry programs). The runtime
library never comes from it: only the builds in RUNTIMES are accepted. On Linux, run it in
WSL with squashfs-tools. The ZIP keeps `data/update-runtime` out when --python-zip is missing, and says so.
"""
from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(Path(__file__).resolve().parent))
import stage_updater as stage

ASSETS = REPO / "source/app/common/assets"
FRONTDOOR = REPO / f"build-tree/build/frontdoor{os.environ.get('UFC_FRONTDOOR_SUFFIX', '')}"
PROFILE = Path(__file__).resolve().parent / "recomplauncher.json"  # at the package's root, never the baseline's
RENDERER = Path("E:/UFC3-RexGlue-Lab/sources/nxr-ufc3") if sys.platform == "win32" else Path("/mnt/e/UFC3-RexGlue-Lab/sources/nxr-ufc3")
VENDORS = {  # library and its licence, in the vendors folder
    "fidelityfx-1.1.4/amd_fidelityfx_vk.dll": RENDERER / "thirdparty/ffx_api/LICENSE.txt",
    "dlss/nvngx_dlss.dll": "dlss/LICENSE.txt",
    "streamline/nvngx_dlssg.dll": "streamline/nvngx_dlss.license.txt",
    "xess/libxess.dll": "xess/LICENSE.txt",
}
LINUX_VENDORS = {  # FidelityFX built from AMD's source for Linux (E:/UFC3-RexGlue-Lab/build/ffx-linux): FSR 3.1 and FG
    "ffx-linux/libamd_fidelityfx_vk.so": RENDERER / "thirdparty/ffx_api/LICENSE.txt",
}
STRIP = "/root/ht/llvm-mingw/bin/llvm-strip"
# 1.14: every package up to the first 1.14 candidate took librexruntime from the 1.9 one, without the InputSystem mutex
# (sdk-native 6c987fd): heap corruption after some fights (0xC0000374, issues #36 to #39). Only these builds go in a
# package (runtime-control.py PLATFORM --input-lock); a new build needs test_input_race.cpp to pass before it is added.
# 1.15.1 (issue #43): the same runtime with "Too few processor cores" logged once (runtime-control.py --input-lock
# --cores-once) and a guard for null guest calls (--null-call); folder runtime-control-input-lock-1151b.
RUNTIMES = {
    "windows": {
        "2df5481b890fd692e6045a9f815e1921001768a7ee84f88f9cc3ba9fd2dab3ac",  # unstripped 1.15.1b
        "19296bfae7251673dbf4b35cc1dd4fb28bc785fd498065935ea137d539f9bc74",  # stripped+checksummed 1.15.2 shipped
    },
    "linux": {
        "b478fec5a55d56f790d4fbceebb0f416aa8e88ca26e08c03223dfb13b798fa8b",
    },
}
APPIMAGE_RUNTIME = 944632  # bytes before the squashfs of the 1.9 AppImage


def check_runtime(path: Path, platform: str) -> None:
    if not path.is_file():
        sys.exit(f"missing: {path}")
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if digest not in RUNTIMES[platform]:
        sys.exit(f"{path} is not the {platform} runtime with the input fix (SHA-256 {digest}): see RUNTIMES")


def contents(args, windows: bool) -> dict[str, Path]:
    """Files by their path below data/."""
    files = {
        "ufc3-launcher-l1" + (".exe" if windows else ""): args.reborn,
        "ufc3-original-v48" + (".exe" if windows else ""): args.original,
        "rexgpu-native.dll" if windows else "librexgpu-native.so": args.plugin,
        "librexruntime.dll" if windows else "librexruntime.so": args.runtime,
        # 1.13 AVX2: the x86-64-v3 builds the launcher runs on processors that have it (ufc_session.h GameExecutable).
        **({"ufc3-launcher-l1-avx2" + (".exe" if windows else ""): args.reborn_avx2} if args.reborn_avx2 else {}),
        **({"ufc3-original-v48-avx2" + (".exe" if windows else ""): args.original_avx2} if args.original_avx2 else {}),
        # 1.15.2: the builds without PGO, for the launcher's STANDARD choice. On Windows in ui/ (ufc_session.h
        # StandardGameBinary): the updaters of 1.15 and 1.15.1 refuse a program they do not know directly in data/.
        ("ui/ufc3-launcher-l1-standard.exe" if windows else "ufc3-launcher-l1-standard"): args.reborn_standard,
        ("ui/ufc3-original-v48-standard.exe" if windows else "ufc3-original-v48-standard"): args.original_standard,
        # 1.16: Reborn 1.2 PGO and STANDARD executables.
        **({"ufc3-reborn12" + (".exe" if windows else ""): args.reborn12} if args.reborn12 else {}),
        **({("ui/ufc3-reborn12-standard.exe" if windows else "ufc3-reborn12-standard"): args.reborn12_standard} if args.reborn12_standard else {}),
        "shaders/native/5451087D.pipelines": REPO / "bancada/catalogo-pipelines/native/5451087D.pipelines",
        "licenses/NativeXRenderer.txt": RENDERER / "LICENSE",
        "licenses/NativeXRenderer-notices.md": RENDERER / "THIRD_PARTY_NOTICES.md",
    }
    files |= {f"ui/{file.name}": file for file in ASSETS.iterdir() if file.is_file()}
    aspect_root = REPO / "source/assets/aspect-textures"
    if aspect_root.is_dir():
        for file in aspect_root.rglob("*.dds"):
            files[f"aspect-textures/{file.relative_to(aspect_root).as_posix()}"] = file
    for name in ("fsr1", "cas", "nis", "smaa"):
        files[f"licenses/{name}.txt"] = RENDERER / "thirdparty" / name / "LICENSE.txt"
    if args.vendors:
        for library, licence in (VENDORS if windows else LINUX_VENDORS).items():
            files[Path(library).name] = args.vendors / library
            files[f"licenses/{Path(library).stem}.txt"] = args.vendors / licence  # an absolute licence path wins
    missing = [str(path) for path in files.values() if not path.is_file()]
    if missing:
        sys.exit("missing: " + ", ".join(missing))
    return files


def drop_legacy(data: Path) -> None:
    """1.15.2: the baseline's shader lists of the Legacy renderer, which the launcher no longer offers.
    rexgpu-xenos stays: the launcher's own window is drawn with it."""
    for name in ("windows", "linux"):
        shutil.rmtree(data / "shaders" / name, ignore_errors=True)


def finish_programs(root: Path) -> None:
    """Removes the debug data left by the toolchain from our programs and writes their checksum, as a release has."""
    for path in sorted(p for p in root.rglob("*") if p.suffix in (".exe", ".dll")):
        if path.name in {Path(name).name for name in VENDORS} or "update-runtime" in path.parts:
            continue  # signed by their makers
        command = [STRIP, "--strip-all", str(path)]
        if sys.platform == "win32":
            full = path.resolve()
            command = ["wsl", "-e", STRIP, "--strip-all", f"/mnt/{full.drive[0].lower()}{full.as_posix()[2:]}"]
        subprocess.run(command, check=True)
        data = bytearray(path.read_bytes())
        at = int.from_bytes(data[60:64], "little") + 24 + 64
        data[at:at + 4] = bytes(4)
        padded = bytes(data) + bytes(-len(data) % 2)
        words = memoryview(padded).cast("H")
        total = sum(words)
        while total >> 16:
            total = (total & 0xFFFF) + (total >> 16)
        data[at:at + 4] = (total + len(data)).to_bytes(4, "little")
        path.write_bytes(data)


def use_own_folder(path: Path) -> None:
    """Points the library search path of a Linux program at its own folder. The linkers left the build folder in it, or
    empty entries, which mean the folder the user happens to be in. Only that text changes: no byte of code moves."""
    data = bytearray(path.read_bytes())
    if data[:6] != b"\x7fELF\x02\x01":
        return
    table, size, count = struct.unpack_from("<Q", data, 32)[0], *struct.unpack_from("<HH", data, 54)
    segments = [struct.unpack_from("<IIQQQQ", data, table + size * i) for i in range(count)]
    dynamic = next((s for s in segments if s[0] == 2), None)
    if not dynamic:
        return
    entries = [struct.unpack_from("<QQ", data, at) for at in range(dynamic[2], dynamic[2] + dynamic[5], 16)]
    strings = next(value for tag, value in entries if tag == 5)
    strings = next(s[2] + strings - s[3] for s in segments if s[0] == 1 and s[3] <= strings < s[3] + s[5])
    for tag, value in entries:
        if tag in (15, 29):  # DT_RPATH, DT_RUNPATH
            at = strings + value
            end = data.index(0, at)
            if end - at < len(b"$ORIGIN"):
                sys.exit(f"{path.name}: no room for its library search path")
            data[at:end] = b"$ORIGIN".ljust(end - at, b"\0")
            path.write_bytes(data)


def copy_into(data: Path, files: dict[str, Path]) -> None:
    for name, source in files.items():
        target = data / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("platform", choices=("windows", "linux"))
    for name in ("baseline", "reborn", "original", "plugin", "runtime", "output", "reborn-standard", "original-standard"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--vendors", type=Path)
    parser.add_argument("--reborn-avx2", type=Path)
    parser.add_argument("--original-avx2", type=Path)
    parser.add_argument("--reborn12", type=Path)
    parser.add_argument("--reborn12-standard", type=Path)
    parser.add_argument("--python-zip", type=Path)
    parser.add_argument("--python-sha256")
    args = parser.parse_args()
    if args.output.exists():
        sys.exit(f"{args.output} already exists")
    windows = args.platform == "windows"
    # rc5 on the Rog Ally (10/12/2026): the front door had not been rebuilt since 25/11 and, with its old settings
    # code, rewrote launcher.ini in the 1.9 format at every Play: every 1.13 option was lost and the Vulkan Native
    # notice came back. A front door older than the code it shares with the launcher is refused.
    door = FRONTDOOR / ("UFC3.exe" if windows else "UFC3")
    common = Path(__file__).resolve().parents[2] / "app/common"
    newest = max(p.stat().st_mtime for p in common.iterdir() if p.suffix in (".h", ".cpp"))
    if not door.is_file() or door.stat().st_mtime < newest:
        sys.exit(f"{door} is missing or older than {common}: rebuild it (build.py frontdoor-{args.platform})")
    check_runtime(args.runtime, args.platform)
    files = contents(args, windows)
    with tempfile.TemporaryDirectory(prefix="ufc3-package-", dir=args.output.parent) as work:
        root = Path(work) / "package"
        if windows:
            with zipfile.ZipFile(args.baseline) as archive:
                archive.extractall(root)
            for name in ("UFC3.exe", "Launcher-Config.exe"):
                shutil.copyfile(FRONTDOOR / "UFC3.exe", root / name)
            shutil.copyfile(PROFILE, root / PROFILE.name)
            shutil.copyfile(stage.APP_SOURCE / "ufc_update.py", root / "data/ufc_update.py")
            copy_into(root / "data", files)
            drop_legacy(root / "data")
            finish_programs(root)
            if args.python_zip:
                stage.prepare("windows", root, args.python_zip, args.python_sha256)
            else:
                print("no --python-zip: the updater's runtime is not in this package")
            names = sorted(p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file())
            for name in names:  # every file must be one that the updater can replace later
                if not stage.updater.managed(name, "windows-x86_64-compat", "UFC3.exe"):
                    sys.exit(f"the updater does not manage {name}")
            with zipfile.ZipFile(args.output, "x", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
                for name in names:
                    archive.write(root / name, name)
        else:
            subprocess.run(["unsquashfs", "-no-progress", "-o", str(APPIMAGE_RUNTIME), "-d", root, args.baseline],
                           check=True, stdout=subprocess.DEVNULL)
            shutil.copy(FRONTDOOR / "UFC3", root / "usr/bin/UFC3")
            shutil.copyfile(PROFILE, root / PROFILE.name)
            shutil.copyfile(stage.APP_SOURCE / "ufc_update.py", root / "usr/bin/data/ufc_update.py")
            copy_into(root / "usr/bin/data", files)
            drop_legacy(root / "usr/bin/data")
            for name in ("ufc3-launcher-l1", "ufc3-original-v48", "ufc3-launcher-l1-standard", "ufc3-original-v48-standard",
                         "ufc3-reborn12", "ufc3-reborn12-standard"):
                target_bin = root / "usr/bin/data" / name
                if target_bin.is_file():
                    target_bin.chmod(0o755)
            for program in [root / "usr/bin/UFC3", *(root / "usr/bin/data").iterdir()]:
                if program.is_file():
                    use_own_folder(program)
            stage.prepare("linux", root)
            image = Path(work) / "image.squashfs"
            subprocess.run(["mksquashfs", root, image, "-noappend", "-all-root", "-b", "262144",
                            "-comp", "zstd", "-Xcompression-level", "3", "-no-progress",
                            "-mkfs-time", "0", "-all-time", "0"],
                           check=True, stdout=subprocess.DEVNULL)
            with args.baseline.open("rb") as head, image.open("rb") as body, args.output.open("xb") as output:
                output.write(head.read(APPIMAGE_RUNTIME))
                shutil.copyfileobj(body, output)
            args.output.chmod(0o755)
    digest = hashlib.sha256()  # hashlib.file_digest needs Python 3.11; Ubuntu 22.04 (the Windows build WSL) has 3.10
    with args.output.open("rb") as package:
        for block in iter(lambda: package.read(1 << 20), b""):
            digest.update(block)
    print(args.output, digest.hexdigest())


if __name__ == "__main__":
    main()
