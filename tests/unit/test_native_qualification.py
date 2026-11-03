"""Private native validation transport must authenticate bounded inputs."""
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch, Mock

SOURCE = Path(__file__).resolve().parents[2]/'scripts/maintenance/native_qualification.py'
SPEC = importlib.util.spec_from_file_location('native_qualification',SOURCE)
module = importlib.util.module_from_spec(SPEC);SPEC.loader.exec_module(module)

class NativeQualificationTest(unittest.TestCase):
    def outer(self, path, control, kinds=None):
        kinds = kinds or {}
        with tarfile.open(path, 'w') as archive:
            for name, data in [('control.json',json.dumps(control).encode()),('core-inputs.tar.gz',b''),('extra-inputs.tar.gz',b'')]:
                entry = tarfile.TarInfo(name)
                entry.type = kinds.get(name,tarfile.REGTYPE)
                entry.size = len(data) if entry.isfile() else 0
                archive.addfile(entry,io.BytesIO(data) if entry.size else None)

    def archive(self,name,data=b'payload',kind=tarfile.REGTYPE):
        stream=io.BytesIO()
        with tarfile.open(fileobj=stream,mode='w:gz')as archive:
            entry=tarfile.TarInfo(name);entry.type=kind;entry.size=len(data)if kind==tarfile.REGTYPE else 0
            archive.addfile(entry,io.BytesIO(data)if entry.size else None)
        stream.seek(0);return stream

    def test_exact_hash_and_member_set(self):
        with tempfile.TemporaryDirectory()as directory,patch.object(module,'ROOT',Path(directory)):
            target=Path(directory)/'a.txt';name=str(target).lstrip('/')
            self.assertEqual(module.unpack_stream(self.archive(name),{str(target):hashlib.sha256(b'payload').hexdigest()},32),7)
            self.assertEqual(target.read_bytes(),b'payload')
            with self.assertRaisesRegex(RuntimeError,'overwrite'):
                module.unpack_stream(self.archive(name),{str(target):hashlib.sha256(b'payload').hexdigest()},32)

    def test_reject_path_escape_and_symlink_parent(self):
        with tempfile.TemporaryDirectory()as directory, tempfile.TemporaryDirectory()as other,patch.object(module,'ROOT',Path(directory)):
            for name in ['/etc/a','etc/a',str(Path(directory)/'..'/'outside').lstrip('/')]:
                with self.assertRaises(RuntimeError):module.safe_member(name)
            (Path(directory)/'escape').symlink_to(other,target_is_directory=True)
            with self.assertRaises(RuntimeError):module.safe_member(str(Path(directory)/'escape/a').lstrip('/'))

    def test_reject_link_hash_mismatch_and_expansion_limit(self):
        for kind,budget,expected in [(tarfile.SYMTYPE,32,'x'),(tarfile.REGTYPE,6,'x'),(tarfile.REGTYPE,32,'wrong')]:
            with tempfile.TemporaryDirectory()as directory,patch.object(module,'ROOT',Path(directory)):
                target=Path(directory)/'a';name=str(target).lstrip('/')
                with self.assertRaises(RuntimeError):module.unpack_stream(self.archive(name,kind=kind),{str(target):expected},budget)

    def test_reject_omitted_or_undeclared_members(self):
        with tempfile.TemporaryDirectory()as directory,patch.object(module,'ROOT',Path(directory)):
            target=Path(directory)/'a';name=str(target).lstrip('/')
            with self.assertRaises(RuntimeError):module.unpack_stream(self.archive(name),{},32)
            with self.assertRaises(RuntimeError):
                module.unpack_stream(self.archive(name),{str(target):hashlib.sha256(b'payload').hexdigest(),str(Path(directory)/'b'):'missing'},32)

    def test_relative_or_symlink_node_never_starts_a_process(self):
        with tempfile.TemporaryDirectory() as directory,patch.object(module.subprocess,'Popen') as popen:
            node = Path(directory)/'node';node.write_bytes(b'node')
            link = Path(directory)/'alias';link.symlink_to(node)
            for candidate in [Path('node'),link]:
                with self.assertRaisesRegex(RuntimeError,'canonical Node'):
                    module.run(Path(directory)/'missing','unused',candidate)
            popen.assert_not_called()

    def test_continuation_requires_manifest_and_identity_together(self):
        with patch.object(module.subprocess,'Popen') as popen:
            for manifest,identity in [(Path('/missing'),None),(None,'unbound')]:
                with self.assertRaisesRegex(RuntimeError,'exact manifest identity'):
                    module.run(Path('/missing'),'unused',Path('/missing'),manifest,identity)
            popen.assert_not_called()

    def test_replaced_manifest_is_rejected_before_service_or_process_admission(self):
        with tempfile.TemporaryDirectory() as directory,patch.object(module,'ROOT',Path(directory).resolve()),patch.object(module.sys,'path',list(module.sys.path)),patch.object(module.subprocess,'Popen') as popen:
            manifest=module.ROOT/'docs/plan/evidence/current-native-linux-x86-d73-20261026T1/manifest-service.json'
            manifest.parent.mkdir(parents=True);manifest.write_bytes(b'approved')
            approved=module.sha(manifest);check=Mock()
            def replace_during_construction(*args):
                manifest.write_bytes(b'replaced')
                return SimpleNamespace(manifest_sha256=module.sha(manifest))
            fake={'correctness_evidence':SimpleNamespace(EvidenceSet=replace_during_construction),'check_vj_complete_correctness_gate':SimpleNamespace(check_service=check)}
            with patch.dict(module.sys.modules,fake),self.assertRaisesRegex(RuntimeError,'changed during admission'):
                module.authenticate_service_anchor(manifest,approved)
            check.assert_not_called();popen.assert_not_called()

    def test_physical_bundle_cap_precedes_hash_and_process(self):
        with tempfile.TemporaryDirectory() as directory,patch.object(module.sys,'platform','linux'),patch.object(module.platform,'machine',return_value='x86_64'),patch.object(module,'sha') as digest,patch.object(module.subprocess,'Popen') as popen:
            node=Path(directory).resolve()/'node';node.write_bytes(b'node')
            bundle=Path(directory)/'bundle'
            with bundle.open('wb') as stream:stream.truncate(module.MAX_TRANSFER+1)
            with self.assertRaisesRegex(RuntimeError,'hard limit'):module.run(bundle,'unused',node)
            digest.assert_not_called();popen.assert_not_called()

    def test_outer_links_and_oversized_control_are_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            for kind in [tarfile.SYMTYPE,tarfile.LNKTYPE,tarfile.DIRTYPE]:
                bundle=Path(directory)/'bundle'
                self.outer(bundle,{}, {'core-inputs.tar.gz':kind})
                with tarfile.open(bundle) as archive,self.assertRaisesRegex(RuntimeError,'outer bundle'):module.bundle_members(archive)
            self.outer(bundle,{'padding':'a'*100})
            with patch.object(module,'MAX_CONTROL',32),tarfile.open(bundle) as archive,self.assertRaisesRegex(RuntimeError,'control size'):module.bundle_members(archive)

    def test_manifest_cannot_increase_expansion_budget(self):
        with tempfile.TemporaryDirectory() as directory,patch.object(module.sys,'platform','linux'),patch.object(module.platform,'machine',return_value='x86_64'),patch.object(module,'unpack_stream') as unpack,patch.object(module.subprocess,'Popen') as popen:
            node=Path(directory).resolve()/'node';node.write_bytes(b'node')
            bundle=Path(directory)/'bundle'
            for limit in [module.MAX_EXPANDED+1,True,0]:
                self.outer(bundle,{'schema':'vj.native-verifier-bundle/v1','producerSha256':module.PRODUCER,'expandedBudgetBytes':limit})
                with self.assertRaisesRegex(RuntimeError,'hard input budget'):module.run(bundle,module.sha(bundle),node)
            unpack.assert_not_called();popen.assert_not_called()

    def test_pack_preflight_rejects_oversize_before_source_read(self):
        with tempfile.TemporaryDirectory() as directory,patch.object(module,'ROOT',Path(directory)):
            root=Path(directory);binary=root/'out/bin/vj';binary.parent.mkdir(parents=True);binary.write_bytes(b'vj')
            core=root/'docs/plan/evidence/current-5cd717f4-borrowed-host-20261026T1/service';core.mkdir(parents=True)
            (core/'inputs.tar.gz').write_bytes(b'core')
            (core/'identities.json').write_text(json.dumps({str(binary):module.sha(binary)}))
            (core/'input-archive.json').write_text(json.dumps({'sha256':module.sha(core/'inputs.tar.gz'),'expandedBytes':4}))
            (binary.parent.parent/'CPP-BUILD.json').write_bytes(b'{}')
            templates=root/'docs/plan/evidence/current-d73d988b-correctness-20261026T1';templates.mkdir(parents=True)
            for name in ['acquire_role.py','acquisition_host.py','run_all.py','gate.py','commands.json','deadlines.json']:(templates/name).write_bytes(b'{}')
            scripts=root/'scripts';scripts.mkdir();huge=scripts/'huge.py'
            with huge.open('wb') as stream:stream.truncate(module.MAX_SOURCE+1)
            output=root/'bundle'
            with patch.object(module,'BINARY',binary),patch.object(module,'PRODUCER',module.sha(binary)),self.assertRaisesRegex(RuntimeError,'file contract'):module.pack(output)
            self.assertFalse(output.exists())

if __name__=='__main__':unittest.main()
