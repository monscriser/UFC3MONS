"""UFC3MONS updater helper. Run from a separate process after closing the game."""
from __future__ import annotations

import argparse
import contextlib
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import urllib.parse
import urllib.request
import zipfile


LATEST = "https://api.github.com/repos/monscriser/UFC3MONS/releases/latest"
ASSET_PREFIX = "/monscriser/UFC3MONS/releases/download/"
MANIFEST = "UFC3MONS-update-v1.json"
# Option 1, with the brands, then option 2 without them, in a repository of its own: it stays up if option 1 is taken down.
TEXTURE_SOURCES = ("hdtext/hdtextufc", "hdtext/hdtextufcnologs")
TEXTURE_ATTEMPTS = 5  # tries of option 1 before option 2
TEXTURES = f"https://api.github.com/repos/{TEXTURE_SOURCES[0]}/releases/latest"
TEXTURES_PREFIX = f"/{TEXTURE_SOURCES[0]}/releases/download/"
TEXTURES_FILE = "UFC3MONS-HD-Textures.zip"
TEXTURES_PART = re.compile(r"UFC3MONS-HD-Textures-([1-9])\.zip")  # a pack too big for one release file
TEXTURE = re.compile(r"[0-9a-f]{16}_[0-9]{1,4}x[0-9]{1,4}_bc[13]\.dds\Z")
CHUNK = 256 * 1024
MAX_MANIFEST_BYTES = 2 * 1024 * 1024
SHA256 = re.compile(r"[a-f0-9]{64}\Z")
VERSION = re.compile(r"[0-9]+(?:\.[0-9]+){1,3}\Z")
SAFE_PART = re.compile(r"[A-Za-z0-9_.+-]+\Z")
RESERVED = re.compile(r"(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\..*)?\Z", re.I)
WINDOWS_ENTRY = {"UFC3.exe", "Launcher-Config.exe"}
WINDOWS_DATA = {
    "libc++.dll", "libunwind.dll", "librexruntime.dll", "rexgpu-xenos.dll", "rexgpu-native.dll",
    "ufc3-launcher-l1.exe", "ufc3-original-v48.exe", "ufc3-reborn12.exe",
    "ufc3-launcher-l1-standard.exe", "ufc3-original-v48-standard.exe", "ufc3-reborn12-standard.exe",
    "THIRD_PARTY_NOTICES.md", "ufc_update.py",
    "amd_fidelityfx_vk.dll", "nvngx_dlss.dll", "nvngx_dlssg.dll", "libxess.dll",
}
WINDOWS_RUNTIME_FILE = re.compile(
    r"(?:python(?:w)?\.exe|python[0-9]{1,3}\.dll|python[0-9]{3}\.(?:zip|_pth)|"
    r"[A-Za-z0-9_]+\.pyd|vcruntime[0-9_]+\.dll|lib(?:crypto|ssl|ffi)-[A-Za-z0-9_-]+\.dll|"
    r"license\.txt|python\.cat)\Z", re.I
)
PUBLISHED_ASSET_HOSTS = {"github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"}
WINDOWS_RUNTIME_SUPERVISOR = r"""
$ErrorActionPreference = 'Stop'
$folder = [IO.Path]::GetFullPath($env:UFC3MONS_UPDATE_TEMP)
$parentFolder = [IO.Path]::GetFullPath($env:UFC3MONS_UPDATE_TEMP_PARENT)
if ([IO.Path]::GetDirectoryName($folder) -ine $parentFolder -or
    [IO.Path]::GetFileName($folder) -notmatch '^ufc3mons-updater-[a-z0-9_]+$') {
    throw 'Invalid temporary updater directory.'
}
$exitCode = 1
try {
    $bootstrap = Get-Process -Id ([int]$env:UFC3MONS_UPDATE_BOOTSTRAP_PID) -ErrorAction SilentlyContinue
    if ($bootstrap -and -not $bootstrap.WaitForExit(15000)) {
        throw 'The original updater process did not exit.'
    }
    $info = New-Object Diagnostics.ProcessStartInfo
    $info.FileName = Join-Path $folder 'python.exe'
    $info.Arguments = $env:UFC3MONS_UPDATE_WORKER_ARGS
    $info.UseShellExecute = $false
    if ($env:UFC3MONS_UPDATE_HIDDEN -eq '1') {
        $info.CreateNoWindow = $true
        $info.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    }
    $worker = [Diagnostics.Process]::Start($info)
    try {
        $worker.WaitForExit()
        $exitCode = $worker.ExitCode
    } finally {
        $worker.Dispose()
    }
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
} finally {
    try {
        $root = Get-Item -LiteralPath $folder -Force
        if ($root.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'Temporary directory changed.'
        }
        foreach ($name in ($env:UFC3MONS_UPDATE_TEMP_FILES | ConvertFrom-Json)) {
            $path = Join-Path $folder $name
            $file = Get-Item -LiteralPath $path -Force -ErrorAction SilentlyContinue
            if ($file -and -not ($file.Attributes -band ([IO.FileAttributes]::Directory -bor [IO.FileAttributes]::ReparsePoint))) {
                Remove-Item -LiteralPath $path -Force -ErrorAction Stop
            }
        }
        [IO.Directory]::Delete($folder)
    } catch {
        [Console]::Error.WriteLine('Could not remove the temporary updater runtime.')
    }
}
exit $exitCode
"""


class UpdateError(Exception):
    """A failed or refused update."""


def require(condition, message):
    if not condition:
        raise UpdateError(message)


def version_tuple(value):
    require(isinstance(value, str) and VERSION.fullmatch(value), "Invalid update version")
    parts = tuple(map(int, value.split(".")))
    return parts + (0,) * (4 - len(parts))


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"Duplicate manifest key: {key}")
        result[key] = value
    return result


def decode(data):
    return json.loads(data, object_pairs_hook=unique_object)


class ReleaseRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        url = urllib.parse.urlsplit(newurl)
        require(
            url.scheme == "https" and url.hostname in PUBLISHED_ASSET_HOSTS and not url.username,
            "Release redirect led outside GitHub",
        )
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def open_release(url):
    request = urllib.request.Request(url, headers={"User-Agent": "UFC3MONS-Updater/1"})
    return urllib.request.build_opener(ReleaseRedirect()).open(request, timeout=30)


def get_small(opener, url):
    with opener(url) as response:
        data = response.read(MAX_MANIFEST_BYTES + 1)
    require(len(data) <= MAX_MANIFEST_BYTES, "Release metadata exceeds the size limit")
    return data


def asset(release, name, prefix=ASSET_PREFIX):
    assets = [entry for entry in release["assets"] if entry.get("name") == name]
    require(len(assets) == 1, f"Missing or duplicate release asset: {name}")
    description = assets[0]
    url = urllib.parse.urlsplit(description["browser_download_url"])
    tag = urllib.parse.quote(release["tag_name"], safe="")
    expected = prefix + tag + "/" + urllib.parse.quote(name, safe="")
    require(
        url.scheme == "https" and url.netloc == "github.com" and url.path == expected
        and not url.query and not url.fragment, "Unexpected release asset URL",
    )
    digest = description.get("digest", "")
    require(isinstance(digest, str) and digest.startswith("sha256:") and SHA256.fullmatch(digest[7:]),
            f"Missing trusted SHA-256 for {name}")
    size = description.get("size")
    require(type(size) is int and size > 0, f"Invalid size for {name}")
    return description["browser_download_url"], digest[7:], size


def select_release(current, target, opener=open_release):
    release = decode(get_small(opener, LATEST))
    require(release.get("draft") is False and release.get("prerelease") is False, "No stable release")
    url, digest, size = asset(release, MANIFEST)
    data = get_small(opener, url)
    require(len(data) == size and hashlib.sha256(data).hexdigest() == digest, "Invalid release manifest digest")
    manifest = decode(data)
    require(manifest.get("schema") == 1 and manifest.get("tag") == release["tag_name"], "Incompatible manifest")
    if version_tuple(manifest["version"]) <= version_tuple(current):
        return None
    package = manifest["packages"].get(target)
    require(package is not None, "The release has no compatible package")
    package_asset = asset(release, package["asset"])
    require(package["sha256"] == package_asset[1] and package["size"] == package_asset[2], "Package metadata mismatch")
    return manifest["version"], release.get("body", ""), package, package_asset


def file_digest(path):
    with path.open("rb") as source:
        digest = hashlib.sha256()
        for block in iter(lambda: source.read(CHUNK), b""):
            digest.update(block)
        return digest.hexdigest()


def durable_json(path, data):
    temp = path.with_suffix(".new")
    with temp.open("w", encoding="utf-8") as output:
        json.dump(data, output, ensure_ascii=True, sort_keys=True)
        output.flush()
        os.fsync(output.fileno())
    os.replace(temp, path)
    sync_directory(path.parent)


def sync_directory(path):
    if os.name != "nt":
        descriptor = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(descriptor)
        finally:
            os.close(descriptor)


def exists(path):
    return os.path.lexists(path)


def check_node(path):
    if not exists(path):
        return
    info = path.lstat()
    require(not stat.S_ISLNK(info.st_mode) and not getattr(info, "st_file_attributes", 0) & 0x400,
            f"Refusing link or reparse point: {path.name}")


def member(root, name, appimage=None):
    parts = name.split("/")
    require(all((part == appimage or SAFE_PART.fullmatch(part)) and part not in (".", "..")
                and not part.endswith(".") and not RESERVED.fullmatch(part) for part in parts),
            f"Invalid managed path: {name}")
    result = root
    for part in parts:
        result /= part
        check_node(result)
    return result


def managed(name, target, entry):
    if target.startswith("linux-"):
        return name == entry
    if name in WINDOWS_ENTRY or name == "recomplauncher.json":
        return True
    parts = name.split("/")
    if len(parts) == 2:
        return parts[0] == "data" and parts[1] in WINDOWS_DATA
    return (
        len(parts) >= 3 and parts[0] == "data" and
        ((parts[1] in ("ui", "steam_art", "licenses") and len(parts) == 3)
         or (parts[1] == "update-runtime" and len(parts) == 3 and WINDOWS_RUNTIME_FILE.fullmatch(parts[2]))
         or (parts[1] == "shaders" and len(parts) == 4 and parts[2] == "windows"
             and Path(name).suffix in (".xpso", ".xsh"))
         or (parts[1] == "aspect-textures" and len(parts) == 4 and parts[2] in ("21x9", "32x9")
             and Path(name).suffix.lower() == ".dds")
         or name == "data/shaders/native/5451087D.pipelines")
    )


def inventory(root, files, target, entry):
    seen = set()
    for name, dig in files.items():
        name_key = name.casefold()
        require(
            managed(name, target, entry) and name_key not in seen and isinstance(dig, str) and SHA256.fullmatch(dig),
            f"Invalid or protected inventory entry: {name}",
        )
        member(root, name, entry if target.startswith("linux-") else None)
        seen.add(name_key)
    return files


def package_inventory(files, target, entry):
    if target.startswith("linux-"):
        require(files.keys() == {"appimage"}, "Linux inventory must describe one AppImage")
        return {entry: files["appimage"]}
    return files


def download(location, asset_info, opener, progress):
    url, digest, size = asset_info
    received = 0
    checksum = hashlib.sha256()
    start = time.monotonic()
    with opener(url) as stream, location.open("xb") as file:
        for block in iter(lambda: stream.read(CHUNK), b""):
            received += len(block)
            require(received <= size, "Download exceeded declared size")
            checksum.update(block)
            file.write(block)
            progress(received, size, int(received / max(0.001, time.monotonic() - start)))
        file.flush()
        os.fsync(file.fileno())
    require(received == size and checksum.hexdigest() == digest, "Package is incomplete or its SHA-256 is wrong")


def copy_data(source, target, size):
    total = 0
    with target.open("xb") as out:
        for block in iter(lambda: source.read(CHUNK), b""):
            total += len(block)
            require(total <= size, "Extracted data exceeded the declared size")
            out.write(block)
        out.flush()
        os.fsync(out.fileno())
    require(total == size, "Extracted data was incomplete")


def texture_parts(release):
    """The pack's files: one zip, or the numbered parts of one that is too big for a single release file."""
    names = [entry.get("name") for entry in release["assets"]]
    if TEXTURES_FILE in names:
        return [TEXTURES_FILE]
    parts = sorted((name for name in names if name and TEXTURES_PART.fullmatch(name)),
                   key=lambda name: int(TEXTURES_PART.fullmatch(name)[1]))
    require(parts and [int(TEXTURES_PART.fullmatch(name)[1]) for name in parts] == list(range(1, len(parts) + 1)),
            f"Missing release asset: {TEXTURES_FILE}")
    return parts


def install_textures(folder, opener=open_release, progress=lambda _done, _total: None, sources=TEXTURE_SOURCES,
                     attempts=TEXTURE_ATTEMPTS, wait=time.sleep, stage=lambda _name, _step=0, _steps=0: None):
    """Optional HD texture pack: option 1 (with the brands) up to `attempts` times, then each other option once more
    the same way. Returns the repository installed from."""
    errors = []
    receipt = folder / "installed.json"
    for index, source in enumerate(sources):
        if index:  # option 1 is out of reach: keep a complete option 1 already installed rather than replace it
            installed = decode(receipt.read_bytes()) if exists(receipt) else {}
            if installed.get("source") in sources[:index] and installed.get("files") and \
                    all((folder / name).is_file() for name in installed["files"]):
                return installed["source"]
        for attempt in range(attempts):
            try:
                install_texture_source(folder, source, opener, progress, stage)
                return source
            except (UpdateError, OSError, ValueError, KeyError, TypeError, AttributeError, zipfile.BadZipFile) as error:
                if str(error) == "cancelled":
                    raise
                errors.append(f"{source} {attempt + 1}: {error}")
                if attempt + 1 < attempts:
                    wait(min(2 ** attempt, 10))
    raise UpdateError("HD texture pack not found: " + "; ".join(errors[-2:]))


def install_texture_source(folder, repository, opener, progress, stage=lambda _name, _step=0, _steps=0: None):
    """One zip (or its numbered parts) of the latest release of `repository`, each downloaded, extracted and deleted."""
    release = decode(get_small(opener, f"https://api.github.com/repos/{repository}/releases/latest"))
    require(release.get("draft") is False, "No published pack")
    infos = [asset(release, name, f"/{repository}/releases/download/") for name in texture_parts(release)]
    key = "+".join(info[1] for info in infos)
    total = sum(info[2] for info in infos)
    check_node(folder)
    folder.mkdir(parents=True, exist_ok=True)
    receipt, payload, staged = folder / "installed.json", folder / "download.zip", folder / "texture.new"
    installed = decode(receipt.read_bytes()) if exists(receipt) else {}
    if installed.get("sha256") == key and all((folder / name).is_file() for name in installed["files"]):
        return
    require(shutil.disk_usage(folder).free >= max(info[2] for info in infos) + CHUNK,
            f"Not enough space: {max(info[2] for info in infos) >> 20} MB needed")
    names, done = set(), 0
    try:
        for info in infos:
            payload.unlink(missing_ok=True)
            stage("download")
            download(payload, info, opener, lambda count, _size, _rate: progress(done + count, total))
            with zipfile.ZipFile(payload) as zipped:
                entries = zipped.infolist()
                part = {entry.filename for entry in entries}
                require(part and len(part) == len(entries) and all(map(TEXTURE.fullmatch, part)) and not part & names,
                        "Unexpected texture pack content")
                space = sum(entry.file_size for entry in entries)
                require(shutil.disk_usage(folder).free >= space + CHUNK, f"Not enough space: {space >> 20} MB needed")
                for step, entry in enumerate(entries, 1):
                    stage("extract", step, len(entries))  # user, 11/12/2026: every step on screen, so it never looks stuck
                    target = member(folder, entry.filename)
                    staged.unlink(missing_ok=True)
                    with zipped.open(entry) as source:
                        copy_data(source, staged, entry.file_size)
                    os.replace(staged, target)
                names |= part
            stage("clean")
            payload.unlink(missing_ok=True)
            done += info[2]
            progress(done, total)
    finally:
        payload.unlink(missing_ok=True)
        staged.unlink(missing_ok=True)
    stage("clean")
    for file in folder.glob("*.dds"):
        if TEXTURE.fullmatch(file.name) and file.name not in names:
            file.unlink()
    durable_json(receipt, {"sha256": key, "files": sorted(names), "source": repository})


def textures_job(folder, launcher_pid):
    """Runs without a window: the launcher reads progress.txt ("<done> <total> <stage> <step> <steps>", "ok" or
    "error <text>"); stage is download, extract (step of steps files) or clean (the zip being deleted)."""
    folder.mkdir(parents=True, exist_ok=True)
    status, cancel = folder / "progress.txt", folder / "cancel"
    cancel.unlink(missing_ok=True)
    last, state = 0.0, {"done": 0, "total": 0, "stage": "download", "step": 0, "steps": 0}

    def write(force):
        nonlocal last
        if force or time.monotonic() - last >= 0.3:
            last = time.monotonic()
            require(not exists(cancel) and (launcher_pid is None or process_running(launcher_pid)), "cancelled")
            status.write_text("{done} {total} {stage} {step} {steps}".format(**state), encoding="utf-8")

    def progress(done, total):
        state.update(done=done, total=total)
        write(False)

    def stage(name, step=0, steps=0):
        changed = name != state["stage"]
        state.update(stage=name, step=step, steps=steps)
        write(changed)

    try:
        with lock(folder / "textures.lock"):
            install_textures(folder, progress=progress, stage=stage)
        status.write_text("ok", encoding="utf-8")
    except (UpdateError, OSError, ValueError, KeyError, TypeError, AttributeError, zipfile.BadZipFile) as error:
        status.write_text(f"error {error}", encoding="utf-8")


def probe_job(status, current, target):
    """The launcher's update button, without a window: writes "current", "update <version>" or "error <text>"."""
    try:
        selected = select_release(current, target)
        text = f"update {selected[0]}" if selected else "current"
    except (UpdateError, OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        text = f"error {error}"
    staged = status.with_name(status.name + ".new")
    staged.write_text(text, encoding="utf-8")
    os.replace(staged, status)


def texture_key(repository, opener):
    """What identifies the latest pack of `repository`: its files' digests, as installed.json keeps it."""
    release = decode(get_small(opener, f"https://api.github.com/repos/{repository}/releases/latest"))
    require(release.get("draft") is False, "No published pack")
    return "+".join(asset(release, name, f"/{repository}/releases/download/")[1] for name in texture_parts(release))


def texture_probe(folder, opener=open_release, sources=TEXTURE_SOURCES):
    """At the launcher's start, hidden (user, 11/12/2026): "none" (no pack installed), "current" or "update" (a newer
    pack, or the one with the brands while the one without is installed). Nothing is downloaded."""
    receipt = folder / "installed.json"
    if not exists(receipt):
        return "none"
    installed = decode(receipt.read_bytes())
    for source in sources:  # the same order as install_textures: option 1 (with the brands) first
        try:
            key = texture_key(source, opener)
        except (UpdateError, OSError, ValueError, KeyError, TypeError, AttributeError):
            if source == installed.get("source"):
                raise
            continue
        return "current" if installed.get("source") == source and installed.get("sha256") == key else "update"
    raise UpdateError("No texture pack reachable")


def texture_probe_job(folder, status):
    """Writes texture_probe's answer, or "error <text>", to `status`."""
    try:
        text = texture_probe(folder)
    except (UpdateError, OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        text = f"error {error}"
    staged = status.with_name(status.name + ".new")
    staged.write_text(text, encoding="utf-8")
    os.replace(staged, status)


# Linux AppImage updated from inside the launcher (user, 11/12/2026, as SavageWindRecomp does): hidden, progress on
# the launcher's screen, the new file tested once and put in place under the same name (Steam entries keep working),
# the old one kept in .ufc3mons-update until the new version opens, then removed by accept_job.
APPIMAGE_ENV = ("APPDIR", "APPIMAGE", "ARGV0", "OWD", "LD_PRELOAD", "PYTHONHOME", "PYTHONPATH")


def clean_environment():
    """The environment for another AppImage: without what this AppImage's runtime, AppRun, or Steam overlay set."""
    env = {key: value for key, value in os.environ.items() if key not in APPIMAGE_ENV}
    mount = os.environ.get("APPDIR")
    for key in ("LD_LIBRARY_PATH", "VK_ADD_LAYER_PATH"):
        if key in env and mount:
            kept = [part for part in env[key].split(":") if part and not part.startswith(mount)]
            if kept:
                env[key] = ":".join(kept)
            else:
                del env[key]
    if "VK_INSTANCE_LAYERS" in env:
        kept = [layer for layer in env["VK_INSTANCE_LAYERS"].split(":") if layer and layer != "VK_LAYER_UFC_resolve_shape"]
        if kept:
            env["VK_INSTANCE_LAYERS"] = ":".join(kept)
        else:
            env.pop("VK_INSTANCE_LAYERS")
    return env


def appimage_opens(program):
    """The new AppImage started once (its front door's --help): it runs on this system before it replaces the old.
    Falls back to APPIMAGE_EXTRACT_AND_RUN=1 when FUSE is unavailable (e.g. containers, WSL, or no-FUSE hosts)."""
    env = clean_environment()
    try:
        done = subprocess.run([str(program), "--help"], env=env, stdin=subprocess.DEVNULL,
                              capture_output=True, timeout=90)
        if done.returncode != 0 and (b"FUSE" in done.stderr or b"fusermount" in done.stderr or b"libfuse" in done.stderr):
            env_extract = env | {"APPIMAGE_EXTRACT_AND_RUN": "1"}
            done = subprocess.run([str(program), "--help"], env=env_extract, stdin=subprocess.DEVNULL,
                                  capture_output=True, timeout=90)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise UpdateError(f"The new version did not start: {error}")
    require(done.returncode == 0 and b"UFC3MONS" in done.stdout, "The new version did not start on this system")


def apply_job(root, entry, current, status, game_lock=None, opener=open_release, test=appimage_opens):
    """Writes "<stage> <done> <total>" to `status` while it works (check, download, test, install), then
    "ok <version>", "current" or "error <text>". The launcher stays open: Linux lets a running AppImage be replaced."""
    def write(text):
        staged = status.with_name(status.name + ".new")
        staged.write_text(text, encoding="utf-8")
        os.replace(staged, status)
    last = [0.0]

    def progress(done, total, _rate=0):
        if time.monotonic() - last[0] >= 0.3 or done == total:
            last[0] = time.monotonic()
            write(f"download {done} {total}")
    try:
        write("check 0 0")
        transaction = Transaction(root, "linux-x86_64-compat", entry)
        with lock(transaction.root / ".ufc3mons-update.lock"), \
                (lock(game_lock) if game_lock and game_lock.parent.is_dir() else contextlib.nullcontext()):
            if exists(transaction.work):  # an earlier update this version did not finish confirming
                transaction.accept(current)
                require(not exists(transaction.work), "A previous update needs recovery")
            selected = select_release(current, "linux-x86_64-compat", opener)
            if not selected:
                write("current")
                return
            version, _notes, package, payload = selected
            package["version"] = version

            def stage_test(stage):
                write("test 0 0")
                test(transaction.managed_path(stage, entry))
                write("install 0 0")
            transaction.install(current, package, payload, opener, progress, stage_test=stage_test)
        write(f"ok {version}")
    except (UpdateError, OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        write(f"error {error}")


def accept_job(root, entry, version):
    """The new version opened (its launcher calls this once): the old AppImage kept for rollback is removed."""
    transaction = Transaction(root, "linux-x86_64-compat", entry)
    if not exists(transaction.work):
        return
    with lock(transaction.root / ".ufc3mons-update.lock"):
        transaction.accept(version)


def apply_win_stage(root, current, status, game_lock=None, opener=open_release):
    """Windows hidden stage (no CMD): downloads, extracts and verifies the update into .ufc3mons-update/stage
    while the old launcher stays open and displays progress from `status`. Writes:
      check 0 0 | download <done> <total> | extract <step> <total> | verify 0 0
      staged <version> | current | error <text>"""
    def write(text):
        staged = status.with_name(status.name + ".new")
        staged.write_text(text, encoding="utf-8")
        os.replace(staged, status)
    last = [0.0]

    def progress(done, total, _rate=0):
        if time.monotonic() - last[0] >= 0.25 or done == total:
            last[0] = time.monotonic()
            write(f"download {done} {total}")

    try:
        write("check 0 0")
        transaction = Transaction(root, "windows-x86_64-compat", "UFC3.exe")
        with lock(transaction.root / ".ufc3mons-update.lock"), \
                (lock(game_lock) if game_lock and game_lock.parent.is_dir() else contextlib.nullcontext()):
            if exists(transaction.work):
                if exists(transaction.work / "installed.json"):
                    transaction.accept(current)
                elif not exists(transaction.journal):
                    transaction.check_owner()
                    shutil.rmtree(transaction.work)
                require(not exists(transaction.work), "A previous update needs recovery")
            selected = select_release(current, "windows-x86_64-compat", opener)
            if not selected:
                write("current")
                return
            version, _notes, package, payload_asset = selected
            old = inventory(transaction.root, package_inventory(package["previous"][current], "windows-x86_64-compat", "UFC3.exe"),
                            "windows-x86_64-compat", "UFC3.exe")
            new = inventory(transaction.root, package_inventory(package["files"], "windows-x86_64-compat", "UFC3.exe"),
                            "windows-x86_64-compat", "UFC3.exe")
            transaction.check_stable_entries(new)
            require(not (new.keys() - old.keys()) or
                    not ({n.casefold() for n in new.keys() - old.keys()} & {n.casefold() for n in old}),
                    "Release tries to rename a managed file by case only")
            for name in old.keys() | new.keys():
                installed = transaction.managed_path(transaction.root, name)
                if exists(installed):
                    require(name in old and installed.is_file() and file_digest(installed) == old[name],
                            f"Local or modified file conflicts with update: {name}")
                else:
                    require(name not in old, f"Source file is missing: {name}")
            unpacked = package["unpacked_size"]
            require(type(unpacked) is int and unpacked > 0, "Invalid unpacked package size")
            rollback_size = sum(transaction.managed_path(transaction.root, n).stat().st_size for n in old)
            require(shutil.disk_usage(transaction.root).free >= payload_asset[2] + unpacked + rollback_size + 1024 * 1024,
                    "Not enough space for staging")
            transaction.work.mkdir()
            (transaction.work / "owner").write_text("ufc3mons-update-v1", encoding="utf-8")
            try:
                payload = transaction.work / "download"
                download(payload, payload_asset, opener, progress)
                stage = transaction.work / "stage"
                stage.mkdir()
                with zipfile.ZipFile(payload) as zipped:
                    infos = [info for info in zipped.infolist() if not info.is_dir()]
                    require(len(infos) == len(new) and {info.filename for info in infos} == new.keys(),
                            "ZIP content differs from the trusted inventory")
                    require(sum(info.file_size for info in infos) == unpacked, "Unexpected ZIP size")
                    for idx, info in enumerate(infos, 1):
                        write(f"extract {idx} {len(infos)}")
                        target = member(stage, info.filename)
                        target.parent.mkdir(parents=True, exist_ok=True)
                        with zipped.open(info) as content:
                            copy_data(content, target, info.file_size)
                payload.unlink(missing_ok=True)
                write("verify 0 0")
                for name, digest in new.items():
                    require(file_digest(transaction.managed_path(stage, name)) == digest, f"File failed SHA-256: {name}")
                durable_json(transaction.work / "staged-plan.json",
                             {"current": current, "version": version, "old": old, "new": new})
            except Exception:
                shutil.rmtree(transaction.work, ignore_errors=True)
                raise
        write(f"staged {version}")
    except (UpdateError, OSError, ValueError, KeyError, TypeError, AttributeError, zipfile.BadZipFile) as error:
        write(f"error {error}")


def finish_win_swap(root, launcher_pid, version, game_lock=None):
    """Windows hidden swap (no CMD): waits for the old launcher to exit, swaps staged files with rollback journal,
    starts the new launcher (never the game), and rolls back automatically if the new launcher fails to start."""
    transaction = Transaction(root, "windows-x86_64-compat", "UFC3.exe")
    runtime = bundled_runtime(transaction.root, transaction.target)
    if runtime:
        delegate_windows_update(runtime, sys.argv[1:], hidden=True)
        return
    deadline = time.monotonic() + 60.0
    while launcher_pid and process_running(launcher_pid) and time.monotonic() < deadline:
        time.sleep(0.15)
    try:
        with lock(transaction.root / ".ufc3mons-update.lock"), \
                (lock(game_lock) if game_lock and game_lock.parent.is_dir() else contextlib.nullcontext()):
            transaction.check_owner()
            staged_plan_file = member(transaction.work, "staged-plan.json")
            require(staged_plan_file.is_file(), "Staged update plan is missing")
            staged_plan = decode(staged_plan_file.read_bytes())
            require(staged_plan.get("version") == version, "Staged version mismatch")
            old = inventory(transaction.root, staged_plan["old"], "windows-x86_64-compat", "UFC3.exe")
            new = inventory(transaction.root, staged_plan["new"], "windows-x86_64-compat", "UFC3.exe")
            stage = transaction.work / "stage"
            plan = {"state": "installing", "target": transaction.target, "entry": transaction.entry, "old": old, "new": new}
            durable_json(transaction.journal, plan)
            copy_slot = transaction.work / "backup-in-progress"
            try:
                for name in sorted(old.keys() | new.keys()):
                    installed = transaction.managed_path(transaction.root, name)
                    if name in old and old[name] == new.get(name):
                        require(installed.is_file() and file_digest(installed) == old[name],
                                f"Unchanged managed file moved or was modified: {name}")
                        continue
                    if name in old:
                        require(installed.is_file() and file_digest(installed) == old[name],
                                f"Local file changed before installation: {name}")
                        backup = transaction.managed_path(transaction.work, "backup/" + name)
                        backup.parent.mkdir(parents=True, exist_ok=True)
                        with installed.open("rb") as source:
                            copy_data(source, copy_slot, installed.stat().st_size)
                        shutil.copystat(installed, copy_slot)
                        require(file_digest(copy_slot) == old[name], f"Backup failed SHA-256: {name}")
                        os.replace(copy_slot, backup)
                        sync_directory(backup.parent)
                    if name in new:
                        installed.parent.mkdir(parents=True, exist_ok=True)
                        os.replace(transaction.managed_path(stage, name), installed)
                    else:
                        installed.unlink()
                    sync_directory(installed.parent)
                for name, digest in new.items():
                    require(file_digest(transaction.managed_path(transaction.root, name)) == digest,
                            f"Installed file failed SHA-256: {name}")
                durable_json(transaction.work / "installed.json", {"version": version})
            except Exception:
                transaction.recover()
                start_entry(transaction.root, transaction.target, transaction.entry)
                return
        # Launch the new launcher (never the game). It will call accept-win-job to delete the old backup.
        proc = start_entry(transaction.root, transaction.target, transaction.entry)
        # Wait up to 20s for the new launcher to confirm (accept-win-job removes .ufc3mons-update).
        # If the new launcher exits immediately with an error without confirming, roll back automatically.
        confirm_deadline = time.monotonic() + 20.0
        while time.monotonic() < confirm_deadline:
            if not exists(transaction.work):
                return
            if proc is not None and proc.poll() is not None and proc.returncode != 0:
                break
            time.sleep(0.25)
        if exists(transaction.work) and proc is not None and proc.poll() is not None and proc.returncode != 0:
            with lock(transaction.root / ".ufc3mons-update.lock"):
                if exists(transaction.work):
                    transaction.recover()
            start_entry(transaction.root, transaction.target, transaction.entry)
    except Exception:
        try:
            if exists(transaction.work):
                with lock(transaction.root / ".ufc3mons-update.lock"):
                    transaction.recover()
            start_entry(transaction.root, transaction.target, transaction.entry)
        except Exception:
            pass


def accept_win_job(root, version):
    """Windows: called silently once the new launcher opens. Confirms the new files and deletes the old backup."""
    transaction = Transaction(root, "windows-x86_64-compat", "UFC3.exe")
    if not exists(transaction.work):
        return
    with lock(transaction.root / ".ufc3mons-update.lock"):
        transaction.accept(version)


def start_entry(root, target, entry):
    """After an update the player confirmed in the launcher: opens the new launcher (never the game)."""
    if target.startswith("windows-"):
        config_exe = root / "Launcher-Config.exe"
        cmd = [str(config_exe)] if config_exe.is_file() else [str(root / entry), "--configure"]
        return subprocess.Popen(cmd, cwd=root, creationflags=0x00000008 | 0x00000200)  # detached, new group
    else:
        return subprocess.Popen([str(root / entry), "--configure"], cwd=root, start_new_session=True)


@contextlib.contextmanager
def lock(location):
    check_node(location)
    with location.open("a+b") as file:
        try:
            if os.name == "nt":
                import msvcrt
                file.seek(0)
                msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as error:
            raise UpdateError("An update is already in progress") from error
        yield


def process_running(pid):
    if pid is None:
        return False
    require(pid > 0, "Invalid launcher PID")
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.OpenProcess.argtypes = (wintypes.DWORD, wintypes.BOOL, wintypes.DWORD)
        kernel.OpenProcess.restype = wintypes.HANDLE
        kernel.WaitForSingleObject.argtypes = (wintypes.HANDLE, wintypes.DWORD)
        kernel.CloseHandle.argtypes = (wintypes.HANDLE,)
        handle = kernel.OpenProcess(0x00100000, False, pid)
        if not handle:
            return ctypes.get_last_error() != 87  # ERROR_INVALID_PARAMETER: no such PID.
        try:
            return kernel.WaitForSingleObject(handle, 0) != 0
        finally:
            kernel.CloseHandle(handle)
    try:
        os.kill(pid, 0)
        return True
    except ProcessLookupError:
        return False
    except PermissionError:
        return True


def bundled_runtime(root, target):
    if os.name != "nt" or not target.startswith("windows-"):
        return None
    runtime = root / "data/update-runtime"
    return runtime if Path(sys.executable).resolve().is_relative_to(runtime) else None


def delegate_windows_update(runtime, arguments, hidden=False):
    check_node(runtime)
    directory = Path(tempfile.mkdtemp(prefix="ufc3mons-updater-")).resolve()
    try:
        for source in runtime.iterdir():
            if WINDOWS_RUNTIME_FILE.fullmatch(source.name):
                check_node(source)
                require(source.is_file(), f"Invalid bundled runtime file: {source.name}")
                shutil.copyfile(source, directory / source.name)
        require((directory / "python.exe").is_file(), "Cannot find the bundled Python interpreter")
        script = directory / "ufc_update.py"
        shutil.copyfile(Path(__file__), script)
        host = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"
        environment = os.environ | {
            "UFC3MONS_UPDATE_TEMP": str(directory),
            "UFC3MONS_UPDATE_TEMP_PARENT": str(directory.parent),
            "UFC3MONS_UPDATE_TEMP_FILES": json.dumps([path.name for path in directory.iterdir()]),
            "UFC3MONS_UPDATE_BOOTSTRAP_PID": str(os.getpid()),
            "UFC3MONS_UPDATE_WORKER_ARGS": subprocess.list2cmdline(["-B", str(script), *arguments]),
        }
        if hidden:
            environment["UFC3MONS_UPDATE_HIDDEN"] = "1"
            subprocess.Popen(
                [str(host), "-NoProfile", "-NonInteractive", "-WindowStyle", "Hidden", "-Command", WINDOWS_RUNTIME_SUPERVISOR],
                env=environment, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                creationflags=0x08000000 | 0x00000008,  # CREATE_NO_WINDOW | DETACHED_PROCESS
            )
        else:
            subprocess.Popen([str(host), "-NoProfile", "-NonInteractive", "-Command", WINDOWS_RUNTIME_SUPERVISOR],
                             env=environment, stdin=sys.stdin, stdout=sys.stdout, stderr=sys.stderr)
    except BaseException:
        shutil.rmtree(directory)
        raise


class Transaction:
    def __init__(self, root, target, entry):
        check_node(root)
        self.root = root.resolve(strict=True)
        self.target = target
        self.entry = entry
        if target.startswith("linux-"):
            require(isinstance(entry, str) and entry.lower().endswith(".appimage")
                    and not any(c in entry for c in '/\\\x00:<>|?*"\r\n'),
                    "Invalid existing AppImage filename")
        self.work = member(self.root, ".ufc3mons-update")
        self.journal = self.work / "journal.json"

    def managed_path(self, root, name):
        return member(root, name, self.entry if self.target.startswith("linux-") else None)

    def check_owner(self):
        check_node(self.work)
        owner = member(self.work, "owner")
        require(owner.is_file() and owner.read_text(encoding="utf-8") == "ufc3mons-update-v1",
                "The staging folder is not owned by this updater")

    def read_journal(self):
        check_node(self.journal)
        plan = decode(self.journal.read_bytes())
        require(isinstance(plan, dict) and plan.get("target") == self.target and plan.get("entry") == self.entry,
                "Recovery target mismatch")
        require(plan.get("state") in ("installing", "committed")
                and isinstance(plan.get("old"), dict) and isinstance(plan.get("new"), dict),
                "Invalid recovery journal")
        old = inventory(self.root, plan["old"], self.target, self.entry)
        new = inventory(self.root, plan["new"], self.target, self.entry)
        return plan, old, new

    def check_stable_entries(self, files):
        required = {self.entry} if self.target.startswith("linux-") else WINDOWS_ENTRY
        require(required <= files.keys(), "Release is missing a stable launcher entry point")

    def recover(self):
        if not exists(self.work):
            return
        self.check_owner()
        if not exists(self.journal):
            # Staging began before the install plan was armed.
            require(not exists(self.work / "backup"), "Update staging has no recovery journal")
            shutil.rmtree(self.work)
            return
        plan, old, new = self.read_journal()

        if plan["state"] == "installing":
            for name in reversed(sorted(old.keys() | new.keys())):
                installed = self.managed_path(self.root, name)
                backup = self.managed_path(self.work, "backup/" + name)
                if exists(backup):
                    require(file_digest(backup) == old.get(name), f"Rollback backup changed: {name}")
                    if exists(installed):
                        require(installed.is_file(), f"Rollback would overwrite a local change: {name}")
                        actual = file_digest(installed)
                        if actual == old[name]:
                            continue
                        require(actual == new.get(name), f"Rollback would overwrite a local change: {name}")
                    os.replace(backup, installed)
                    sync_directory(installed.parent)
                elif name not in old and exists(installed):
                    require(installed.is_file() and file_digest(installed) == new.get(name),
                            f"Rollback would delete a local change: {name}")
                    installed.unlink()
                    sync_directory(installed.parent)
                elif name in old:
                    require(installed.is_file() and file_digest(installed) == old[name],
                            f"Missing original managed file during rollback: {name}")
        else:
            for name, digest in new.items():
                installed = self.managed_path(self.root, name)
                require(installed.is_file() and file_digest(installed) == digest,
                        f"Committed installation failed verification: {name}")
        shutil.rmtree(self.work)
        sync_directory(self.root)

    def install(self, current, package, package_asset, opener, progress, checkpoint=lambda _name: None,
                stage_test=lambda _stage: None):
        def package_files(files):
            return inventory(self.root, package_inventory(files, self.target, self.entry), self.target, self.entry)
        new = package_files(package["files"])
        if self.target.startswith("linux-"):
            # SavageWind-style AppImage replacement: allow updating any existing AppImage (even if current version
            # is not listed in `previous` or was built/renamed locally) by recording its actual digest for rollback.
            installed_entry = self.managed_path(self.root, self.entry)
            require(exists(installed_entry) and installed_entry.is_file(), f"Source file is missing: {self.entry}")
            prev_map = package.get("previous", {})
            if current in prev_map:
                old = package_files(prev_map[current])
                require(file_digest(installed_entry) == old[self.entry],
                        f"Local or modified file conflicts with update: {self.entry}")
            else:
                old = {self.entry: file_digest(installed_entry)}
        else:
            old = package_files(package["previous"][current])
        if bundled_runtime(self.root, self.target):
            require(not any(name.startswith("data/update-runtime/") and old.get(name) != new.get(name)
                            for name in old.keys() | new.keys()),
                    "The update worker is still running from the installation.")
        self.check_stable_entries(new)
        require(not (new.keys() - old.keys()) or
                not ({name.casefold() for name in new.keys() - old.keys()} & {name.casefold() for name in old}),
                "Release tries to rename a managed file by case only")
        for name in old.keys() | new.keys():
            installed = self.managed_path(self.root, name)
            if exists(installed):
                require(name in old and installed.is_file() and file_digest(installed) == old[name],
                        f"Local or modified file conflicts with update: {name}")
            else:
                require(name not in old, f"Source file is missing: {name}")
        unpacked = package["unpacked_size"]
        require(type(unpacked) is int and unpacked > 0, "Invalid unpacked package size")
        rollback_size = sum(self.managed_path(self.root, name).stat().st_size for name in old)
        require(shutil.disk_usage(self.root).free >= package_asset[2] + unpacked + rollback_size + 1024 * 1024,
                "Not enough space for staging")
        self.work.mkdir()
        (self.work / "owner").write_text("ufc3mons-update-v1", encoding="utf-8")
        try:
            payload = self.work / "download"
            download(payload, package_asset, opener, progress)
            stage = self.work / "stage"
            stage.mkdir()
            if self.target.startswith("linux-"):
                require(unpacked == package_asset[2], "AppImage size is inconsistent")
                target = self.managed_path(stage, self.entry)
                os.replace(payload, target)
                target.chmod(0o755)
            else:
                with zipfile.ZipFile(payload) as zipped:
                    infos = [info for info in zipped.infolist() if not info.is_dir()]
                    require(len(infos) == len(new) and {info.filename for info in infos} == new.keys(),
                            "ZIP content differs from the trusted inventory")
                    require(sum(info.file_size for info in infos) == unpacked, "Unexpected ZIP size")
                    for info in infos:
                        target = member(stage, info.filename)
                        target.parent.mkdir(parents=True, exist_ok=True)
                        with zipped.open(info) as content:
                            copy_data(content, target, info.file_size)
            for name, digest in new.items():
                require(file_digest(self.managed_path(stage, name)) == digest, f"File failed SHA-256: {name}")
            stage_test(stage)  # the new version opened once before it replaces anything
            plan = {"state": "installing", "target": self.target, "entry": self.entry, "old": old, "new": new}
            durable_json(self.journal, plan)
            copy_slot = self.work / "backup-in-progress"
            for name in sorted(old.keys() | new.keys()):
                installed = self.managed_path(self.root, name)
                if name in old and old[name] == new.get(name):
                    # Windows may still have the unchanged bundled interpreter mapped.
                    require(installed.is_file() and file_digest(installed) == old[name],
                            f"Unchanged managed file moved or was modified: {name}")
                    continue
                if name in old:
                    require(installed.is_file() and file_digest(installed) == old[name],
                            f"Local file changed before installation: {name}")
                    backup = self.managed_path(self.work, "backup/" + name)
                    backup.parent.mkdir(parents=True, exist_ok=True)
                    linked = False
                    if self.target.startswith("linux-"):
                        try:
                            os.link(installed, backup)
                            linked = True
                        except OSError:
                            linked = False
                    if not linked:
                        with installed.open("rb") as source:
                            copy_data(source, copy_slot, installed.stat().st_size)
                        shutil.copystat(installed, copy_slot)
                        require(file_digest(copy_slot) == old[name], f"Backup failed SHA-256: {name}")
                        os.replace(copy_slot, backup)
                    sync_directory(backup.parent)
                    if not linked:
                        require(file_digest(installed) == old[name], f"Local file changed during backup: {name}")
                else:
                    require(not exists(installed), f"Local file appeared during installation: {name}")
                if name in new:
                    installed.parent.mkdir(parents=True, exist_ok=True)
                    os.replace(self.managed_path(stage, name), installed)
                else:
                    installed.unlink()
                sync_directory(installed.parent)
                checkpoint(name)
            for name, digest in new.items():
                require(file_digest(self.managed_path(self.root, name)) == digest, f"Installed file failed SHA-256: {name}")
            # Keep rollback available until the new front door explicitly acknowledges a working start.
            durable_json(self.work / "installed.json", {"version": package["version"]})
        except Exception:
            self.recover()
            raise

    def accept(self, version):
        check_node(self.journal)
        receipt = member(self.work, "installed.json")
        if not exists(receipt):
            return
        self.check_owner()
        require(decode(receipt.read_bytes())["version"] == version, "Trial launch version does not match")
        plan, _, new = self.read_journal()
        self.check_stable_entries(new)
        for name, digest in new.items():
            require(file_digest(self.managed_path(self.root, name)) == digest, f"Trial installation changed: {name}")
        plan["state"] = "committed"
        durable_json(self.journal, plan)
        self.recover()


def cli():
    if sys.argv[1:2] == ["textures"]:  # textures <folder> <launcher pid>
        textures_job(Path(sys.argv[2]), int(sys.argv[3]))
        return
    if sys.argv[1:2] == ["apply-job"]:  # apply-job <root> <entry> <current version> <status file> [<game lock>]
        apply_job(Path(sys.argv[2]), sys.argv[3], sys.argv[4], Path(sys.argv[5]),
                  Path(sys.argv[6]) if len(sys.argv) > 6 else None)
        return
    if sys.argv[1:2] == ["accept-job"]:  # accept-job <root> <entry> <version>
        accept_job(Path(sys.argv[2]), sys.argv[3], sys.argv[4])
        return
    if sys.argv[1:2] == ["apply-win-stage"]:  # apply-win-stage <root> <current> <status> [<game lock>]
        apply_win_stage(Path(sys.argv[2]), sys.argv[3], Path(sys.argv[4]),
                        Path(sys.argv[5]) if len(sys.argv) > 5 else None)
        return
    if sys.argv[1:2] == ["finish-win-swap"]:  # finish-win-swap <root> <launcher pid> <version> [<game lock>]
        finish_win_swap(Path(sys.argv[2]), int(sys.argv[3]), sys.argv[4],
                        Path(sys.argv[5]) if len(sys.argv) > 5 else None)
        return
    if sys.argv[1:2] == ["accept-win-job"]:  # accept-win-job <root> <version>
        accept_win_job(Path(sys.argv[2]), sys.argv[3])
        return
    if sys.argv[1:2] == ["textures-probe"]:  # textures-probe <folder> <status file>
        texture_probe_job(Path(sys.argv[2]), Path(sys.argv[3]))
        return
    if sys.argv[1:2] == ["probe"]:  # probe <status file> <current version> <target>
        probe_job(Path(sys.argv[2]), sys.argv[3], sys.argv[4])
        return
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=("check", "apply", "recover", "accept"))
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--target", choices=("windows-x86_64-compat", "linux-x86_64-compat"), required=True)
    parser.add_argument("--entry", help="Existing AppImage filename, including the extension")
    parser.add_argument("--current", required=True)
    parser.add_argument("--launcher-pid", type=int)
    parser.add_argument("--game-lock", type=Path)
    parser.add_argument("--pause", action="store_true")
    parser.add_argument("--yes", action="store_true", help="apply: the player already confirmed in the launcher")
    args = parser.parse_args()
    entry = args.entry if args.target.startswith("linux-") else "UFC3.exe"
    require(entry and (args.target.startswith("windows-") or entry.lower().endswith(".appimage")),
            "The current AppImage filename is required")
    transaction = Transaction(args.root, args.target, entry)
    if args.operation in ("apply", "recover"):
        runtime = bundled_runtime(transaction.root, transaction.target)
        if runtime:
            delegate_windows_update(runtime, sys.argv[1:])
            return True

    def game_guard():
        if args.game_lock and args.game_lock.parent.is_dir():
            return lock(args.game_lock)
        return contextlib.nullcontext()
    if args.operation in ("recover", "accept"):
        if args.operation == "recover":
            require(input("Close the launcher and game. Restore the previous installation? [y/N] ").lower() == "y",
                    "Recovery cancelled")
            require(not process_running(args.launcher_pid), "Close the launcher and try again")
            with lock(transaction.root / ".ufc3mons-update.lock"), game_guard():
                transaction.recover()
        else:
            require(input("Have you verified that the new version opens? [y/N] ").lower() == "y",
                    "Confirmation cancelled")
            with lock(transaction.root / ".ufc3mons-update.lock"):
                transaction.accept(args.current)
        return
    selected = select_release(args.current, args.target)
    if not selected:
        print("The installed version is current.")
        return
    version, notes, package, payload = selected
    print(f"UFC3MONS {version}  |  {payload[2]} bytes\n{notes}")
    if args.operation == "check":
        return
    if args.yes:  # the launcher closes itself after asking
        deadline = time.monotonic() + 60
        while process_running(args.launcher_pid) and time.monotonic() < deadline:
            time.sleep(0.5)
    else:
        require(input("Close the launcher and game. Install this update now? [y/N] ").lower() == "y",
                "Update cancelled")
    require(not process_running(args.launcher_pid), "Close the launcher and try again")
    package["version"] = version
    with lock(transaction.root / ".ufc3mons-update.lock"), game_guard():
        require(not exists(transaction.work), "A previous update needs recovery or confirmation")
        transaction.install(args.current, package, payload, open_release,
                            lambda count, total, rate: print(f"{count}/{total} bytes  {rate} B/s", flush=True))
    print("Update installed. Confirm that it opens, then run accept with the new version, or recover to roll back.")
    if args.yes:
        start_entry(transaction.root, transaction.target, entry)


if __name__ == "__main__":
    exit_code = 0
    delegated = False
    try:
        delegated = cli()
    except (UpdateError, OSError, EOFError, ValueError, KeyError, TypeError, zipfile.BadZipFile) as error:
        print(f"UFC3MONS update: {error}", file=sys.stderr)
        exit_code = 1
    if not delegated and "--pause" in sys.argv:
        try:
            input("Press Enter to close. ")
        except EOFError:
            pass
    sys.exit(exit_code)
