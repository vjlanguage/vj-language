"""Keep guarded runtime regressions active in ReleaseFast builds."""

from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[2]
SOURCE = re.compile(r'"((?:engine/cpp/tests|tests/doctest)/[^"\n]+\.cpp)"')
ASSERT = re.compile(r"\bassert\s*\(")


class RuntimeAssertionPolicyTest(unittest.TestCase):
    def test_registered_runtime_tests_do_not_silently_disable_assertions(self):
        build = (ROOT / "build/runtime.zig").read_text(encoding="utf-8")
        sources = sorted(set(SOURCE.findall(build)))
        self.assertTrue(sources, "runtime test source inventory is empty")
        failures = []
        for relative in sources:
            path = ROOT / relative
            if not path.exists():
                self.fail(f"registered test source does not exist: {relative}")
            text = path.read_text(encoding="utf-8")
            if not ASSERT.search(text):
                continue
            first_include = text.find("#include")
            undef = re.search(r"^\s*#\s*undef\s+NDEBUG\b", text, re.MULTILINE)
            if not undef or first_include < 0 or undef.start() > first_include:
                failures.append(relative)
        self.assertFalse(
            failures,
            "ReleaseFast removes standard assertions in registered runtime tests: "
            + ", ".join(failures),
        )


if __name__ == "__main__":
    unittest.main()
