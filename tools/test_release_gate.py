import os
import tempfile
import unittest
from pathlib import Path

import release_gate as gate


class Gate(unittest.TestCase):
    def report(self, folder, text, encoding='utf-8'):
        path = Path(folder, 'r.txt')
        path.write_text(text, encoding=encoding)
        return str(path)

    def test_reports(self):
        with tempfile.TemporaryDirectory() as folder:
            for text, status in [('PASS a\n', 'PASS'), ('PASS a\nSKIP b\n', 'SKIP'), ('PASS a\nFAIL b\nSKIP c\n', 'FAIL'),
                                 ('', 'MISSING'), ('SKIP everything\n', 'MISSING'), ('it crashed\n', 'MISSING')]:
                self.assertEqual(gate.read_report(self.report(folder, text))[0], status, text)
            self.assertEqual(gate.read_report(self.report(folder, 'PASS a\n', 'utf-16'))[0], 'PASS')
            self.assertEqual(gate.read_report(str(Path(folder, 'none')))[0], 'MISSING')
            old = self.report(folder, 'PASS a\n')
            exe = Path(folder, 'app.exe')
            exe.write_text('x')
            os.utime(old, (1000, 1000))
            self.assertEqual(gate.read_report(old, str(exe))[0], 'MISSING')

    def test_verdict(self):
        ok = ('a', 'PASS', '')
        self.assertEqual(gate.verdict([ok])[0], 0)
        self.assertEqual(gate.verdict([ok, ('b', 'SKIP', '')])[0], 2)
        self.assertEqual(gate.verdict([ok, ('b', 'MISSING', '')])[0], 2)
        self.assertEqual(gate.verdict([('b', 'SKIP', ''), ('c', 'FAIL', '')])[0], 1)


if __name__ == '__main__':
    unittest.main()
