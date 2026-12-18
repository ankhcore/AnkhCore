"""Exercise package staging using synthetic inputs, without the release packer or system mods."""
from pathlib import Path
from check_icon_package import check_icons
from ptah_runtime import RUNTIME_FILES
import runpy
import sys
import tempfile
import unittest
from unittest.mock import patch


class SnapshotPackage(unittest.TestCase):
    def test_missing_icon_module(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            theme = root / "demo"
            theme.mkdir()
            (theme / "theme.ini").write_text("[redirections]\nexample.exe=example.dll\n")
            (theme / "example.exe").write_bytes(b"not the referenced resource")
            with self.assertRaisesRegex(ValueError, "example.dll"):
                check_icons(root)
            (theme / "example.dll").write_bytes(b"fixture")
            self.assertEqual(check_icons(root), 1)

    def test_defaults_are_isolated(self):
        with tempfile.TemporaryDirectory() as folder:
            d = Path(folder)
            for sub in ['old/Mods', 'old/Tools', 'old/WindowsAssets', 'res/IconPreviews/example',
                        'ptah', 'snap/ModsSource', 'snap/Engine/Mods/64']:
                (d / sub).mkdir(parents=True)
            for name in RUNTIME_FILES:
                (d / "ptah" / name).parent.mkdir(parents=True, exist_ok=True)
                (d / "ptah" / name).write_bytes(name.encode("ascii"))
            (d / "res/IconPreviews/example/theme.json").write_text("{}")
            for name in ['setup', 'old/AnkhCore_Taskbar_Profile.reg', 'snap/Engine/Mods/64/test.dll',
                         'snap/ModsSource/local@demo.wh.cpp']:
                (d / name).write_text('test')
            key = r'HKEY_LOCAL_MACHINE\SOFTWARE\Windhawk\Engine\Mods\local@demo'
            for name, marker in [('inventory','personal'), ('defaults','reviewed')]:
                (d / name).write_text(
                    f'[{key}]\n"LibraryFileName"="test.dll"\n"base"="{marker}"\n'
                    f'[{key}\\Settings]\n"test"="{marker}"\n', encoding='utf-16')
            args = ['make_package.py', *[str(d / name) for name in ['old','setup','ptah','inventory','res','out']],
                    '--snapshot',str(d / 'snap'),'--defaults',str(d / 'defaults')]
            packed = []
            def capture(cmd, check):
                if Path(cmd[2]).name == 'Windhawk':
                    packed.append((Path(cmd[2]) / 'Windhawk_Mods_Settings.reg').read_text(encoding='utf-16'))
            with patch.object(sys,'argv',args), patch('subprocess.run',side_effect=capture):
                runpy.run_path(str(Path(__file__).with_name('make_package.py')))
            self.assertEqual(len(packed),1)
            self.assertNotIn('personal', packed[0])
            self.assertEqual(packed[0].count('reviewed'),2)

            # the same inputs give the same files; a reviewed lock refuses any changed input
            def tree(root):
                return {p.relative_to(root).as_posix(): p.read_bytes() for p in Path(root).rglob('*') if p.is_file()}
            trees = []
            def keep(cmd, check):
                if Path(cmd[2]).name != 'core.tmp':
                    trees.append((Path(cmd[2]).name, tree(cmd[2])))
            lock = d / 'out.inputs.sha256'
            for target in ['out2', 'out3']:
                args[6] = str(d / target)
                with patch.object(sys,'argv',args + ['--lock', str(lock)]), patch('subprocess.run',side_effect=keep):
                    runpy.run_path(str(Path(__file__).with_name('make_package.py')))
                self.assertEqual((d / (target + '.inputs.sha256')).read_bytes(), lock.read_bytes())
            self.assertEqual(trees[:len(trees)//2], trees[len(trees)//2:])
            self.assertNotIn(folder.replace(chr(92), '/').encode(), lock.read_bytes())
            (d / 'snap/Engine/Mods/64/test.dll').write_text('changed on this PC')
            args[6] = str(d / 'out4')
            with patch.object(sys,'argv',args + ['--lock', str(lock)]), patch('subprocess.run',side_effect=keep):
                with self.assertRaisesRegex(SystemExit, 'Engine/Mods/64/test.dll'):
                    runpy.run_path(str(Path(__file__).with_name('make_package.py')))
            self.assertFalse((d / 'out4').exists())


if __name__ == '__main__':
    unittest.main()
