"""Independent authentication transitions with owned token fixtures."""
from contextlib import closing
import hashlib
import sqlite3
import sys

from check_vj_service_correctness import Client, write_json
from check_vjblog_application_equivalence import SEED, require, routes

CASES = ('login', 'refresh', 'refresh-replay', 'refresh-revoked', 'fresh-login', 'logout', 'logout-refresh')
TOKEN = 'A' * 63
SIBLING = 'B' * 63
FAMILY = '11111111-1111-4111-8111-111111111111'


def prepare(runtime, action):
    if action in ('login', 'fresh-login'):
        return
    used = SEED if action == 'refresh-replay' else ''
    revoked = SEED if action in ('refresh-revoked', 'logout-refresh') else ''
    with closing(sqlite3.connect(runtime / 'data/vjblog.db')) as db:
        db.execute('INSERT INTO refresh_tokens (token_hash,family_id,user_id,created_at,expires_at,used_at,revoked_at) '
                   'VALUES (?,?,?,?,?,?,?)',
                   (hashlib.sha256(TOKEN.encode()).hexdigest(), FAMILY, 1, SEED, '2099-01-01 00:00:00', used, revoked))
        if action in ('refresh-replay', 'logout'):
            sibling_hash = hashlib.sha256(SIBLING.encode()).hexdigest()
            db.execute('INSERT INTO refresh_tokens (token_hash,family_id,user_id,created_at,expires_at) '
                       'VALUES (?,?,?,?,?)', (sibling_hash, FAMILY, 1, SEED, '2099-01-01 00:00:00'))
            if action == 'refresh-replay':
                db.execute('UPDATE refresh_tokens SET replaced_by_hash=? WHERE token_hash=?',
                           (sibling_hash, hashlib.sha256(TOKEN.encode()).hexdigest()))
        db.commit()


def family_revoked(flow):
    rows = flow.sql('SELECT revoked_at FROM refresh_tokens WHERE family_id=?', (FAMILY,))
    return len(rows) == 2 and all(bool(row[0]) for row in rows)


def run(flow, action):
    flow.server.__enter__()
    try:
        Client(flow.server, flow.port, blog=True).ready(lambda value: value['status'] == 'ok')
        if action in ('login', 'fresh-login'):
            flow.step(action, 'POST', '/api/auth/login', 200,
                      data={'username': 'admin', 'password': 'admin'},
                      token_label='login' if action == 'login' else 'fresh')
        else:
            flow.values['login-refresh'] = TOKEN
            flow.families[FAMILY] = '@family-login'
            flow.refresh[hashlib.sha256(TOKEN.encode()).hexdigest()] = '@refresh-hash-login'
            flow.refresh[TOKEN] = '@refresh-login'
            if action in ('refresh-replay', 'logout'):
                flow.refresh[hashlib.sha256(SIBLING.encode()).hexdigest()] = '@refresh-hash-sibling'
            if action == 'refresh':
                flow.step(action, 'POST', '/api/auth/refresh', 200, data={'refresh_token': TOKEN}, token_label='rotation')
            elif action == 'logout':
                flow.step(action, 'POST', '/api/auth/logout', 200, data={'refresh_token': TOKEN},
                          effect=lambda: family_revoked(flow))
            elif action == 'refresh-replay':
                flow.step(action, 'POST', '/api/auth/refresh', 401, data={'refresh_token': TOKEN},
                          effect=lambda: family_revoked(flow))
            else:
                flow.step(action, 'POST', '/api/auth/refresh', 401, data={'refresh_token': TOKEN},
                          effect=lambda: bool(flow.sql('SELECT revoked_at FROM refresh_tokens WHERE token_hash=?',
                              (hashlib.sha256(TOKEN.encode()).hexdigest(),))[0][0]))
        require(flow.records[-1]['valid'], 'authentication action failed')
    finally:
        flow.server.__exit__(*sys.exc_info())
        write_json(flow.directory / 'final-effects.json', flow.effects())
        with closing(sqlite3.connect(flow.database)) as db:
            require(db.execute('PRAGMA integrity_check').fetchall() == [('ok',)], 'shutdown database integrity')
        write_json(flow.directory / 'coverage.json', {'covered': sorted(flow.covered), 'registered': flow.registered_routes,
            'uncovered': [row for row in flow.registered_routes if (row['method'], row['path']) not in flow.covered]})
