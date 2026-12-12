"""Regression tests for CMake's content-sensitive per-source dependencies."""

import importlib.util
import os
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "cpp_direct_input_fingerprints", ROOT / "scripts/build/tooling/cpp_direct_input_fingerprints.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class CppDirectInputFingerprintsTests(unittest.TestCase):
    def make_fixture(self, root: Path):
        repository = root / "repo"
        build = root / "build"
        source = repository / "third_party/vendor/example/src/example.cpp"
        header = repository / "third_party/vendor/example/include/example.h"
        unrelated = repository / "third_party/vendor/other/include/unrelated.h"
        source.parent.mkdir(parents=True)
        header.parent.mkdir(parents=True)
        unrelated.parent.mkdir(parents=True)
        source.write_text('#include "example.h"\nint value() { return VALUE; }\n')
        header.write_text("#define VALUE 1\n")
        unrelated.write_text("#define UNUSED 1\n")
        depfile = build / "example/CMakeFiles/example.dir/src/example.cpp.o.d"
        depfile.parent.mkdir(parents=True)
        depfile.write_text(
            f"example/CMakeFiles/example.dir/src/example.cpp.o: {source} {header}\n")
        return repository, build, source, header, unrelated, depfile

    def test_same_timestamp_replacement_updates_only_the_dependent_stamp(self):
        with tempfile.TemporaryDirectory() as temporary:
            repository, build, source, header, unrelated, depfile = self.make_fixture(Path(temporary))
            updated, tracked = MODULE.update_dependencies(repository, build)
            self.assertEqual((updated, tracked), (1, 1))
            stamp = next((build / ".vj-direct-inputs").glob("*.stamp"))
            original_stamp = stamp.read_bytes()
            original_header = header.read_bytes()
            original_times = header.stat().st_atime_ns, header.stat().st_mtime_ns

            unrelated.write_text("#define UNUSED 2\n")
            self.assertEqual(MODULE.update_dependencies(repository, build), (0, 1))
            self.assertEqual(stamp.read_bytes(), original_stamp)

            header.write_text("#define VALUE 2\n")
            os.utime(header, ns=original_times)
            self.assertEqual(header.stat().st_mtime_ns, original_times[1])
            self.assertNotEqual(header.read_bytes(), original_header)
            self.assertEqual(MODULE.update_dependencies(repository, build), (1, 1))
            self.assertNotEqual(stamp.read_bytes(), original_stamp)
            self.assertIn(str(source), (build / "vj_direct_input_dependencies.cmake").read_text())

    def test_removed_dependency_does_not_trigger_a_second_build_after_depfile_refresh(self):
        with tempfile.TemporaryDirectory() as temporary:
            repository, build, source, header, _, _ = self.make_fixture(Path(temporary))
            self.assertEqual(MODULE.update_dependencies(repository, build), (1, 1))
            stamp = next((build / ".vj-direct-inputs").glob("*.stamp"))
            source.write_text("int value() { return 1; }\n")
            header.unlink()
            self.assertEqual(MODULE.update_dependencies(repository, build), (1, 1))
            after_refactor = stamp.read_bytes()

            depfile = build / "example/CMakeFiles/example.dir/src/example.cpp.o.d"
            depfile.write_text(f"example/CMakeFiles/example.dir/src/example.cpp.o: {source}\n")
            self.assertEqual(MODULE.update_dependencies(repository, build), (0, 1))
            self.assertEqual(stamp.read_bytes(), after_refactor)

    def test_depfile_parser_handles_make_continuations_and_escaped_spaces(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "input.o.d"
            path.write_text("obj.o: /tmp/with\\ space/source.cpp \\\n  /tmp/include/header.h\n")
            target, dependencies = MODULE.parse_depfile(path)
            self.assertEqual(target, "obj.o")
            self.assertEqual([item.as_posix() for item in dependencies], [
                "/tmp/with space/source.cpp", "/tmp/include/header.h"])

    def test_asmjit_binary_subdirectory_maps_to_its_vendored_source_directory(self):
        repository = Path("/workspace/vj-v2")
        self.assertEqual(
            MODULE.source_directory_from_target(
                "asmjit/CMakeFiles/asmjit.dir/asmjit/core/arch_traits.cpp.o", repository),
            repository / "third_party/vendor/asmjit")


if __name__ == "__main__":
    unittest.main()
