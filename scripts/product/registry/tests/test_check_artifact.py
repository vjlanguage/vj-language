"""Exercise the registry archive's source-free boundary."""

import io
import json
from pathlib import Path
import struct
import sys
import tarfile
from tempfile import TemporaryDirectory
import unittest


sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from check_artifact import REQUIRED, check  # noqa: E402


class ArtifactInventoryTest(unittest.TestCase):
    def archive(self, path: Path, extra: dict[str, bytes] | None = None) -> None:
        files = {name: b"fixture" for name in REQUIRED}
        files["BUILD-INFO.json"] = json.dumps({
            "schema": "vj-registry-deployment-artifact/v1",
            "target": "linux-x86_64-gnu.2.35",
        }).encode()
        elf = bytearray(20)
        elf[:4] = b"\x7fELF"
        struct.pack_into("<H", elf, 18, 62)
        files["vj-registry/bin/vj-run"] = bytes(elf)
        files.update(extra or {})
        with tarfile.open(path, "w:gz") as archive:
            for name, data in files.items():
                member = tarfile.TarInfo(name)
                member.size = len(data)
                member.mode = 0o755 if name == "vj-registry/bin/vj-run" else 0o644
                archive.addfile(member, io.BytesIO(data))

    def test_accepts_runtime_and_web_assets(self) -> None:
        with TemporaryDirectory() as directory:
            path = Path(directory) / "accepted.tar.gz"
            self.archive(path, {"vj-registry/web/assets/index.js": b"console.log('catalog')"})
            check(path)

    def test_rejects_vj_source_in_runtime_archive(self) -> None:
        with TemporaryDirectory() as directory:
            path = Path(directory) / "source.tar.gz"
            self.archive(path, {"vj-registry/program/server.vj": b"func main() {}"})
            with self.assertRaisesRegex(ValueError, "unapproved archive file"):
                check(path)


if __name__ == "__main__":
    unittest.main()
