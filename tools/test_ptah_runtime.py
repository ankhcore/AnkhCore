import hashlib
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from ptah_runtime import RUNTIME_FILES, runtime_manifest


class RuntimeManifestTests(unittest.TestCase):
    def test_complete_and_changed_runtime(self):
        with TemporaryDirectory() as directory:
            app = Path(directory)
            for name in RUNTIME_FILES:
                (app / name).parent.mkdir(parents=True, exist_ok=True)
                (app / name).write_bytes(name.encode("ascii"))
            first = runtime_manifest(app)
            self.assertEqual(len(first.splitlines()), len(RUNTIME_FILES))
            self.assertIn(hashlib.sha256(b"windhawk.exe").hexdigest(), first)
            (app / "windhawk-mod.exe").write_bytes(b"changed")
            self.assertNotEqual(first, runtime_manifest(app))

    def test_missing_host_is_rejected(self):
        with TemporaryDirectory() as directory:
            with self.assertRaisesRegex(ValueError, "Missing Windhawk runtime file"):
                runtime_manifest(directory)


if __name__ == "__main__":
    unittest.main()
