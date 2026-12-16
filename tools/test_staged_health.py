import unittest
from unittest.mock import patch
from pathlib import Path
from tempfile import TemporaryDirectory
from hashlib import sha256
from staged_health import staged_health


class StagedHealth(unittest.TestCase):
    def test_missing_and_damaged(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            verifier = root / "fake"
            verifier.touch()
            check = lambda: staged_health(root, verifier, "4.6")[0]
            self.assertEqual(check(), "MISSING")
            files = ["AnkhCore.exe", "Anubis/proverbs.json", "Anubis/capabilities.json", "Anubis/capabilities.json.sig"]
            index = root / "installed-files.sha256"
            text = "version=4.6\n"
            for name in files:
                p = root / name
                p.parent.mkdir(exist_ok=True)
                p.write_bytes(b"sample")
                text += sha256(b"sample").hexdigest() + "  " + name + "\n"
            index.write_text(text)
            with patch("staged_health.subprocess.run") as verify:
                verify.return_value.returncode = 0
                self.assertEqual(check(), "PASS")
                verify.return_value.returncode = 1
                self.assertEqual(check(), "FAIL")
                verify.return_value.returncode = 0
                for invalid in (text.replace("4.6", "4.5"), text.replace("AnkhCore.exe", "../AnkhCore.exe"),
                                text + text.splitlines()[1], text.rsplit("\n", 2)[0]):
                    index.write_text(invalid)
                    self.assertEqual(check(), "FAIL")
                index.write_text(text)
                (root / files[0]).write_bytes(b"changed")
                self.assertEqual(check(), "FAIL")
                (root / files[0]).unlink()
                self.assertEqual(check(), "FAIL")


if __name__ == "__main__":
    unittest.main()
