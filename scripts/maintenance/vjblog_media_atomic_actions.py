"""Independent Blog media actions with owned database and file fixtures."""
import base64
from contextlib import closing
import sqlite3
import sys

from check_vj_service_correctness import Client, write_json
from check_vjblog_application_equivalence import SEED, require, routes

CASES = ('upload-not-multipart', 'upload-empty-file', 'upload-invalid-mime', 'upload-media',
         'preview-media', 'update-media', 'bulk-media', 'delete-media')
PNG = base64.b64decode('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jWTkAAAAASUVORK5CYII=')
STORAGE = '/media/uploads/atomic.png'


def prepare(runtime, action):
    if action.startswith('upload-'):
        return
    path = runtime / STORAGE.lstrip('/')
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(PNG)
    with closing(sqlite3.connect(runtime / 'data/vjblog.db')) as db:
        db.execute('INSERT INTO media (storage_path,original_name,mime_type,size_bytes,alt_text,created_at) '
                   'VALUES (?,?,?,?,?,?)', (STORAGE, 'atomic.png', 'image/png', len(PNG), '', SEED))
        db.commit()


def run(flow, action):
    flow.server.__enter__()
    try:
        Client(flow.server, flow.port, blog=True).ready(lambda value: value['status'] == 'ok')
        flow.step('login', 'POST', '/api/auth/login', 200,
                  data={'username': 'admin', 'password': 'admin'}, token_label='login')
        require(flow.records[-1]['valid'] and 'login-access' in flow.values, 'authentication setup failed')
        invalid = 'vj-blog-atomic-invalid-upload'
        if action == 'upload-not-multipart':
            flow.step(action, 'POST', '/api/v1/admin/media', 400, auth='login-access', raw=b'{}',
                      content_type='application/json', effect=lambda: flow.sql('SELECT id FROM media') == [])
        elif action in ('upload-empty-file', 'upload-invalid-mime'):
            empty = action == 'upload-empty-file'
            filename, mime, body = ('empty.png', 'image/png', b'') if empty else ('bad.bin', 'application/octet-stream', b'not-an-image')
            multipart = (f'--{invalid}\r\nContent-Disposition: form-data; name="file"; filename="{filename}"\r\n'
                         f'Content-Type: {mime}\r\n\r\n').encode() + body + f'\r\n--{invalid}--\r\n'.encode()
            flow.step(action, 'POST', '/api/v1/admin/media', 400 if empty else 415, auth='login-access', raw=multipart,
                      content_type='multipart/form-data; boundary=' + invalid,
                      effect=lambda: flow.sql('SELECT id FROM media WHERE original_name=?', (filename,)) == [])
        elif action == 'upload-media':
            boundary = 'vj-blog-atomic-upload'
            body = (f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="atomic.png"\r\n'
                    'Content-Type: image/png\r\n\r\n').encode() + PNG + f'\r\n--{boundary}--\r\n'.encode()
            def stored(payload):
                row = payload['media'][0]
                path = flow.runtime / row['storage_path'].lstrip('/')
                require(path.resolve().is_relative_to(flow.runtime.resolve()) and path.read_bytes() == PNG,
                        'uploaded bytes differ')
                require(flow.sql('SELECT storage_path,size_bytes,mime_type,original_name FROM media WHERE id=?',
                                 (row['id'],)) == [(row['storage_path'], len(PNG), 'image/png', 'atomic.png')],
                        'upload metadata differs')
            flow.step(action, 'POST', '/api/v1/admin/media', 201, auth='login-access', raw=body,
                      content_type='multipart/form-data; boundary=' + boundary, capture=stored)
        else:
            rows = flow.sql('SELECT id FROM media WHERE storage_path=?', (STORAGE,))
            require(len(rows) == 1, 'media fixture missing')
            identity = str(rows[0][0])
            if action == 'preview-media':
                flow.step(action, 'GET', '/api/v1/admin/media/' + identity + '/preview', 200, auth='login-access')
            elif action == 'update-media':
                flow.step(action, 'PATCH', '/api/v1/admin/media/' + identity, 200, auth='login-access',
                          data={'alt_text': 'Updated alt'},
                          effect=lambda: flow.sql('SELECT alt_text FROM media WHERE id=?', (identity,)) == [('Updated alt',)])
            elif action == 'bulk-media':
                flow.step(action, 'POST', '/api/v1/admin/media/bulk', 200, auth='login-access',
                          data={'operation': 'update_alt_text', 'ids': [identity], 'alt_text': 'Bulk alt'},
                          effect=lambda: flow.sql('SELECT alt_text FROM media WHERE id=?', (identity,)) == [('Bulk alt',)])
            else:
                path = flow.runtime / STORAGE.lstrip('/')
                flow.step(action, 'DELETE', '/api/v1/admin/media/' + identity, 200, auth='login-access',
                          effect=lambda: not flow.sql('SELECT id FROM media WHERE id=?', (identity,)) and not path.exists())
        require(flow.records[-1]['valid'], 'media action failed')
    finally:
        flow.server.__exit__(*sys.exc_info())
        write_json(flow.directory / 'final-effects.json', flow.effects())
        with closing(sqlite3.connect(flow.database)) as db:
            require(db.execute('PRAGMA integrity_check').fetchall() == [('ok',)], 'shutdown database integrity')
        write_json(flow.directory / 'coverage.json', {'covered': sorted(flow.covered), 'registered': flow.registered_routes,
            'uncovered': [row for row in flow.registered_routes if (row['method'], row['path']) not in flow.covered]})
