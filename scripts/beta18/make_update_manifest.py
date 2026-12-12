"""Build the updater manifest from local candidate and reference packages."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import stat
import sys
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "app" / "common"))
import ufc_update as updater

WINDOWS = "windows-x86_64-compat"
LINUX = "linux-x86_64-compat"


def describe_package(target, package):
    updater.require(package.is_file(), f"Package not found: {package}")
    digest = updater.file_digest(package)
    size = package.stat().st_size
    updater.require(size > 0, "Empty package")
    if target == LINUX:
        updater.require(package.suffix.lower() == ".appimage", "Expected an AppImage")
        files, unpacked = {"appimage": digest}, size
    else:
        updater.require(package.suffix.lower() == ".zip", "Expected a Windows ZIP")
        files, unpacked, seen = {}, 0, set()
        with zipfile.ZipFile(package) as archive:
            for entry in archive.infolist():
                if entry.is_dir():
                    continue
                name = entry.filename
                key = name.casefold()
                updater.require(key not in seen and updater.managed(name, WINDOWS, "UFC3.exe")
                                and not stat.S_ISLNK(entry.external_attr >> 16),
                                f"Duplicate, unsupported or protected package member: {name}")
                updater.member(package.parent, name)
                seen.add(key)
                checksum = hashlib.sha256()
                with archive.open(entry) as stream:
                    for block in iter(lambda: stream.read(updater.CHUNK), b""):
                        checksum.update(block)
                files[name] = checksum.hexdigest()
                unpacked += entry.file_size
        updater.require(updater.WINDOWS_ENTRY <= files.keys(), "Windows package is missing a stable entry point")
    return {"asset": package.name, "sha256": digest, "size": size, "files": files, "unpacked_size": unpacked}


def build_manifest(version, tag, candidates, references):
    release = updater.version_tuple(version)
    updater.require(tag and not any(c.isspace() or c in "/\\?#" for c in tag), "Invalid release tag")
    updater.require(bool(candidates), "At least one candidate package is required")
    result = {"schema": 1, "tag": tag, "version": version, "packages": {}}
    asset_names = set()
    for target, path in candidates.items():
        package = describe_package(target, path)
        asset = package["asset"]
        updater.require(asset not in asset_names and asset != updater.MANIFEST, "Release asset names must be distinct")
        asset_names.add(asset)
        previous = {}
        for value, old_path in references.get(target, ()):
            updater.require(updater.version_tuple(value) < release and value not in previous,
                            f"Duplicate or incompatible source version: {value}")
            previous[value] = describe_package(target, old_path)["files"]
        updater.require(previous, f"Provide at least one reference package for {target}")
        package["previous"] = previous
        result["packages"][target] = package
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--windows", type=Path)
    parser.add_argument("--linux", type=Path)
    parser.add_argument("--from-windows", nargs=2, action="append", default=[], metavar=("VERSION", "ZIP"))
    parser.add_argument("--from-linux", nargs=2, action="append", default=[], metavar=("VERSION", "APPIMAGE"))
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        updater.require(args.output.name == updater.MANIFEST, f"Use output filename {updater.MANIFEST}")
        candidates = {target: path for target, path in ((WINDOWS, args.windows), (LINUX, args.linux)) if path}
        references = {
            WINDOWS: [(version, Path(path)) for version, path in args.from_windows],
            LINUX: [(version, Path(path)) for version, path in args.from_linux],
        }
        manifest = build_manifest(args.version, args.tag, candidates, references)
        with args.output.open("x", encoding="utf-8", newline="\n") as output:
            json.dump(manifest, output, ensure_ascii=True, indent=2, sort_keys=True)
            output.write("\n")
    except (updater.UpdateError, OSError, ValueError, zipfile.BadZipFile) as error:
        parser.exit(1, f"Update manifest: {error}\n")


if __name__ == "__main__":
    main()
