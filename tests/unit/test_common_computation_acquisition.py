"""Acquisition must retain raw bytes and admit no process before qualification."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'scripts/checks/product'))
import acquire_vj_computation_pairs as acquire


class CommonAcquisitionTests(unittest.TestCase):
    def test_projection_preserves_original_bytes_and_rejects_corruption(self):
        line=b'{ "metric": "cpp.http.request.admitted", "value": 4 }\n'
        self.assertEqual(acquire.project_node_stdout(b'LISTENING 1234\n'+line+b'work-started:1000\n'),line)
        for raw in (b'{bad}\n',b'{"value":1,"value":2}\n',b'{"value":NaN}\n',b'{"value":1}'):
            with self.subTest(raw=raw),self.assertRaises(ValueError):acquire.project_node_stdout(raw)

    def test_missing_prerequisite_rejects_before_any_process_or_output(self):
        with tempfile.TemporaryDirectory()as temporary:
            root=Path(temporary);binary=root/'vj';node=root/'node'
            binary.write_text('unit producer');node.write_text('unit Node identity')
            output=root/'out'
            argv=['acquire','--binary',str(binary),'--node',str(node),'--target','x86_64-linux.5.10...6.19-gnu.2.31',
                  '--prerequisite',str(root/'gate.json'),'--source-evidence-manifest',str(root/'manifest.json'),'--evidence',str(output)]
            with patch.object(sys,'argv',argv),patch.object(acquire,'authenticate_prerequisite',side_effect=ValueError('not qualified')), \
                    patch.object(acquire.service,'Process')as process:
                with self.assertRaisesRegex(ValueError,'not qualified'):acquire.main()
                process.assert_not_called()
            self.assertFalse(output.exists())

    def test_invalid_capture_scope_does_not_launch(self):
        with patch.object(acquire.service,'Process')as process:
            with self.assertRaises(ValueError):
                acquire.capture_case(Path('/unused'),Path('/unused/vj'),Path('/unused/app'),'source','cancel','unknown')
            process.assert_not_called()


if __name__=='__main__':unittest.main()
