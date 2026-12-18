"""Generate a fingerprint for the exact runtime used to build a mod pack."""
from hashlib import sha256
from pathlib import Path

RUNTIME_FILES = (
    "windhawk.exe",
    "windhawk-core.dll",
    "windhawk-mod.exe",
    "windhawk-mod-uiaccess.exe",
    "windhawk-mod-elevated.exe",
    "windhawk.ini",
    "Engine/2.0.0/engine.ini",
    *(f"Engine/2.0.0/{arch}/{name}" for arch in ("32", "64")
      for name in ("windhawk.dll", "msdia140_windhawk.dll", "symsrv_windhawk.dll", "symsrv.yes")),
    *(f"ModsRuntime/{arch}/{name}" for arch in ("32", "64")
      for name in ("windhawk-mod-shim.dll", "libc++.whl", "libunwind.whl")),
)


def runtime_manifest(app):
    app = Path(app)
    rows = []
    for name in RUNTIME_FILES:
        path = app / name
        if not path.is_file():
            raise ValueError(f"Missing Windhawk runtime file: {path}")
        rows.append(f"{sha256(path.read_bytes()).hexdigest()}  {name}\n")
    return "".join(rows)
