"""Regression tests for target/configuration-specific Zig cache roots."""

import contextlib
import importlib.util
import io
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "resolve_vj_build_cache", ROOT / "scripts/maintenance/resolve_vj_build_cache.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)
CACHE_SPEC = importlib.util.spec_from_file_location(
    "vj_zig_cache", ROOT / "scripts/maintenance/vj_zig_cache.py")
CACHE_MODULE = importlib.util.module_from_spec(CACHE_SPEC)
CACHE_SPEC.loader.exec_module(CACHE_MODULE)
ENV_SPEC = importlib.util.spec_from_file_location(
    "vj_build_cache_env", ROOT / "scripts/maintenance/vj_build_cache_env.py")
ENV_MODULE = importlib.util.module_from_spec(ENV_SPEC)
ENV_SPEC.loader.exec_module(ENV_MODULE)


class BuildCacheIdentityTests(unittest.TestCase):
    def test_build_loads_only_cache_settings_and_process_values_win(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / ".env"
            path.write_text("VJ_ZIG_CACHE_MODE=ephemeral\nVJ_ZIG_CACHE_ARCH_SOFT_LIMIT_KB=5\nLLVM_CONFIG=unexpected\n")
            environment = ENV_MODULE.build_environment(path, {"VJ_ZIG_CACHE_MODE": "persistent"})
            self.assertEqual(environment["VJ_ZIG_CACHE_MODE"], "persistent")
            self.assertEqual(environment["VJ_ZIG_CACHE_ARCH_SOFT_LIMIT_KB"], "5")
            self.assertNotIn("LLVM_CONFIG", environment)

    def identity(self, target, optimize="ReleaseFast"):
        with patch.object(MODULE.shutil, "which", return_value=None), patch.object(
            MODULE.subprocess, "run",
            return_value=subprocess.CompletedProcess(["zig", "version"], 0, stdout="0.16.0\n", stderr=""),
        ):
            return MODULE.build_identity(
                "/test/toolchain/zig", ["build", f"-Dtarget={target}", f"-Doptimize={optimize}"], {})

    def test_x86_and_arm_get_distinct_target_and_cache_identities(self):
        x86_target, x86_key = self.identity("x86_64-linux-gnu")
        arm_target, arm_key = self.identity("aarch64-linux-gnu")
        self.assertEqual(x86_target, "x86_64-linux-gnu")
        self.assertEqual(arm_target, "aarch64-linux-gnu")
        self.assertNotEqual(x86_key, arm_key)

    def test_configuration_changes_get_distinct_cache_identities(self):
        _, debug_key = self.identity("aarch64-linux-gnu", "Debug")
        _, release_key = self.identity("aarch64-linux-gnu", "ReleaseFast")
        self.assertNotEqual(debug_key, release_key)

    def test_direct_archive_tools_change_cache_identity(self):
        args = ["build", "-Dtarget=x86_64-linux-gnu", "-Doptimize=ReleaseFast"]
        with patch.object(MODULE.shutil, "which", return_value=None), patch.object(
            MODULE.subprocess, "run",
            return_value=subprocess.CompletedProcess(["zig", "version"], 0, stdout="0.16.0\n", stderr=""),
        ):
            _, default_key = MODULE.build_identity("/test/zig", args, {})
            for variable in ("VJ_DIRECT_AR", "VJ_DIRECT_RANLIB"):
                _, tool_key = MODULE.build_identity("/test/zig", args, {variable: "/test/tool"})
                self.assertNotEqual(default_key, tool_key, variable)

    def test_cache_roots_remain_inside_stable_target_namespaces(self):
        with tempfile.TemporaryDirectory() as temporary:
            repository = Path(temporary) / "repo"
            local, global_cache = MODULE.resolve_roots(repository, "aarch64-linux-key", {})[:2]
            self.assertEqual(local, (repository / ".zig-cache/targets/aarch64-linux-key").resolve())
            self.assertEqual(global_cache, (repository / ".zig-cache/global/targets/aarch64-linux-key").resolve())

    def test_prune_and_build_use_the_same_repository_global_cache(self):
        with tempfile.TemporaryDirectory() as temporary:
            repository = Path(temporary).resolve()
            with patch.object(CACHE_MODULE.Path, "cwd", return_value=repository):
                bases = CACHE_MODULE.cache_bases({})
            self.assertIn(repository / ".zig-cache/global", bases)
            self.assertEqual(
                MODULE.resolve_roots(repository, "target-key", {})[3],
                repository / ".zig-cache/global",
            )

    def test_explicit_global_cache_override_is_preserved(self):
        with tempfile.TemporaryDirectory() as temporary:
            repository = Path(temporary) / "repo"
            override = Path(temporary) / "custom-global"
            roots = MODULE.resolve_roots(repository, "target-key", {"ZIG_GLOBAL_CACHE_DIR": str(override)})
            self.assertEqual(roots[1], (override / "targets/target-key").resolve())

    def test_x86_and_arm_cache_paths_are_disjoint(self):
        with tempfile.TemporaryDirectory() as temporary:
            repository = Path(temporary) / "repo"
            arm_local, arm_global = MODULE.resolve_roots(
                repository, "aarch64-linux-arm-key", {})[:2]
            x86_local, x86_global = MODULE.resolve_roots(
                repository, "x86_64-linux-x86-key", {})[:2]
            self.assertNotEqual(arm_local, x86_local)
            self.assertNotEqual(arm_global, x86_global)
            self.assertFalse(arm_local.is_relative_to(x86_local))
            self.assertFalse(x86_local.is_relative_to(arm_local))
            self.assertFalse(arm_global.is_relative_to(x86_global))
            self.assertFalse(x86_global.is_relative_to(arm_global))

    def test_post_build_prune_evicts_current_identity_only_above_hard_limit(self):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            identity = "aarch64-macos-0123456789abcdefabcd"
            cache_root = base / "targets" / identity
            cache_root.mkdir(parents=True)
            environment = {
                "VJ_ZIG_LOCAL_CACHE_BASE_DIR": str(base),
                "VJ_ZIG_GLOBAL_CACHE_BASE_DIR": str(base),
                "VJ_ZIG_CACHE_IDENTITY": identity,
                "VJ_ZIG_TARGET_TRIPLE": "aarch64-macos-none",
                "VJ_ZIG_CACHE_ARCH_SOFT_LIMIT_KB": "1",
                "VJ_ZIG_CACHE_ARCH_HARD_LIMIT_KB": "2",
            }
            with patch.object(
                CACHE_MODULE, "measure_sizes", return_value=({identity: 3 * 1024}, {})
            ), contextlib.redirect_stdout(io.StringIO()):
                result = CACHE_MODULE.prune("after", environment)
            self.assertEqual(result, 0)
            self.assertFalse(cache_root.exists())

    def test_post_build_prune_keeps_current_identity_within_hard_limit(self):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            identity = "aarch64-macos-0123456789abcdefabcd"
            cache_root = base / "targets" / identity
            cache_root.mkdir(parents=True)
            environment = {
                "VJ_ZIG_LOCAL_CACHE_BASE_DIR": str(base),
                "VJ_ZIG_GLOBAL_CACHE_BASE_DIR": str(base),
                "VJ_ZIG_CACHE_IDENTITY": identity,
                "VJ_ZIG_TARGET_TRIPLE": "aarch64-macos-none",
                "VJ_ZIG_CACHE_ARCH_SOFT_LIMIT_KB": "1",
                "VJ_ZIG_CACHE_ARCH_HARD_LIMIT_KB": "2",
            }
            with patch.object(
                CACHE_MODULE, "measure_sizes", return_value=({identity: 2 * 1024}, {})
            ), contextlib.redirect_stdout(io.StringIO()):
                result = CACHE_MODULE.prune("after", environment)
            self.assertEqual(result, 0)
            self.assertTrue(cache_root.is_dir())


if __name__ == "__main__":
    unittest.main()
