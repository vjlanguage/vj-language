"""Independent Blog actions with database-owned setup fixtures."""
from contextlib import closing
import sqlite3
import sys

from check_vj_service_correctness import Client, write_json
from check_vjblog_application_equivalence import require, routes

TAXONOMY_ACTIONS = tuple(action + '-' + kind for kind in ('categories', 'tags')
                         for action in ('create', 'update', 'delete'))


def prepare(runtime, action):
    verb, kind = action.split('-', 1)
    if verb == 'create':
        return
    name = 'atomic-' + kind
    with closing(sqlite3.connect(runtime / 'data/vjblog.db')) as db:
        if kind == 'categories':
            db.execute('INSERT INTO categories (name, slug, description) VALUES (?, ?, ?)',
                       (name, name, 'Fixture'))
        else:
            db.execute('INSERT INTO tags (name, slug) VALUES (?, ?)', (name, name))
        db.commit()


def run(flow, action):
    verb, kind = action.split('-', 1)
    name = 'atomic-' + kind
    flow.server.__enter__()
    try:
        Client(flow.server, flow.port, blog=True).ready(lambda value: value['status'] == 'ok')
        flow.step('login', 'POST', '/api/auth/login', 200,
                  data={'username': 'admin', 'password': 'admin'}, token_label='login')
        require(flow.records[-1]['valid'] and 'login-access' in flow.values, 'authentication setup failed')
        if verb == 'create':
            flow.step(action, 'POST', '/api/v1/admin/' + kind, 201, auth='login-access',
                      data={'name': name, 'slug': name, 'description': 'Created'},
                      effect=lambda: flow.sql('SELECT slug FROM ' + kind + ' WHERE slug=?', (name,)) == [(name,)])
        else:
            rows = flow.sql('SELECT id FROM ' + kind + ' WHERE slug=?', (name,))
            require(len(rows) == 1, 'taxonomy fixture is missing')
            identity = str(rows[0][0])
            if verb == 'update':
                flow.step(action, 'PATCH', '/api/v1/admin/' + kind + '/' + identity, 200,
                          auth='login-access', data={'name': name + '-updated', 'slug': name + '-updated',
                                                     'description': 'Updated'},
                          effect=lambda: flow.sql('SELECT slug FROM ' + kind + ' WHERE id=?', (identity,)) ==
                          [(name + '-updated',)])
            else:
                flow.step(action, 'DELETE', '/api/v1/admin/' + kind + '/' + identity, 200,
                          auth='login-access', effect=lambda: not flow.sql('SELECT id FROM ' + kind + ' WHERE id=?', (identity,)))
        require(flow.records[-1]['valid'], 'taxonomy action failed')
    finally:
        flow.server.__exit__(*sys.exc_info())
        write_json(flow.directory / 'final-effects.json', flow.effects())
        with closing(sqlite3.connect(flow.database)) as db:
            require(db.execute('PRAGMA integrity_check').fetchall() == [('ok',)], 'shutdown database integrity')
        write_json(flow.directory / 'coverage.json', {'covered': sorted(flow.covered), 'registered': flow.registered_routes,
            'uncovered': [row for row in flow.registered_routes if (row['method'], row['path']) not in flow.covered]})
