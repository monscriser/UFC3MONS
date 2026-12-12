"""Stage the updater and RecompLauncher profile for a Windows bundle or Linux AppDir."""
from __future__ import annotations

import argparse
from pathlib import Path
import re
import shutil
import stat
import sys
import tempfile
import zipfile

APP_SOURCE = Path(__file__).resolve().parents[2] / "app" / "common"
sys.path.insert(0, str(APP_SOURCE))
import ufc_update as updater

RUNTIME_LIMIT = 64 * 1024 * 1024
RECOMP_PROFILE = Path(__file__).with_name("recomplauncher.json")


def is_amd64_pe(stream):
    dos = stream.read(64)
    if len(dos) != 64 or dos[:2] != b"MZ":
        return False
    offset = int.from_bytes(dos[60:64], "little")
    if not 64 <= offset <= 65536:
        return False
    stream.seek(offset)
    return stream.read(6) == b"PE\x00\x00\x64\x86"


UNUSED = {"sqlite3.dll", "_sqlite3.pyd"}  # in python.org's zip since 3.12; the updater needs neither


def extract_runtime(archive, expected, directory):
    updater.require(updater.SHA256.fullmatch(expected) and updater.file_digest(archive) == expected,
                    "Python embeddable ZIP does not match the supplied SHA-256")
    with zipfile.ZipFile(archive) as bundle:
        entries = {}
        for item in bundle.infolist():
            name = item.filename.casefold()
            if name in UNUSED:
                continue
            mode = item.external_attr >> 16
            updater.require(
                updater.WINDOWS_RUNTIME_FILE.fullmatch(item.filename) and not item.is_dir()
                and not stat.S_ISLNK(mode) and name not in entries,
                f"Unexpected Python runtime archive member: {item.filename}",
            )
            entries[name] = item
        versions = [name[:-4] for name in entries if re.fullmatch(r"python3[0-9]{2}\.zip", name)]
        updater.require(len(versions) == 1 and int(versions[0][6:]) >= 310, "Expected Python 3.10 or newer")
        version = versions[0]
        required = {"python.exe", version + ".dll", version + "._pth", "license.txt",
                    "_ssl.pyd", "_hashlib.pyd", "_socket.pyd", "_ctypes.pyd", "select.pyd"}
        updater.require(required <= entries.keys()
                        and all(any(name.startswith(prefix) for name in entries)
                                for prefix in ("libssl-", "libcrypto-", "libffi-")),
                        "Python runtime is missing dependencies, TLS or licensing")
        updater.require(sum(item.file_size for item in entries.values()) <= RUNTIME_LIMIT,
                        "Python runtime exceeds supported staging size")
        config = bundle.read(entries[version + "._pth"]).decode("utf-8")
        lines = [line for line in map(str.strip, config.splitlines()) if line and not line.startswith("#")]
        updater.require(version + ".zip" in lines and set(lines) <= {version + ".zip", ".", "import site"},
                        "Python runtime points outside its portable standard library")
        for name in ("python.exe", version + ".dll"):
            with bundle.open(entries[name]) as stream:
                updater.require(is_amd64_pe(stream), f"Expected a Windows AMD64 executable: {name}")
        for item in entries.values():
            with bundle.open(item) as source:
                updater.copy_data(source, directory / item.filename, item.file_size)


def runtime_inventory(directory):
    updater.check_node(directory)
    updater.require(directory.is_dir(), "Existing runtime destination is not a directory")
    files = {}
    for item in directory.iterdir():
        updater.check_node(item)
        updater.require(item.is_file() and updater.WINDOWS_RUNTIME_FILE.fullmatch(item.name),
                        "Existing runtime contains an unknown file")
        files[item.name] = updater.file_digest(item)
    return files


def prepare(platform, root, archive=None, expected=None):
    updater.check_node(root)
    data = root / ("data" if platform == "windows" else "usr/bin/data")
    updater.require(platform in ("windows", "linux"), "Unknown target platform")
    updater.require(data.is_dir(), "Prepare the launcher bundle or AppDir first")
    for parent in [data, *data.parents]:
        updater.check_node(parent)
        if parent == root:
            break
    profile = root / RECOMP_PROFILE.name
    updater.check_node(profile)
    if updater.exists(profile):
        updater.require(profile.is_file() and profile.read_bytes() == RECOMP_PROFILE.read_bytes(),
                        "Existing RecompLauncher profile differs from the source")
    helper = data / "ufc_update.py"
    source = APP_SOURCE / helper.name
    updater.check_node(helper)
    if updater.exists(helper):
        updater.require(helper.is_file() and updater.file_digest(helper) == updater.file_digest(source),
                        "Existing updater helper differs from the source")
    updater.require(platform == "linux" or (archive and expected),
                    "Windows staging requires the embeddable Python ZIP and its expected SHA-256")
    with tempfile.TemporaryDirectory(prefix=".updater-stage-", dir=data) as temp:
        stage = Path(temp)
        if platform == "windows":
            runtime = data / "update-runtime"
            candidate = stage / runtime.name
            candidate.mkdir()
            extract_runtime(archive, expected, candidate)
            if updater.exists(runtime):
                updater.require(runtime_inventory(runtime) == runtime_inventory(candidate),
                                "Existing runtime differs from the verified archive")
            else:
                candidate.rename(runtime)
        if not updater.exists(helper):
            candidate = stage / helper.name
            shutil.copyfile(source, candidate)
            candidate.rename(helper)
    if not updater.exists(profile):
        with tempfile.TemporaryDirectory(prefix=".recomp-stage-", dir=root) as temp:
            candidate = Path(temp) / profile.name
            shutil.copyfile(RECOMP_PROFILE, candidate)
            candidate.rename(profile)
    return helper


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform", choices=("windows", "linux"))
    parser.add_argument("root", type=Path)
    parser.add_argument("--python-zip", type=Path)
    parser.add_argument("--python-sha256")
    args = parser.parse_args()
    try:
        print(prepare(args.platform, args.root, args.python_zip, args.python_sha256))
    except (updater.UpdateError, OSError, UnicodeError, zipfile.BadZipFile) as error:
        parser.exit(1, f"Updater staging: {error}\n")


if __name__ == "__main__":
    main()
