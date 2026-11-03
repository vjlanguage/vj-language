"""Lossless source retention must reject malformed or changing dependencies."""
import copy
import gzip
import importlib.util
import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest.mock import patch

SOURCE = Path(__file__).resolve().parents[2] / 'scripts/checks/product/input_capsule.py'
SPEC = importlib.util.spec_from_file_location('input_capsule', SOURCE)
M = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(M)


class CapsuleTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.name = '/source/value'
        self.base = self.root / 'base.tar.gz'
        self.index = self.root / 'base.json'
        self.index.write_text(json.dumps({self.name: M.sha(b'old')}))
        self.tar = self.make_tar()
        self.base.write_bytes(gzip.compress(self.tar, mtime=0))
        self.payload = self.root / 'overlay.gz'
        self.payload.write_bytes(gzip.compress(b'new', mtime=0))
        self.current = {self.name: M.sha(b'new')}
        self.path = self.root / 'capsule.json'
        self.value = {'schema': 'vj.input-capsule/v1', 'base': {
            'archive': self.reference(self.base), 'inventory': self.reference(self.index)},
            'identities': self.current, 'overlays': {self.name: {
                'encoding': 'gzip', 'payload': self.reference(self.payload),
                'decodedBytes': 3, 'sha256': M.sha(b'new')}}}
        self.save()

    def reference(self, path):
        data = path.read_bytes()
        return {'path': str(path), 'bytes': len(data), 'sha256': M.sha(data)}

    def make_tar(self, duplicate=False):
        stream = io.BytesIO()
        with tarfile.open(fileobj=stream, mode='w', format=tarfile.PAX_FORMAT) as archive:
            for _ in range(2 if duplicate else 1):
                member = tarfile.TarInfo(self.name.lstrip('/'))
                member.size = 3
                archive.addfile(member, io.BytesIO(b'old'))
        return stream.getvalue()

    def save(self):
        self.path.write_text(json.dumps(self.value))

    def change_base(self, data):
        self.base.write_bytes(gzip.compress(data, mtime=0))
        self.value['base']['archive'] = self.reference(self.base)
        self.save()

    def test_reconstructs_complete_current_identity(self):
        result = M.verify(self.path, self.current)
        self.assertEqual((result['entries'], result['overlays'], result['expandedBytes']), (1, 1, 3))
        self.assertFalse(result['producerAdmission'])

    def test_missing_and_extra_overlays_rejected(self):
        for name in ('missing', 'extra'):
            with self.subTest(name=name):
                original = copy.deepcopy(self.value)
                if name == 'missing':
                    self.value['overlays'].clear()
                else:
                    self.value['overlays']['/source/other'] = copy.deepcopy(self.value['overlays'][self.name])
                self.save()
                with self.assertRaises(ValueError):
                    M.verify(self.path, self.current)
                self.value = original

    def test_complete_expected_inventory_required(self):
        with self.assertRaises(ValueError):
            M.verify(self.path, {'/source/other': M.sha(b'new')})

    def test_tar_end_alignment_and_duplicate_member(self):
        for data in (self.tar[:1536], self.tar + b'\0', self.make_tar(duplicate=True)):
            with self.subTest(size=len(data)):
                self.change_base(data)
                with self.assertRaises(ValueError):
                    M.verify(self.path, self.current)

    def test_extra_gzip_frame_rejected(self):
        self.payload.write_bytes(self.payload.read_bytes() + gzip.compress(b'', mtime=0))
        self.value['overlays'][self.name]['payload'] = self.reference(self.payload)
        self.save()
        with self.assertRaises(ValueError):
            M.verify(self.path, self.current)

    def test_descriptor_bound_precedes_read(self):
        with patch.object(M, 'MAX_JSON', 16):
            with self.assertRaisesRegex(ValueError, 'budget'):
                M.verify(self.path, self.current)

    def test_real_expanded_budget_includes_padding(self):
        with patch.object(M, 'MAX_EXPANDED', 1024):
            with self.assertRaises(ValueError):
                M.verify(self.path, self.current)

    def test_pax_metadata_bound(self):
        member = tarfile.TarInfo('pax')
        member.type = tarfile.XHDTYPE
        member.size = 8193
        self.change_base(member.tobuf() + bytes(9216) + bytes(1024))
        with self.assertRaises(ValueError):
            M.BoundedTarInfo.frombuf(member.tobuf()[:512], 'utf-8', 'surrogateescape')
        with self.assertRaises((ValueError, tarfile.TarError)):
            M.verify(self.path, self.current)

    def test_symlink_payload_rejected(self):
        other = self.root / 'copy.gz'
        self.payload.rename(other)
        self.payload.symlink_to(other)
        with self.assertRaises(ValueError):
            M.verify(self.path, self.current)

    def test_descriptor_inode_replacement_rejected(self):
        original = M.read_reference
        fired = False

        def replacing(reference, limit):
            nonlocal fired
            result = original(reference, limit)
            if reference['path'] == str(self.payload) and not fired:
                fired = True
                temporary = self.root / 'replacement.json'
                temporary.write_bytes(self.path.read_bytes())
                temporary.replace(self.path)
            return result

        with patch.object(M, 'read_reference', replacing):
            with self.assertRaises(ValueError):
                M.verify(self.path, self.current)

    def test_dependency_change_after_read_rejected(self):
        original = M.read_reference

        def changing(reference, limit):
            result = original(reference, limit)
            if reference['path'] == str(self.payload):
                self.base.write_bytes(b'changed')
            return result

        with patch.object(M, 'read_reference', changing):
            with self.assertRaises(ValueError):
                M.verify(self.path, self.current)


if __name__ == '__main__':
    unittest.main()
