"""OS sampling must retain ordinary execution and reject unavailable observations."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'scripts/maintenance'))
import native_post_cpu_profile as module

class PostCpuProfileTests(unittest.TestCase):
    def test_scope_preserves_the_failing_workload_and_default_runtime(self):
        env=module.environment()
        self.assertEqual([env[k]for k in ['BENCHMARK_WORKLOAD_PROFILE','BENCHMARK_CONCURRENCIES','BENCHMARK_REQUESTS','BENCHMARK_PROMOTION_PRELOAD_MS']],['post-edit','16','8192','2000'])
        self.assertEqual(module.ROUNDS,3)
        self.assertFalse(any(key.startswith(('VJ_COMPONENT_','VJ_VM_','VJ_NATIVE_'))for key in env))

    def test_inherited_cpu_only_recording_does_not_run_apps_as_root(self):
        command=module.record_command(Path('/usr/bin/perf'),Path('/owned/perf.data'),['node','collector.mjs'])
        self.assertNotIn('--no-inherit',command);self.assertNotIn('--call-graph',command)
        self.assertNotIn('sudo',command);self.assertIn('cpu-clock:u',command)
        self.assertEqual(command[command.index('--')+1:],['node','collector.mjs'])

    def test_missing_perf_event_samples_cannot_start_apps(self):
        for text in ['', '\n', '# no samples\n']:
            with self.assertRaisesRegex(ValueError,'no samples'):module.validate_preflight(text)
        module.validate_preflight('  12/12 1.000000000: 123 7fff symbol (/binary)\n')
        for text in ['not-a-perf-sample\n','  # no samples\n','12/0 1.0: 123 7fff sym (/binary)',
                     '12/12 1.0: 0 7fff sym (/binary)','12/12 1.0: 123 0 sym (/binary)',
                     '12/12 1.0: 123 7fff sym (/binary)\nLOST 3 events\n']:
            with self.assertRaises(ValueError):module.validate_preflight(text)

    def test_root_profiler_is_rejected(self):
        with patch.object(module.os,'getuid',return_value=0),patch.object(module.os,'geteuid',return_value=0):
            with self.assertRaisesRegex(ValueError,'runner UID'):module.perf_identity(Path(sys.executable))

    def test_freeze_and_admission_share_the_complete_input_declaration(self):
        gate={'path':'/current/gate/full-replacement-gate.json'}
        roots=module.required_input_roots(gate)
        self.assertIn(module.STAGE/'fixtures',roots)
        self.assertIn(module.blog.blog_fixtures.FROZEN,roots)
        self.assertIn(module.measurement.OWNER,roots)
        self.assertIn(Path(gate['path']).parent,roots)
        self.assertEqual(set(roots[:3]),{module.m.PYTHON,module.m.MODULES,module.m.NODE_ROOT})
        self.assertEqual(len(roots),len(set(roots)))

    def test_mount_failure_stops_before_any_application(self):
        import tempfile
        import subprocess
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve()
            with patch.object(module.shared,'native_platform'),patch.object(module.os,'getuid',return_value=1001),\
                patch.object(module.os,'geteuid',return_value=1001),patch.object(module.shared,'current_gate_reference',return_value={}),\
                patch.object(module,'required_input_roots',return_value=[root]),\
                patch.object(module.subprocess,'run',side_effect=subprocess.CalledProcessError(1,['sudo','mount']))as run,\
                patch.object(module.m,'owned')as acquire:
                with self.assertRaises(subprocess.CalledProcessError):module.freeze_inputs()
                run.assert_called_once();acquire.assert_not_called()

    def test_wrong_architecture_stops_before_restore(self):
        with patch.object(module.shared.sys,'platform','darwin'),patch.object(module.shared,'restore_frozen_environment')as restore:
            with self.assertRaisesRegex(ValueError,'native Linux x86'):module.prepare(None,None,None,None,None,None,None)
            restore.assert_not_called()

if __name__=='__main__':unittest.main()
