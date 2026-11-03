"""Fixed fixture manifests retain qualified seed bytes and public auth inputs."""
from pathlib import Path
import gzip,hashlib,importlib.util,json,sqlite3,sys,tempfile,unittest
from unittest.mock import patch
SOURCE=Path(__file__).resolve().parents[2]/'scripts/maintenance/blog_fixtures.py'
sys.path.insert(0,str(SOURCE.parent))
spec=importlib.util.spec_from_file_location('blog_fixtures',SOURCE);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)


class FixtureTests(unittest.TestCase):
    def test_manifest_uses_qualified_seed_and_exact_archived_public_hash(self):
        with tempfile.TemporaryDirectory()as temporary:
            frozen=Path(temporary).resolve();work=frozen/'products/category-edit/run-one';(work/'seed/data').mkdir(parents=True)
            seed=work/'seed/data/vjblog.db';seed.write_bytes(b'qualified seed bytes')
            db=work/'closed.db';connection=sqlite3.connect(db);connection.execute('CREATE TABLE users(username TEXT,password_hash TEXT,role TEXT)');password='$2b$10$'+'A'*53;connection.execute('INSERT INTO users VALUES(?,?,?)',('admin',password,'admin'));connection.commit();connection.close()
            data=db.read_bytes();archive=work/'closed.db.gz';archive.write_bytes(gzip.compress(data,mtime=0))
            record={'path':str(archive),'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'plainBytes':len(data),'plainSha256':hashlib.sha256(data).hexdigest()}
            report={'workRoot':str(work),'configuration':{'profile':'category-edit'},'performance':'not acquired','results':[{'lane':'node-equivalent','round':1,'concurrency':1,'fixture':{'databaseArchive':record}}]}
            first=module.manifest('category-edit',report,frozen);second=module.manifest('category-edit',report,frozen)
            self.assertEqual(first,second);self.assertEqual(first['authentication']['passwordHash'],password);self.assertEqual(first['seed']['sha256'],module.m.sha(seed))
            record['plainSha256']='0'*64
            with self.assertRaisesRegex(ValueError,'database bytes'):module.manifest('category-edit',report,frozen)

    def test_changed_packet_never_restores_fixture_namespace(self):
        with patch.object(module.shared.c,'restore_partial',side_effect=ValueError('packet identity differs'))as restore:
            with self.assertRaisesRegex(ValueError,'identity'):module.restore(None)
            self.assertEqual(restore.call_args.kwargs['expected_sha'],module.ARCHIVE_SHA)

    def test_writable_fixture_mount_is_rejected(self):
        with patch.object(Path,'read_text',return_value='1 0 0:0 / /other rw - ext4 /dev/example rw\n'):
            with self.assertRaisesRegex(ValueError,'read-only mount'):module.require_read_only_inputs(Path('/owned-stage'))


if __name__=='__main__':unittest.main()
