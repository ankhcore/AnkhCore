"""Runs the installer sandbox from inside a component package built now for this candidate, so INS-3 is run and not skipped.

  python tools/test_ins3.py --setup <AnkhSetup_TEST.exe> --app <AnkhCore_TEST.exe> --inputs <AnkhCore folder> --out <new folder>

<AnkhCore folder> is the one that holds release-inputs, "Icon pack" and AnkhCore_Taskbar_Profile.reg. The package is
made by tools/pack_components.py, which refuses a folder that is not empty. The exit code is the sandbox's own.
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    for name in ('setup', 'app', 'inputs', 'out'):
        ap.add_argument('--' + name, required=True)
    a = ap.parse_args()
    inputs, out = Path(a.inputs), Path(a.out).resolve()
    mod = inputs / 'Icon pack' / 'Resource-Redirect-1.3.wh.cpp'
    packed = subprocess.run([sys.executable, str(ROOT / 'tools' / 'pack_components.py'), '--setup', a.setup,
                             '--themes', str(inputs / 'release-inputs' / 'icon-themes' / 'IconThemes'),
                             '--mod', str(mod), '--mod-original', str(mod),
                             '--reg', str(inputs / 'AnkhCore_Taskbar_Profile.reg'), '--out', str(out)])
    if packed.returncode:
        return packed.returncode
    shutil.copy(a.app, out / 'AnkhCore_TEST.exe')   # the engine-stop check runs the program beside the test setup
    env = {k: v for k, v in os.environ.items() if k != 'ANKH_COMPONENT_ROOT'}
    return subprocess.run([str(out / os.path.basename(a.setup)), '--sandbox-test'], env=env).returncode


if __name__ == '__main__':
    sys.exit(main())
