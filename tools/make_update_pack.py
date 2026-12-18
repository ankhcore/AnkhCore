# The in-app update pack: every mod of the new full package (libraries, sources, settings), so an updating PC gets the
# same mods as a new one. The installer only adds what is missing to a mod the person already has (eng_modsupdate.h).
#   python tools/make_update_pack.py <unpacked new Windhawk pack> <out Core.ankhcore>
import hashlib, os, shutil, subprocess, sys
from pathlib import Path
from ptah_runtime import runtime_manifest

new, out = sys.argv[1:3]
tool = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'build-pack', 'ankpack_tool.exe')
work = out + '_work'
# Validate the runtime before touching the staging directory.
runtime = runtime_manifest(Path(new) / "app")
shutil.rmtree(work, ignore_errors=True)
wh = os.path.join(work, 'Windhawk')
shutil.copytree(new, wh, ignore=lambda d, names: ['app'] if os.path.samefile(d, new) else [])

# The update omits app binaries. Record the exact runtime expected by its DLLs.
(Path(wh) / "Runtime.sha256").write_bytes(runtime.encode("ascii"))

lines = []
for root, _, files in os.walk(work):
    for f in sorted(files):
        full = os.path.join(root, f)
        lines.append('%s  %s' % (hashlib.sha256(open(full, 'rb').read()).hexdigest(), os.path.relpath(full, work)))
open(os.path.join(work, 'COMPONENTS.sha256'), 'w', newline='\r\n').write('\n'.join(lines) + '\n')
subprocess.run([tool, 'pack', work, out], check=True)
shutil.rmtree(work)
print(len(lines), 'files')
