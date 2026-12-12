#!/usr/bin/env python3
"""Check local scan evidence against the exact files in a release staging directory."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

REQUIRED_TESTS = frozenset(("reborn", "original", "career", "fighter_creation", "windows", "linux"))
SHA256 = re.compile(r"[0-9a-f]{64}")


def inventory(root: Path) -> dict[str, Path]:
    if not root.is_dir() or root.is_symlink():
        raise ValueError("Release staging must be a regular directory.")
    result = {}
    pending = [root]
    while pending:
        for path in pending.pop().iterdir():
            if path.is_symlink() or getattr(path, "is_junction", lambda: False)():
                raise ValueError(f"Linked file in release staging: {path.relative_to(root)}")
            if path.is_dir():
                pending.append(path)
            elif path.is_file():
                result[path.relative_to(root).as_posix()] = path
            else:
                raise ValueError(f"Unsupported release entry: {path.relative_to(root)}")
    return result


def check_release(root: Path, evidence: dict) -> list[str]:
    errors = []
    if evidence.get("format") != 1:
        errors.append("Unsupported evidence version.")
    if evidence.get("virustotal_available") is not True:
        errors.append("VirusTotal availability was not confirmed.")
    if evidence.get("pgo") is not True:
        errors.append("PGO is required.")
    # 1.13: the user waived LTO on 2026-12-05 (measured tie in the renderer, ThinLTO rejected in 1.11).
    # Without LTO the evidence has to name that decision.
    if evidence.get("lto") is not True and not str(evidence.get("lto_waiver") or "").strip():
        errors.append("LTO is required unless the user waived it (lto_waiver).")
    tests = evidence.get("tests")
    for test in sorted(REQUIRED_TESTS):
        if not isinstance(tests, dict) or tests.get(test) != "passed":
            errors.append(f"Required test did not pass: {test}.")

    files = inventory(root)
    top_level = {path.suffix.casefold() for name, path in files.items() if "/" not in name}
    if not {".zip", ".appimage"} <= top_level:
        errors.append("A Windows ZIP and a Linux AppImage are required.")
    scans = evidence.get("files")
    if not files or not isinstance(scans, dict):
        return errors + ["The release or the file evidence is empty or invalid."]
    for path in sorted(scans.keys() - files.keys()):
        errors.append(f"Scan evidence contains a file outside this release: {path}.")
    for name, path in sorted(files.items()):
        proof = scans.get(name)
        if not isinstance(proof, dict):
            errors.append(f"No scan evidence: {name}.")
            continue
        analyzed_hash = proof.get("sha256")
        with path.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        if not isinstance(analyzed_hash, str) or not SHA256.fullmatch(analyzed_hash) or analyzed_hash != digest:
            errors.append(f"SHA-256 mismatch: {name}.")
        if proof.get("status") != "completed":
            errors.append(f"Scan is not complete: {name}.")
        for classification in ("malicious", "suspicious"):
            count = proof.get(classification)
            if type(count) is not int or count != 0:
                errors.append(f"Scan has detections or missing {classification} count: {name}.")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("staging", type=Path)
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    try:
        evidence = json.loads(args.evidence.read_text(encoding="utf-8"))
        if not isinstance(evidence, dict):
            raise ValueError("Expected an evidence object.")
        errors = check_release(args.staging, evidence)
    except (OSError, ValueError) as error:
        errors = [str(error)]
    if errors:
        print("Release blocked:", *errors, sep="\n- ", file=sys.stderr)
        return 1
    print("Release evidence matches the staging directory.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
