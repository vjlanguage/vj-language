"""Presence-aware lookup behavior for the shared Python and Node env loaders."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/env"))
from env_file import load_env, lookup_env, parse_env, require_env  # noqa: E402


class SharedEnvironmentLookupTest(unittest.TestCase):
    def test_python_distinguishes_empty_from_missing(self) -> None:
        values = {"EMPTY": ""}
        self.assertEqual(lookup_env("EMPTY", environment=values), "")
        self.assertIsNone(lookup_env("MISSING", environment=values))
        self.assertEqual(require_env("EMPTY", environment=values), "")
        with self.assertRaisesRegex(
            ValueError, "^required environment variable is not set: MISSING$"
        ):
            require_env("MISSING", environment=values)

    def test_node_distinguishes_empty_from_missing_and_uses_own_keys(self) -> None:
        module = (ROOT / "vjblog/scripts/env-file.mjs").as_uri()
        program = (
            f"import {{lookupEnv,requireEnv}} from {json.dumps(module)};"
            "const values={EMPTY:'',constructor:'own'};"
            "if(lookupEnv('EMPTY',values)!==''||"
            "lookupEnv('MISSING',values)!==undefined||"
            "lookupEnv('constructor',values)!=='own'||requireEnv('EMPTY',values)!=='')process.exitCode=1;"
            "try{requireEnv('MISSING',values);process.exitCode=1;}"
            "catch(error){if(error.message!=='required environment variable is not set: MISSING')process.exitCode=1;}"
        )
        subprocess.run(
            ["node", "--input-type=module", "-e", program],
            cwd=ROOT,
            check=True,
            capture_output=True,
            text=True,
            timeout=10,
        )

    def test_python_and_node_share_nul_and_invalid_utf8_diagnostics(self) -> None:
        with self.assertRaisesRegex(ValueError, "^environment file contains NUL$"):
            parse_env("KEY=value\0tail")
        with tempfile.TemporaryDirectory(prefix="vj-env-utf8-diagnostic-") as temporary:
            invalid = Path(temporary) / "invalid.env"
            invalid.write_bytes(b"ENV_PARTIAL=must-not-install\nBROKEN=\xff\n")
            with self.assertRaisesRegex(ValueError, "^environment file is not valid UTF-8$"):
                load_env(invalid, environment={})

            module = (ROOT / "vjblog/scripts/env-file.mjs").as_uri()
            program = (
                f"import {{loadEnvFile,parseEnvFile}} from {json.dumps(module)};"
                "const diagnostics={};"
                "try{parseEnvFile('KEY=value\\u0000tail');}"
                "catch(error){diagnostics.nul=error.message;}"
                "try{loadEnvFile(process.argv[1]);}"
                "catch(error){diagnostics.utf8=error.message;}"
                "if(Object.hasOwn(process.env,'ENV_PARTIAL'))process.exitCode=1;"
                "console.log(JSON.stringify(diagnostics));"
            )
            output = subprocess.run(
                ["node", "--input-type=module", "-e", program, str(invalid)],
                cwd=ROOT,
                check=True,
                capture_output=True,
                text=True,
                timeout=10,
            ).stdout
            self.assertEqual(json.loads(output), {
                "nul": "environment file contains NUL",
                "utf8": "environment file is not valid UTF-8",
            })


if __name__ == "__main__":
    unittest.main()
