"""Native parity admission must reject before launching applications."""
from pathlib import Path
import sys
import importlib.util,tempfile,unittest
from unittest.mock import patch,Mock
SOURCE=Path(__file__).resolve().parents[2]/'scripts/maintenance/native_parity.py'
SPEC=importlib.util.spec_from_file_location('native_parity',SOURCE);module=importlib.util.module_from_spec(SPEC);SPEC.loader.exec_module(module)

class NativeParityTest(unittest.TestCase):
    def test_dependency_reconciliation_imports_its_own_verifier_boundary(self):
        import subprocess
        with tempfile.TemporaryDirectory()as temporary:
            stage=Path(temporary).resolve();(stage/'manifest-paired-drain.json').write_text('{}')
            code="import importlib.util;from pathlib import Path;"+\
                "s=importlib.util.spec_from_file_location('standalone_parity',"+repr(str(SOURCE))+");"+\
                "m=importlib.util.module_from_spec(s);s.loader.exec_module(m);m.S=Path("+repr(str(stage))+");"+\
                "m.reconcile_inputs({}, {}, {}, {})"
            result=subprocess.run([sys.executable,'-B','-c',code],cwd=stage,capture_output=True,text=True,timeout=20)
            self.assertNotEqual(result.returncode,0)
            self.assertIn('current correctness evidence manifest is required',result.stderr)
            self.assertNotIn('ModuleNotFoundError',result.stderr)

    def test_continuation_runs_only_drain_with_composed_deadline(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory);stage=root/'next';stage.mkdir();prior=root/'partial';prior.mkdir();native=root/'native';native.mkdir()
            manifest=prior/'manifest-paired-worker.json';manifest.write_text('{}\n')
            (native/'acquire_role.py').write_text('owner.run_owned(role,command,environment,budget_bytes=298354883)\n')
            (native/'acquisition_host.py').write_text('# retained host\n')
            with patch.object(module,'S',stage),patch.object(module,'T2',native),patch.object(module,'PARTIAL_MANIFEST_SHA',module.sha(manifest)):
                module.controller_files({},continuation_manifest=manifest)
            import json
            commands=json.loads((stage/'commands.json').read_text());deadlines=json.loads((stage/'deadlines.json').read_text())
            self.assertEqual(list(commands),['paired-drain']);self.assertEqual(deadlines,{'paired-drain':1800})
            self.assertIn(str(prior/'prerequisite/gate.json'),commands['paired-drain'][0])
            self.assertEqual((stage/'manifest.json').read_bytes(),manifest.read_bytes())

    def test_controlled_overlay_preserves_baseline_and_pins_new_node_package(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory);control=root/'control/scripts';target=root/'target';stage=root/'stage';bench=target/'benchmarks/http';stage.mkdir()
            pairs=[(control/'lib/maintenance'/name,target/'scripts/lib/maintenance'/name)for name in ['bounded_acquisition.py','dependency_archive.py']]+[(control.parent/'benchmarks/http'/name,bench/name)for name in ['package.json','package-lock.json']]
            baseline={}
            for source,destination in pairs:
                source.parent.mkdir(parents=True,exist_ok=True);destination.parent.mkdir(parents=True,exist_ok=True);source.write_text('new '+source.name);destination.write_text('old '+source.name);baseline[str(destination)]=module.sha(destination)
            with patch.object(module,'ROOT',target),patch.object(module,'CONTROL',control),patch.object(module,'BENCH',bench),patch.object(module,'S',stage),patch.object(module,'PACKAGE_SHA',module.sha(pairs[2][0])),patch.object(module,'LOCK_SHA',module.sha(pairs[3][0])):
                module.apply_control_overlay({'coreMembers':baseline,'extraMembers':{}})
            for source,destination in pairs:self.assertEqual(source.read_bytes(),destination.read_bytes())
            self.assertTrue((stage/'verification-tool-overlay.json').is_file())

    def test_unsupported_gcc_rejected_before_dependency_installation(self):
        with patch.object(module.subprocess,'run',return_value=Mock(stdout='11.4.0\n'))as run:
            with self.assertRaisesRegex(ValueError,'GCC>=12.2'):module.native_addon_toolchain({})
            run.assert_called_once()
            self.assertEqual(run.call_args.args[0],['/usr/bin/gcc-12','-dumpfullversion','-dumpversion'])

    def test_retained_package_change_rejected_before_readback(self):
        with tempfile.TemporaryDirectory()as directory:
            path=Path(directory)/'archive';path.write_bytes(b'original');frozen={str(path):module.sha(path)}
            path.write_bytes(b'corrupted');dep=Mock()
            with self.assertRaisesRegex(ValueError,'retained dependency package changed'):module.verify_retained_dependencies(dep,[(path,{})],frozen)
            dep.verify_archive.assert_not_called()

    def test_final_dependency_readback_uses_frozen_manifest(self):
        with tempfile.TemporaryDirectory()as directory:
            path=Path(directory)/'archive';path.write_bytes(b'original');dep=Mock();manifest={'files':{}}
            module.verify_retained_dependencies(dep,[(path,manifest)],{str(path):module.sha(path)})
            dep.verify_archive.assert_called_once_with(path,manifest)

    def test_producer_snapshot_is_retained_and_tamper_rejected(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory);source=root/'controller.py';source.write_bytes(b'producer');inputs={str(source):module.sha(source)}
            with patch.object(module,'S',root):references=module.snapshot_producers(inputs)
            module.verify_producers(inputs,references)
            retained=Path(references[str(source)]['path']);retained.write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError,'producer inputs changed'):module.verify_producers(inputs,references)

    def test_wrong_interpreter_cannot_unpack_or_launch(self):
        with patch.object(module.sys,'platform','linux'),patch.object(module.platform,'machine',return_value='x86_64'),patch.object(module.sys,'executable','/unqualified-python'),patch.object(module,'unpack')as unpack,patch.object(module.subprocess,'Popen')as launch:
            with self.assertRaisesRegex(ValueError,'frozen native verifier'):module.main(Path('/missing'),Path('/missing'))
            unpack.assert_not_called();launch.assert_not_called()

    def test_wrong_platform_cannot_unpack_or_launch(self):
        with patch.object(module.sys,'platform','darwin'),patch.object(module,'unpack')as unpack,patch.object(module.subprocess,'Popen')as launch:
            with self.assertRaisesRegex(ValueError,'native Linux x86'):module.main(Path('/missing'),Path('/missing'))
            unpack.assert_not_called();launch.assert_not_called()

    def test_changed_source_bundle_is_rejected_before_process_launch(self):
        with tempfile.TemporaryDirectory()as directory,patch.object(module.subprocess,'Popen')as launch:
            path=Path(directory)/'bundle';path.write_bytes(b'changed source')
            with self.assertRaises(ValueError):module.unpack(path)
            launch.assert_not_called()

    def test_changed_verifier_archive_never_materializes_inputs(self):
        with tempfile.TemporaryDirectory()as directory,patch.object(module.subprocess,'Popen')as launch:
            root=Path(directory).resolve();path=root/'dependencies';path.write_bytes(b'changed verifier bytes')
            with patch.object(module,'PYTHON',root/'python'),self.assertRaisesRegex(ValueError,'archive differs'):module.restore_external(path)
            self.assertFalse((root/'python').exists());launch.assert_not_called()

if __name__=='__main__':unittest.main()
