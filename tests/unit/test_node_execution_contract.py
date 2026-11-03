"""Invocation admission must observe concealed flags outside the Node process."""
import importlib.util
from pathlib import Path
import os
import sys
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[2] / "scripts/benchmarks/node_execution_contract.py"
SPEC = importlib.util.spec_from_file_location("node_execution_contract", SOURCE)
guard = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(guard)


class NodeExecutionContractTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        node = Path(self.temp.name) / 'node'
        header = bytearray(20)
        header[:6] = b'\x7fELF\x02\x01'
        header[18:20] = (183).to_bytes(2, 'little')
        node.write_bytes(header)
        self.command = str(node)
        self.arguments = ["/app/server.mjs"]
        self.normal = {"platform": "linux", "executable": self.command,
                       "pid": 123, "executableMatches": True, "kernelMachine": "aarch64",
                       "elfIdentity": {"class": 2, "endianness": 1, "machine": 183},
                       "kernelArguments": [self.command, *self.arguments], "nodeOptions": "",
                       "cwd": "/app", "startTicksBefore": "42", "startTicksAfter": "42"}

    def test_exact_ordinary_invocation(self):
        result = guard.validate_execution(self.command, self.arguments, self.normal)
        self.assertEqual(result["status"], "passed-kernel-node-invocation")

    def test_mixed_or_emulated_architecture_is_rejected(self):
        for change in ({"kernelMachine": "x86_64"}, {"kernelMachine": "unknown"},
                       {"elfIdentity": {"class": 2, "endianness": 1, "machine": 62}}):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "native.*identity"):
                guard.validate_execution(self.command, self.arguments, {**self.normal, **change})

    def test_malformed_identity_types_and_birth_tokens_are_rejected(self):
        for change in ({"executableMatches": "false"}, {"pid": True}, {"pid": 0},
                       {"startTicksBefore": None, "startTicksAfter": None},
                       {"startTicksBefore": "０", "startTicksAfter": "０"},
                       {"startTicksBefore": "0", "startTicksAfter": "0"}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                guard.validate_execution(self.command, self.arguments, {**self.normal, **change})

    def test_concealed_optimization_flags(self):
        for flags in (["--no-opt", "-r", "/proc/.reset"], ["--jitless"], ["--no-turbofan"]):
            with self.assertRaisesRegex(ValueError, "unexpected kernel arguments"):
                guard.validate_execution(self.command, self.arguments, {**self.normal,
                    "execArgv": [], "kernelArguments": [self.command, *flags, *self.arguments]})

    def test_script_extra_argument_executable_and_pid_reuse(self):
        for patch in ({"kernelArguments": [self.command, "/app/other.mjs"]},
                      {"kernelArguments": [self.command, *self.arguments, "--no-opt"]},
                      {"executable": "/run/rosetta/rosetta"}, {"executableMatches": False},
                      {"kernelArguments": None}, {"platform": "darwin"}, {"startTicksAfter": "43"}):
            with self.assertRaises(ValueError):
                guard.validate_execution(self.command, self.arguments, {**self.normal, **patch})
        with self.assertRaises(OSError):
            guard.observe_process(2147483647, self.command)

    def test_env_rejection_does_not_log_value(self):
        with self.assertRaisesRegex(ValueError, "NODE_OPTIONS") as error:
            guard.validate_execution(self.command, self.arguments,
                {**self.normal, "nodeOptions": "--require=private-value"})
        self.assertNotIn("private-value", str(error.exception))

    def test_only_collector_script_path_is_normalized(self):
        observed = {**self.normal, "kernelArguments": [self.command, "server.mjs"]}
        guard.validate_execution(self.command, self.arguments, observed, normalize_script=True)
        with self.assertRaises(ValueError):
            guard.validate_execution(self.command, self.arguments, observed)
        with self.assertRaises(ValueError):
            guard.validate_execution("node", self.arguments, observed)

    @unittest.skipUnless(sys.platform == "linux", "requires Linux procfs")
    def test_real_external_process_observation(self):
        command = str(Path(sys.executable).resolve())
        with subprocess.Popen([command, "-c", "input()"], stdin=subprocess.PIPE) as child:
            try:
                observed = guard.observe_process(child.pid, command)
                self.assertEqual(observed["kernelArguments"], [command, "-c", "input()"])
                self.assertIsInstance(observed["executableMatches"], bool)
                self.assertEqual(observed["startTicksBefore"], observed["startTicksAfter"])
            finally:
                child.terminate()
                child.wait(timeout=5)


if __name__ == "__main__":
    unittest.main()
