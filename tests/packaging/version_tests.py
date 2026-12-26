"""Le numéro de version augmente à chaque publication."""
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

PACKAGING = Path(__file__).resolve().parents[2] / "packaging"
sys.dont_write_bytecode = True
sys.path.insert(0, str(PACKAGING))
import version  # noqa: E402


class Version(unittest.TestCase):
    def test_numeros(self):
        self.assertEqual(version.read("v0.2.10"), (0, 2, 10))
        for wrong in ("", "0.2", "0.2.0-beta", "claude/branche"):
            self.assertIsNone(version.read(wrong))

    def test_augmente_a_chaque_fois(self):
        self.assertEqual(version.following((0, 0, 2), None), (0, 0, 2))
        self.assertEqual(version.following((0, 0, 2), (0, 0, 1)), (0, 0, 2))
        published = (0, 0, 2)
        for expected in ((0, 0, 3), (0, 0, 4)):  # personne ne touche à CMakeLists.txt
            published = version.following((0, 0, 2), published)
            self.assertEqual(published, expected)
        self.assertEqual(version.following((0, 0, 2), (0, 0, 9)), (0, 0, 10))
        self.assertEqual(version.following((0, 1, 0), (0, 0, 9)), (0, 1, 0))
        self.assertEqual(version.following((0, 0, 2), (0, 0, 9), "v1.0.0"), (1, 0, 0))
        self.assertEqual(version.following((0, 0, 2), (0, 0, 9), "main"), (0, 0, 10))

    def test_en_ligne_de_commande(self):
        def run(*arguments):
            return subprocess.run([sys.executable, "-B", str(PACKAGING / "version.py"), *arguments], capture_output=True, text=True)

        base = version.write(version.written_in_cmake())
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder) / "version.json"
            self.assertEqual(run("prochaine", str(file)).stdout.strip(), base)  # rien en ligne
            file.write_text(json.dumps({"version": "7.8.9", "build": 3}), encoding="utf-8")
            self.assertEqual(run("prochaine", str(file)).stdout.strip(), "7.8.10")
            self.assertEqual(run("augmente", "7.8.10", str(file)).returncode, 0)
            for refused in ("7.8.9", "7.8.8", "0.0.1", "abc"):
                self.assertEqual(run("augmente", refused, str(file)).returncode, 1, refused)
            file.write_text("{}", encoding="utf-8")
            self.assertNotEqual(run("prochaine", str(file)).returncode, 0)  # illisible : on s'arrête


if __name__ == "__main__":
    unittest.main()
