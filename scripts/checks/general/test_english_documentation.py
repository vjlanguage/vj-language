#!/usr/bin/env python3
"""Exercise the traversal used by the English documentation check."""

import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import check_english_documentation as linter


class DocumentationTraversalTest(unittest.TestCase):
    def test_fenced_code_literals_are_not_documentation_prose(self):
        text = """English prose
```vj
let 变量 = \"示例\"
```
非英语 prose
"""
        self.assertEqual(linter.non_english_prose_lines(text), [5])

    def test_prunes_excluded_directories_before_scanning_them(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            excluded = {"build", "src/vendor", ".zig-cache-experiment", "src/.vj-cache-experiment"}
            for name in excluded:
                nested = root / name / "nested"
                nested.mkdir(parents=True)
                (nested / "ignored.md").write_bytes(b"\xff")

            (root / "src/guide.MD").touch()
            (root / "README.md").touch()
            (root / ".vj-cache-artifact.md").touch()
            scanned = set()

            def record_scan(event, args):
                if event == "os.scandir" and isinstance(args[0], (str, bytes)):
                    path = Path(os.fsdecode(args[0]))
                    if path.is_relative_to(root):
                        scanned.add(path.relative_to(root).as_posix())

            sys.addaudithook(record_scan)
            with patch.object(linter, "ROOT", root):
                self.assertEqual(
                    linter.documentation_files(),
                    [root / "README.md", root / "src/guide.MD"],
                )
            self.assertIn("src", scanned)
            self.assertFalse(excluded & scanned)


if __name__ == "__main__":
    unittest.main()
