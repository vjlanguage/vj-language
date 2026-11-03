"""A continuation must authenticate its original producer snapshots before use."""
from pathlib import Path
import importlib.util,json,tempfile,unittest,zipfile
from unittest.mock import patch
SOURCE=Path(__file__).resolve().parents[2]/'scripts/maintenance/native_parity_continue.py'
spec=importlib.util.spec_from_file_location('parity_continue',SOURCE);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)


class ContinuationTests(unittest.TestCase):
    def test_second_authenticated_packet_has_its_own_destination_and_cap(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve();archive=root/'complete.zip';target=root/'complete'
            with zipfile.ZipFile(archive,'w')as package:package.writestr('gate.json',b'{}')
            identity={'expected_bytes':archive.stat().st_size,'expected_sha':module.m.sha(archive)}
            with self.assertRaisesRegex(ValueError,'quota exceeded'):module.restore_partial(archive,destination=target,expanded_budget=1,**identity)
            self.assertFalse(target.exists())
            module.restore_partial(archive,destination=target,expanded_budget=2,**identity)
            self.assertEqual((target/'gate.json').read_bytes(),b'{}')

    def test_only_exact_packaged_input_copy_can_be_recovered(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve();partial=root/'partial';raw=partial/'http';raw.mkdir(parents=True);modules=root/'node_modules';modules.mkdir();source=modules/'.package-lock.json';source.write_bytes(b'package data');expected=module.m.sha(source);relative='inputs/'+str(source).lstrip('/')
            binding=partial/'binding.json';binding.write_text(json.dumps({'evidenceRoot':str(raw),'files':{relative:expected}}));initial=partial/'manifest.json';initial.write_text(json.dumps({'cohorts':{'http':{'path':str(binding),'sha256':module.m.sha(binding)}}}))
            with patch.object(module.m,'MODULES',modules):rows=module.recover_omitted_input_copies(partial,initial,{'files':{str(source):{'kind':'file','sha256':expected}}})
            self.assertEqual((raw/relative).read_bytes(),source.read_bytes());self.assertEqual(len(rows),1)
            (raw/relative).unlink()
            with patch.object(module.m,'MODULES',modules),self.assertRaisesRegex(ValueError,'authenticated package'):module.recover_omitted_input_copies(partial,initial,{'files':{str(source):{'kind':'file','sha256':'0'*64}}})
            self.assertFalse((raw/relative).exists())

    def test_missing_response_is_never_reconstructed(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve();raw=root/'http';raw.mkdir();binding=root/'binding.json';binding.write_text(json.dumps({'evidenceRoot':str(raw),'files':{'response.json':'0'*64}}));initial=root/'manifest.json';initial.write_text(json.dumps({'cohorts':{'http':{'path':str(binding),'sha256':module.m.sha(binding)}}}))
            with self.assertRaisesRegex(ValueError,'raw result cannot'):module.recover_omitted_input_copies(root,initial,{'files':{}})
            self.assertFalse((raw/'response.json').exists())

    def test_changed_transport_never_creates_partial_namespace(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve();archive=root/'partial.zip';archive.write_bytes(b'changed')
            with patch.object(module,'PARTIAL',root/'partial'),self.assertRaisesRegex(ValueError,'ZIP identity differs'):module.restore_partial(archive)
            self.assertFalse((root/'partial').exists())

    def test_authenticated_transport_still_rejects_path_traversal(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve();archive=root/'partial.zip'
            with zipfile.ZipFile(archive,'w')as package:package.writestr('../escape',b'payload')
            with patch.object(module,'PARTIAL',root/'partial'),patch.object(module,'PARTIAL_ARCHIVE_BYTES',archive.stat().st_size),patch.object(module,'PARTIAL_ARCHIVE_SHA',module.m.sha(archive)),self.assertRaisesRegex(ValueError,'unsafe'):module.restore_partial(archive)
            self.assertFalse((root/'partial').exists());self.assertFalse((root/'escape').exists())

    def test_wrong_platform_does_not_read_partial_or_launch(self):
        with patch.object(module.sys,'platform','darwin'),patch.object(module,'authenticate_retained_producers')as auth,patch.object(module.m,'unpack')as unpack:
            with self.assertRaisesRegex(ValueError,'native Linux x86'):module.main(Path('/missing'),Path('/missing'))
            auth.assert_not_called();unpack.assert_not_called()

    def test_wrong_interpreter_does_not_restore_or_launch(self):
        with patch.object(module.sys,'platform','linux'),patch.object(module.platform,'machine',return_value='x86_64'),patch.object(module.sys,'executable','/unqualified-python'),patch.object(module.m,'unpack')as unpack:
            with self.assertRaisesRegex(ValueError,'frozen verifier'):module.main(Path('/missing'),Path('/missing'))
            unpack.assert_not_called()

    def test_retained_producer_corruption_is_rejected(self):
        with tempfile.TemporaryDirectory()as directory:
            root=Path(directory).resolve();store=root/'producer-snapshots';store.mkdir();source=store/'source';source.write_bytes(b'original');expected=module.m.sha(source)
            (root/'producer-inputs.json').write_text(json.dumps({'original-path':expected}))
            (root/'producer-snapshot-references.json').write_text(json.dumps({'original-path':{'path':str(source),'sha256':expected}}))
            module.authenticate_retained_producers(root);source.write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError,'snapshot differs'):module.authenticate_retained_producers(root)


if __name__=='__main__':unittest.main()
