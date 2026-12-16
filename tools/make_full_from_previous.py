# A full package from this PC's mods: Windhawk.ankhcore and Core.ankhcore are rebuilt, every other pack of the
# previous release is reused byte for byte.
#   python tools/make_full_from_previous.py <made package> <previous release>
import hashlib, os, shutil, subprocess, sys

made, prev = sys.argv[1:3]
tool = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'build-pack', 'ankpack_tool.exe')
work = made + '_core'
shutil.rmtree(work, ignore_errors=True)
subprocess.run([tool, 'unpack', os.path.join(made, 'Core.ankhcore'), work], check=True)
old = made + '_oldcore'
shutil.rmtree(old, ignore_errors=True)
subprocess.run([tool, 'unpack', os.path.join(prev, 'Core.ankhcore'), old], check=True)


def lines(d):
    return [l for l in open(os.path.join(d, 'COMPONENTS.sha256'), encoding='utf-8-sig').read().splitlines() if l]


def is_windhawk(line):
    return line.split('  ', 1)[1].startswith('Windhawk' + os.sep)


keep = [l for l in lines(old) if not is_windhawk(l)]
keep += [l for l in lines(work) if is_windhawk(l)]
open(os.path.join(work, 'COMPONENTS.sha256'), 'w', encoding='utf-8', newline='\r\n').write('\n'.join(keep) + '\n')
shutil.copy(os.path.join(old, 'AnkhCore_Taskbar_Profile.reg'), work)
os.remove(os.path.join(made, 'Core.ankhcore'))
subprocess.run([tool, 'pack', work, os.path.join(made, 'Core.ankhcore')], check=True)
for name in ('IconThemes', 'Mods', 'Tools', 'WindowsAssets'):
    shutil.copy(os.path.join(prev, name + '.ankhcore'), made)
shutil.rmtree(work)
shutil.rmtree(old)
