# Assembles the 4.1 package: setup, Ptah engine, mods as installed on this PC with the shipped settings,
# Windows assets, icon previews and COMPONENTS.sha256.
#   python tools/make_package.py <old release> <setup exe> <ptah app folder> <machine mods .reg> <resources> <out>
import argparse, hashlib, os, re, shutil
from pathlib import Path
from ptah_runtime import runtime_manifest
from check_icon_package import check_icons

parser = argparse.ArgumentParser(description='Build from a Windhawk snapshot or the existing local development inputs.')
for name in ('old', 'setup', 'ptah', 'machine_reg', 'res', 'out'):
    parser.add_argument(name)
parser.add_argument('--snapshot', help='Frozen Windhawk folder with Engine, ModsSource and the public anubis-stub.wh.cpp')
parser.add_argument('--defaults', help='Reviewed UTF-16 settings export. No live settings fallback.')
parser.add_argument('--lock', help='Input fingerprints of a reviewed build. Any difference refuses the build.')
args = parser.parse_args()
old, setup, ptah, machine_reg, res, out = args.old, args.setup, args.ptah, args.machine_reg, args.res, args.out
if bool(args.snapshot) != bool(args.defaults):
    parser.error('--snapshot and --defaults must be supplied together')
data = args.snapshot or r'C:\ProgramData\Windhawk'
def fingerprints():
    """One line per input file: SHA-256, the input it belongs to and its path inside it."""
    roots = [('old-' + d, os.path.join(old, d)) for d in ('Mods', 'Tools', 'WindowsAssets')]
    roots += [('old-taskbar', os.path.join(old, 'AnkhCore_Taskbar_Profile.reg')), ('setup', setup), ('ptah', ptah),
              ('inventory', machine_reg), ('icons', os.path.join(res, 'IconPreviews')), ('script', os.path.abspath(__file__))]
    if args.snapshot:
        roots += [('snapshot', args.snapshot), ('defaults', args.defaults)]
    lines = []
    for label, path in roots:
        if os.path.isfile(path):
            files = [(path, '')]
        else:
            files = [(os.path.join(r, f), os.path.relpath(os.path.join(r, f), path).replace(os.sep, '/'))
                     for r, _, fs in os.walk(path) for f in fs]
        lines += ['%s  %s  %s' % (hashlib.sha256(Path(full).read_bytes()).hexdigest(), label, rel) for full, rel in files]
    return '\n'.join(sorted(lines, key=lambda line: line[66:])) + '\n'


runtime_manifest(ptah)  # refuse an incomplete runtime before creating the output
check_icons(Path(res, 'IconPreviews'))
assert not os.path.exists(out), out
inputs = fingerprints()
if args.lock:
    reviewed_inputs = Path(args.lock).read_text(encoding='utf-8')
    if reviewed_inputs != inputs:
        changed = sorted(set(reviewed_inputs.splitlines()) ^ set(inputs.splitlines()))
        raise SystemExit('Inputs differ from the reviewed lock:\n  ' + '\n  '.join(line[66:] for line in changed[:20]))
wh = os.path.join(out, 'Windhawk')
os.makedirs(wh)

shutil.copy(setup, os.path.join(out, 'AnkhCore_Installer.exe'))
shutil.copy(os.path.join(old, 'AnkhCore_Taskbar_Profile.reg'), out)
for d in ('Mods', 'Tools', 'WindowsAssets'):
    shutil.copytree(os.path.join(old, d), os.path.join(out, d))
shutil.copytree(os.path.join(res, 'IconPreviews'), os.path.join(out, 'IconThemes'))
shutil.copytree(ptah, os.path.join(wh, 'app'))
Path(wh, 'Runtime.sha256').write_bytes(runtime_manifest(ptah).encode('ascii'))
Path(wh, 'app', 'NOTICE.txt').write_text(
    'AnkhCore Ptah is the mod engine of Windhawk by Ramen Software (m417z), without its window and compiler.\n'
    'Licence: GNU GPL v3. Source: https://github.com/ramensoftware/windhawk\n')


def sections(path):
    text = Path(path).read_bytes().decode('utf-16')
    got = {}
    for block in re.split(r'\r?\n(?=\[)', text):
        if block.startswith('['):
            key = block[1:block.index(']')]
            got[key] = block[block.index(']') + 1:].strip('\r\n')
    return got


ROOT = r'HKEY_LOCAL_MACHINE\SOFTWARE\Windhawk\Engine\Mods'
shipped = sections(args.defaults or os.path.join(old, 'Windhawk', 'Windhawk_Mods_Settings.reg'))
machine = sections(machine_reg)
ids = sorted(k[len(ROOT) + 1:] for k in machine if k.startswith(ROOT + '\\') and '\\' not in k[len(ROOT) + 1:])
result = ['Windows Registry Editor Version 5.00', '', '[%s]' % ROOT, '']
missing = []
# 4.1.0.5: mods rebuilt outside C:\ProgramData (it needs admin): (source, 64-bit DLL, version) replace the installed ones in the
# package; a 32-bit DLL of the same name in the sibling folder "32" goes with it.
# 4.6: the Excel mod 1.2 is for another PC and is not installed here (owner, 2026-12-14).
BUILT = {'local@office-light-colors': (r'D:\Ankhcore\Mods\local@office-light-colors.wh.cpp',
                                       r'D:\Ankhcore\Mods\diagnostics-office\built-1.2\64\local@office-light-colors_1.2.dll', '1.2'),
         # 4.5.9.9: the Jelly preset merged over the released source (the copy installed on this PC was built from an older one)
         'local@wobbly-windows': (r'D:\Ankhcore\Mods\diagnostics-wobbly\merged\local@wobbly-windows.wh.cpp',
                                  r'D:\Ankhcore\Mods\diagnostics-wobbly\built\64\local@wobbly-windows_0.115.4.3_420015.dll', '0.115.4.3'),
         # the "AnkhCore only" choice of the light mod
         'local@explorer-reveal-glow': (r'D:\Ankhcore\Mods\diagnostics-glow\1.0.4\local@explorer-reveal-glow.wh.cpp',
                                        r'D:\Ankhcore\Mods\diagnostics-glow\1.0.4\64\local@explorer-reveal-glow_1.0.4_866063.dll', '1.0.4')}
STUB = {'local@anubis-windows-animations': r'D:\Ankhcore\release-inputs\windhawk-3.1\private\anubis-stub_6.0.3.wh.cpp'}
if args.snapshot:
    STUB['local@anubis-windows-animations'] = os.path.join(data, 'anubis-stub.wh.cpp')
for mod in ids:
    base = machine[ROOT + '\\' + mod]
    if args.snapshot:
        # Only take the binary name from the inventory. Flags and paths must come from reviewed defaults.
        reviewed = shipped[ROOT + '\\' + mod]
        binary = re.search(r'^"LibraryFileName"="([^"\\/:\r\n]+\.dll)"\r?$', base, re.M)
        if not binary or not re.fullmatch(r'[\w@.-]+', mod):
            raise ValueError('Invalid mod inventory entry: ' + mod)
        base, count = re.subn(r'^"LibraryFileName"="[^"]*"', lambda _: binary.group().rstrip(), reviewed, flags=re.M)
        if count != 1:
            raise ValueError('Expected one reviewed library entry for ' + mod)
    dll = re.search(r'"LibraryFileName"="([^"]+)"', base).group(1)
    if mod in BUILT:
        bsrc, bdll, bver = BUILT[mod]
        new = os.path.basename(bdll)
        base = base.replace('"LibraryFileName"="%s"' % dll, '"LibraryFileName"="%s"' % new)
        base = re.sub(r'^"Version"="[^"]*"', lambda _: '"Version"="%s"' % bver, base, flags=re.M)
        os.makedirs(os.path.join(wh, 'Mods64'), exist_ok=True)
        os.makedirs(os.path.join(wh, 'ModsSource'), exist_ok=True)
        shutil.copy(bdll, os.path.join(wh, 'Mods64', new))
        dll32 = os.path.join(os.path.dirname(os.path.dirname(bdll)), '32', new)
        if os.path.exists(dll32):
            os.makedirs(os.path.join(wh, 'Mods32'), exist_ok=True)
            shutil.copy(dll32, os.path.join(wh, 'Mods32', new))
        shutil.copy(bsrc, os.path.join(wh, 'ModsSource', mod + '.wh.cpp'))
        result += ['[%s\\%s]' % (ROOT, mod), base, '']
        key = '%s\\%s\\Settings' % (ROOT, mod)
        if not args.snapshot and key in machine:
            result += [key.join(['[', ']']), machine[key], '']
        print('built here:', mod, new)
        continue
    found = False
    for arch in ('64', '32'):
        src = os.path.join(data, 'Engine', 'Mods', arch, dll)
        if os.path.exists(src):
            os.makedirs(os.path.join(wh, 'Mods' + arch), exist_ok=True)
            shutil.copy(src, os.path.join(wh, 'Mods' + arch, dll))
            found = True
    source = os.path.join(data, 'ModsSource', mod + '.wh.cpp')
    # Anubis ships as its compiled DLLs + a public stub (notices, description, settings schema), never its program source,
    # even when this PC holds the full source.
    if mod in STUB:
        source = STUB[mod]
    elif not os.path.exists(source):   # the engine has the library but this PC lost the source: the previous package's
        source = os.path.join(old, 'Windhawk', 'ModsSource', mod + '.wh.cpp')
    if not found or not os.path.exists(source):
        missing.append(mod)
        continue
    os.makedirs(os.path.join(wh, 'ModsSource'), exist_ok=True)
    shutil.copy(source, os.path.join(wh, 'ModsSource', mod + '.wh.cpp'))
    result += ['[%s\\%s]' % (ROOT, mod), base, '']
    # Settings: exactly this PC's (owner, 2026-12-12); the previous package's only for a mod with none here.
    key = '%s\\%s\\Settings' % (ROOT, mod)
    if not args.snapshot and key in machine:
        result += [key.join(['[', ']']), machine[key], '']
    else:
        for name in (mod, mod.replace('local@', '')):
            old_key = '%s\\%s\\Settings' % (ROOT, name)
            if old_key in shipped:
                result += [key.join(['[', ']']), shipped[old_key], '']
                break
assert not missing, missing

# 4.1.0.4: settings that must be in the package whatever the previous release shipped.
FORCED = {'local@office-light-colors': ['"myProgram"=""', '"themeMode"="light"', '"autoDetect"=dword:00000001'],
          'local@system-apps-glass': ['"tintOpacity"=dword:0000002c'],
          'local@translucent-windows': ['"ExcludedProcesses[0].target"="WindowsTerminal.exe"']}
for mod, lines in FORCED.items():
    head = '[%s\\%s\\Settings]' % (ROOT, mod)
    if head not in result:
        result += [head, '', '']
    i = result.index(head) + 1
    names = tuple(l.split('=')[0] + '=' for l in lines)
    kept = [l for l in result[i].splitlines() if l and not l.startswith(names)]
    result[i] = '\r\n'.join(kept + lines)
Path(wh, 'Windhawk_Mods_Settings.reg').write_bytes('\r\n'.join(result).replace('\r\r', '\r').encode('utf-16'))

manifest = []
for root, dirs, files in os.walk(out):
    dirs.sort()
    for f in sorted(files):
        full = os.path.join(root, f)
        rel = os.path.relpath(full, out)
        if rel.split(os.sep)[0] in ('Windhawk', 'IconThemes', 'Mods', 'Tools', 'WindowsAssets') or rel.endswith('.reg'):
            manifest.append('%s  %s' % (hashlib.sha256(Path(full).read_bytes()).hexdigest(), rel))
Path(out, 'COMPONENTS.sha256').write_text('\n'.join(manifest) + '\n', encoding='utf-8', newline='\r\n')
size = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(out) for f in fs)
print('%d mods, %.0f MB' % (len(ids), size / 1048576))
Path(out + '.inputs.sha256').write_text(inputs, encoding='utf-8', newline='\n')

# Pack everything beside the installer; the setup unpacks Core to the root and X.ankhcore to root\X.
import subprocess
tool = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'build-pack', 'ankpack_tool.exe')
for d in ('Windhawk', 'IconThemes', 'Mods', 'Tools', 'WindowsAssets'):
    subprocess.run([tool, 'pack', os.path.join(out, d), os.path.join(out, d + '.ankhcore')], check=True)
    shutil.rmtree(os.path.join(out, d))
core = os.path.join(out, 'core.tmp')
os.makedirs(core)
for f in ('COMPONENTS.sha256', 'AnkhCore_Taskbar_Profile.reg'):
    shutil.move(os.path.join(out, f), os.path.join(core, f))
subprocess.run([tool, 'pack', core, os.path.join(out, 'Core.ankhcore')], check=True)
shutil.rmtree(core)
