"""Dependency retention must survive a fresh namespace without losing links or bytes."""
from pathlib import Path
import copy,importlib.util,os,tempfile,unittest
SOURCE=Path(__file__).resolve().parents[2]/'scripts/lib/maintenance/dependency_archive.py'
SPEC=importlib.util.spec_from_file_location('dependency_archive',SOURCE);module=importlib.util.module_from_spec(SPEC);SPEC.loader.exec_module(module)

class DependencyArchiveTest(unittest.TestCase):
    def test_private_variants_and_private_symlink_names_are_rejected(self):
        for name,link in [('.env.local',False),('.ENV.PRODUCTION',False),('.env',True)]:
            with self.subTest(name=name),tempfile.TemporaryDirectory()as directory:
                base=Path(directory).resolve();root=base/'runtime';root.mkdir();(root/'settings.txt').write_bytes(b'fixture')
                if link:(root/name).symlink_to('settings.txt')
                else:(root/name).write_bytes(b'fixture')
                with self.assertRaisesRegex(ValueError,'private configuration'):
                    module.capture(root,base/'package',allowed_roots=[root],max_expanded=1024,max_compressed=65536)

    def test_sidecar_mtime_changes_cannot_reuse_original_archive_identity(self):
        with tempfile.TemporaryDirectory()as directory:
            base=Path(directory).resolve();root=base/'runtime';root.mkdir();path=root/'cache.pyc';path.write_bytes(b'cache');os.utime(path,ns=(1000000001,1000000001));archive=base/'package'
            manifest=module.capture(root,archive,allowed_roots=[root],max_expanded=1024,max_compressed=65536)
            for delta in [1,1000000000]:
                altered=copy.deepcopy(manifest);altered['files'][str(path)]['mtimeNs']+=delta
                with self.assertRaisesRegex(ValueError,'mtime'):module.verify_archive(archive,altered)

    def test_cross_package_interpreter_link_keeps_its_exact_target(self):
        with tempfile.TemporaryDirectory()as directory:
            base=Path(directory).resolve();python=base/'python';node=base/'node';python.mkdir();node.mkdir();(python/'interpreter').write_bytes(b'fixed runtime');(node/'python').symlink_to(python/'interpreter');allowed=[python,node]
            first=module.capture(python,base/'python.tar.gz',allowed_roots=allowed,max_expanded=1024,max_compressed=65536)
            second=module.capture(node,base/'node.tar.gz',allowed_roots=allowed,max_expanded=1024,max_compressed=65536)
            python.rename(base/'old-python');node.rename(base/'old-node');module.restore(base/'python.tar.gz',first,allowed_roots=allowed,max_expanded=1024);module.restore(base/'node.tar.gz',second,allowed_roots=allowed,max_expanded=1024)
            self.assertEqual(os.readlink(node/'python'),str(python/'interpreter'));self.assertEqual((node/'python').read_bytes(),b'fixed runtime')

    def test_roundtrip_restores_original_bytes_links_and_cache_mtime(self):
        with tempfile.TemporaryDirectory()as directory:
            base=Path(directory).resolve();root=base/'runtime';root.mkdir();(root/'module.py').write_bytes(b'source');(root/'cache.pyc').write_bytes(b'original cache');(root/'alias').symlink_to('module.py');os.utime(root/'module.py',ns=(1000000000,1000000000))
            archive=base/'package.tar.gz';manifest=module.capture(root,archive,allowed_roots=[root],max_expanded=1024,max_compressed=65536)
            root.rename(base/'retired-source');module.restore(archive,manifest,allowed_roots=[root],max_expanded=1024)
            self.assertEqual((root/'cache.pyc').read_bytes(),b'original cache');self.assertEqual(os.readlink(root/'alias'),'module.py');self.assertEqual((root/'module.py').stat().st_mtime_ns,1000000000)

    def test_external_link_rejected_before_package_write(self):
        with tempfile.TemporaryDirectory()as directory:
            base=Path(directory).resolve();root=base/'runtime';root.mkdir();(base/'unowned').write_bytes(b'private');(root/'escape').symlink_to('../unowned');archive=base/'package'
            with self.assertRaisesRegex(ValueError,'escapes'):module.capture(root,archive,allowed_roots=[root],max_expanded=1024,max_compressed=65536)
            self.assertFalse(archive.exists())

    def test_corruption_and_existing_different_data_are_rejected(self):
        with tempfile.TemporaryDirectory()as directory:
            base=Path(directory).resolve();root=base/'runtime';root.mkdir();(root/'file').write_bytes(b'original');archive=base/'package';manifest=module.capture(root,archive,allowed_roots=[root],max_expanded=1024,max_compressed=65536)
            (root/'file').write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError,'overwrite'):module.restore(archive,manifest,allowed_roots=[root],max_expanded=1024)
            archive.write_bytes(b'corrupt')
            with self.assertRaisesRegex(ValueError,'identity'):module.restore(archive,manifest,allowed_roots=[root],max_expanded=1024)

    def test_compression_and_expansion_caps_never_publish_success_manifest(self):
        with tempfile.TemporaryDirectory()as directory:
            base=Path(directory).resolve();root=base/'runtime';root.mkdir();(root/'file').write_bytes(os.urandom(16384))
            for name,expanded,compressed in [('expanded',1,65536),('compressed',65536,100)]:
                archive=base/name
                with self.assertRaisesRegex(ValueError,'quota'):module.capture(root,archive,allowed_roots=[root],max_expanded=expanded,max_compressed=compressed)
                self.assertFalse(Path(str(archive)+'.json').exists())

if __name__=='__main__':unittest.main()
