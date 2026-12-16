"""Check a staged AnkhCore tree without installing it or running its binaries."""
from pathlib import Path, PureWindowsPath
from hashlib import sha256
import re
import subprocess


def staged_health(folder, verifier, expected_version):
    if not folder or not expected_version:
        return "MISSING", "provide --staged and --version"
    root = Path(folder).resolve()
    index = root / "installed-files.sha256"
    if not index.is_file() or not index.resolve().is_relative_to(root):
        return "MISSING", "no local package index"
    try:
        lines = index.read_text(encoding="utf-8-sig").splitlines()
        if not lines or lines[0] != "version=" + expected_version:
            return "FAIL", "wrong package version"
        seen = set()
        for entry in lines[1:]:
            if not entry.strip():
                continue
            digest, sep, name = entry.partition("  ")
            path = PureWindowsPath(name)
            if (not sep or not re.fullmatch("[0-9a-fA-F]{64}", digest)
                    or path.anchor or ".." in path.parts or ":" in name or not path.parts):
                return "FAIL", "invalid index entry"
            key = path.as_posix().casefold()
            file = root.joinpath(*path.parts)
            if key in seen or not file.resolve().is_relative_to(root):
                return "FAIL", "duplicate or external path"
            if not file.is_file():
                return "FAIL", "missing " + name
            seen.add(key)
            actual = sha256()
            with file.open("rb") as stream:
                for block in iter(lambda: stream.read(1024 * 1024), b""):
                    actual.update(block)
            if actual.hexdigest() != digest.lower():
                return "FAIL", "digest mismatch " + name
        required = {"ankhcore.exe", "anubis/proverbs.json", "anubis/capabilities.json", "anubis/capabilities.json.sig"}
        if required - seen:
            return "FAIL", "unlisted " + ", ".join(sorted(required - seen))
        if not Path(verifier).is_file():
            return "MISSING", "build the local verification tool first"
        checked = subprocess.run([str(verifier), str(root / "Anubis/capabilities.json")],
                                 capture_output=True, timeout=10, check=False)
        if checked.returncode:
            return "FAIL", "capability signature or schema"
        return "PASS", "%d indexed files and capability signature" % len(seen)
    except (OSError, UnicodeError, ValueError, RuntimeError, subprocess.TimeoutExpired) as error:
        return "FAIL", str(error)
