#!/usr/bin/env python3
"""Exercise relocation parsing, validation, and the finalized CLI alias contract."""

import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts/build/release"))
import stage_cpp_runtime as runtime


class RuntimeStageTest(unittest.TestCase):
    def test_load_commands(self):
        text = """Load command 0
          cmd LC_LOAD_DYLIB
         name /usr/lib/libSystem.B.dylib (offset 24)
Load command 1
          cmd LC_RPATH
         path @loader_path/../lib (offset 12)
Load command 2
          cmd LC_ID_DYLIB
         name @rpath/provider.dylib (offset 24)
"""
        self.assertEqual(runtime.parse_image(text), runtime.Image(
            ("/usr/lib/libSystem.B.dylib",), ("@loader_path/../lib",),
            "@rpath/provider.dylib"))
        with self.assertRaises(ValueError):
            runtime.parse_image("cmd LC_LAZY_LOAD_DYLIB\nname lazy.dylib (offset 24)")
        with self.assertRaises(ValueError):
            runtime.parse_image("cmd LC_ID_DYLIB\nname a (offset 24)\nname b (offset 24)")

    def test_rpath_resolution_is_unambiguous(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "bin/vj"
            source.parent.mkdir()
            for directory in ("lib", "other"):
                (root / directory).mkdir()
                (root / directory / "test.dylib").write_bytes(b"library")
            metadata = runtime.Image((), ("@loader_path/../lib",), None)
            self.assertEqual(runtime.resolve_load("@rpath/test.dylib", source, metadata),
                             (root / "lib/test.dylib").resolve())
            ambiguous = runtime.Image((), ("@loader_path/../lib", "@loader_path/../other"), None)
            with self.assertRaises(ValueError):
                runtime.resolve_load("@rpath/test.dylib", source, ambiguous)
            with self.assertRaises(ValueError):
                runtime.expand_loader("@executable_path/test.dylib", source)

    def test_non_object_stage_receipt(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for value in ([], None, 3):
                (root / runtime.RECEIPT).write_text(json.dumps(value))
                with self.assertRaises(ValueError):
                    runtime.check(root)

    def test_target_and_fresh_destination(self):
        with patch.object(runtime.platform, "system", return_value="Darwin"), \
             patch.object(runtime.platform, "machine", return_value="arm64"):
            runtime.native_target("macos-aarch64")
            with self.assertRaises(ValueError):
                runtime.native_target("linux-aarch64")
        for machine in ("aarch64", "arm64"):
            with self.subTest(system="Linux", machine=machine), \
                 patch.object(runtime.platform, "system", return_value="Linux"), \
                 patch.object(runtime.platform, "machine", return_value=machine):
                runtime.native_target("linux-aarch64")
                with self.assertRaises(ValueError):
                    runtime.native_target("macos-aarch64")
        with tempfile.TemporaryDirectory() as temporary:
            musl_lib = Path(temporary)
            (musl_lib / "ld-musl-x86_64.so.1").touch()
            with patch.object(runtime, "LINUX_LIB_DIR", musl_lib), \
                 patch.object(runtime.platform, "system", return_value="Linux"), \
                 patch.object(runtime.platform, "machine", return_value="x86_64"):
                runtime.native_target("linux-musl-x86_64")
                with self.assertRaises(ValueError):
                    runtime.native_target("linux-x86_64")
        with patch.object(runtime.platform, "system", return_value="Linux"), \
             patch.object(runtime.platform, "machine", return_value="x86_64"):
            runtime.native_target("linux-x86_64")
            with self.assertRaises(ValueError):
                runtime.native_target("linux-aarch64")
        with patch.object(runtime.platform, "system", return_value="Linux"), \
             patch.object(runtime.platform, "machine", return_value="unknown-isa"):
            with self.assertRaises(ValueError):
                runtime.native_target("linux-None")
        with patch.object(runtime.platform, "system", return_value="FreeBSD"), \
             patch.object(runtime.platform, "machine", return_value="x86_64"):
            with self.assertRaises(ValueError):
                runtime.native_target("linux-x86_64")
        with patch.object(runtime.platform, "system", return_value="Darwin"), \
             patch.object(runtime.platform, "machine", return_value="arm64"):
            with tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                with self.assertRaisesRegex(ValueError, "already exists"):
                    runtime.stage(root, root, "component-runtime", "macos-aarch64", "installed")
                with self.assertRaisesRegex(ValueError, "outside"):
                    runtime.stage(root, root / "stage", "component-runtime", "macos-aarch64", "installed")

    def test_bound_configuration_and_source_hashes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = (Path(temporary) / "source").resolve()
            destination = Path(temporary) / "stage"
            contract = runtime.content_contract("component-runtime", "macos-aarch64", "installed")
            for record in contract["files"]:
                path = root / record["source"]
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"original")
                if record["role"] == "executable":
                    path.chmod(0o700)
            info = {"schema": "vj-build-info/v1", "executionSolution": "component-runtime", "startupPolicy": "component",
                    "buildConfiguration": {"target": "macos-aarch64", "targetTriple": "aarch64-macos", "optimization": "ReleaseFast", "linkage": "static", "sanitizer": "none", "llvmAvailable": True}}
            entry = {"target": "macos-aarch64", "contentRoot": str(root), "sourceLayout": "installed",
                     "identity": info, "files": runtime.inspect_content(root, contract)["files"],
                     "buildReceipt": str(root / "CPP-BUILD.json"), "buildReceiptSha256": "0" * 64}
            with patch.object(runtime, "native_target"), \
                 patch.object(runtime, "identity", return_value=info), \
                 patch.object(runtime, "image", return_value=runtime.Image((), (), None)), \
                 patch.object(runtime, "command", return_value=""):
                runtime.stage(root, destination, "component-runtime", "macos-aarch64", "installed", build_input=entry)
                runtime.check(destination)
                original = (destination / runtime.RECEIPT).read_text()
                value = json.loads(original)
                value["buildInput"]["files"][0]["sha256"] = "0" * 64
                (destination / runtime.RECEIPT).write_text(json.dumps(value))
                with self.assertRaisesRegex(ValueError, "differs from build input hash"):
                    runtime.check(destination)
                value = json.loads(original)
                value["identity"]["buildConfiguration"]["optimization"] = "Debug"
                (destination / runtime.RECEIPT).write_text(json.dumps(value))
                with self.assertRaisesRegex(ValueError, "build configuration differs"):
                    runtime.check(destination)

    def test_stage_installs_one_signed_cli(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "source"
            destination = Path(temporary) / "stage"
            contract = runtime.content_contract("component-runtime", "macos-aarch64", "installed")
            for record in contract["files"]:
                path = root / record["source"]
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"original")
                if record["role"] == "executable":
                    path.chmod(0o700)
            def simulate(arguments):
                if arguments[0] == "/usr/bin/codesign" and "--force" in arguments:
                    path = Path(arguments[-1])
                    path.write_bytes(path.read_bytes() + path.name.encode())
                return ""
            with patch.object(runtime, "native_target"), \
                 patch.object(runtime, "identity", return_value={"schema": "vj-build-info/v1", "executionSolution": "component-runtime", "startupPolicy": "component"}), \
                 patch.object(runtime, "image", return_value=runtime.Image((), (), None)), \
                 patch.object(runtime, "command", side_effect=simulate):
                runtime.stage(root, destination, "component-runtime", "macos-aarch64", "installed")
                self.assertEqual((destination / "bin/vj").read_bytes(), b"originalvj")
                self.assertEqual([path.name for path in (destination / "bin").iterdir()], ["vj"])
                runtime.check(destination)
                os.mkfifo(destination / "undeclared.pipe")
                with self.assertRaisesRegex(ValueError, "unsupported filesystem"):
                    runtime.check(destination)
                (destination / "undeclared.pipe").unlink()
                receipt = json.loads((destination / runtime.RECEIPT).read_text())
                receipt["files"][0]["sha256"] = "0" * 64
                (destination / runtime.RECEIPT).write_text(json.dumps(receipt))
                with self.assertRaisesRegex(ValueError, "identity mismatch"):
                    runtime.check(destination)
            self.assertTrue(all((root / r["source"]).read_bytes() == b"original" for r in contract["files"]))
            aliases = []
            for directory in ("first", "second"):
                library = Path(temporary) / directory / "shared.dylib"
                library.parent.mkdir()
                library.write_bytes(b"identical-relative-loader-image")
                aliases.append(library.resolve())
            def conflicting_image(path):
                loads = (str(aliases[0]), str(aliases[1])) if path.name == "vj" else ()
                return runtime.Image(loads, (), None)
            rejected = Path(temporary) / "rejected"
            with patch.object(runtime, "native_target"), \
                 patch.object(runtime, "identity", return_value={"schema": "vj-build-info/v1", "executionSolution": "component-runtime", "startupPolicy": "component"}), \
                 patch.object(runtime, "image", side_effect=conflicting_image):
                with self.assertRaisesRegex(ValueError, "conflicting dependency basename"):
                    runtime.stage(root, rejected, "component-runtime", "macos-aarch64", "installed")
            self.assertFalse(rejected.exists())


if __name__ == "__main__":
    unittest.main()
