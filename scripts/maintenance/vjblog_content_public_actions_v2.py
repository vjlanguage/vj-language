"""Independent Blog content actions with database-owned fixtures."""
from contextlib import closing
import sqlite3
import sys

from check_vj_service_correctness import Client, write_json
from check_vjblog_application_equivalence import SEED, require, routes

CASES = ('create-post', 'update-post', 'read-created-post', 'delete-posts',
         'create-page', 'update-page', 'read-created-page', 'admin-created-page', 'delete-pages',
         'update-settings')
POST = {'title': 'Atomic post', 'slug': 'atomic-post', 'excerpt': 'Post effect',
        'body_source': '# Atomic post', 'status': 'draft', 'category_ids': [1], 'tag_ids': [1]}
PAGE = {'title': 'Atomic page', 'slug': 'atomic-page', 'excerpt': 'Page effect',
        'body_source': '# Atomic page', 'status': 'draft', 'show_in_nav': '1', 'nav_order': '1',
        'nav_label': 'Page', 'cover_media_id': '0', 'seo_title': '', 'seo_description': ''}
SETTINGS = {'site_title': 'Atomic site', 'site_tagline': 'Same effects', 'site_description': 'Checked',
            'site_footer_text': '', 'site_about_url': '/about', 'site_github_url': '', 'site_x_url': '',
            'site_logo_media_id': '0', 'site_favicon_media_id': '0', 'public_theme': 'default',
            'author_display_name': 'Admin', 'author_bio': '', 'author_avatar_media_id': '0',
            'author_website_url': '', 'author_github_url': '', 'author_x_url': ''}


def prepare(runtime, action):
    if action.startswith('create-') or action == 'update-settings':
        return
    table = 'posts' if action in ('update-post', 'read-created-post', 'delete-posts') else 'pages'
    public_read = action in ('read-created-post', 'read-created-page', 'admin-created-page')
    status = 'published' if public_read else 'draft'
    title = 'Atomic post' if table == 'posts' else 'Atomic page'
    slug = 'atomic-post' if table == 'posts' else 'atomic-page'
    body = '# ' + title
    html = '<h1 id="atomic-' + ('post' if table == 'posts' else 'page') + '">' + title + '</h1>'
    with closing(sqlite3.connect(runtime / 'data/vjblog.db')) as db:
        db.execute('INSERT INTO ' + table + ' (title,slug,body_source,body_html,status,created_at,updated_at) '
                   'VALUES (?,?,?,?,?,?,?)', (title, slug, body, html, status, SEED, SEED))
        if table == 'posts':
            post_id = db.execute('SELECT id FROM posts WHERE slug=?', (slug,)).fetchone()[0]
            db.execute('INSERT INTO post_categories (post_id,category_id) VALUES (?,?)', (post_id, 1))
            db.execute('INSERT INTO post_tags (post_id,tag_id) VALUES (?,?)', (post_id, 1))
            if public_read:
                db.execute('UPDATE posts SET published_at=? WHERE slug=?', (SEED, slug))
        db.commit()


def run(flow, action):
    flow.server.__enter__()
    try:
        Client(flow.server, flow.port, blog=True).ready(lambda value: value['status'] == 'ok')
        if action not in ('read-created-post', 'read-created-page'):
            flow.step('login', 'POST', '/api/auth/login', 200,
                      data={'username': 'admin', 'password': 'admin'}, token_label='login')
            require(flow.records[-1]['valid'] and 'login-access' in flow.values, 'authentication setup failed')
        if action == 'update-settings':
            flow.step(action, 'PATCH', '/api/v1/admin/settings', 200, auth='login-access', data=SETTINGS,
                      effect=lambda: flow.sql("SELECT value FROM site_settings WHERE key='site_title'") == [('Atomic site',)])
        else:
            is_post = action in ('create-post', 'update-post', 'read-created-post', 'delete-posts')
            table, slug, data = ('posts', 'atomic-post', POST) if is_post else ('pages', 'atomic-page', PAGE)
            if action.startswith('create-'):
                def created():
                    if flow.sql('SELECT status FROM ' + table + ' WHERE slug=?', (slug,)) != [('draft',)]:
                        return False
                    if not is_post:
                        return True
                    return (flow.sql('SELECT category_id FROM post_categories WHERE post_id=(SELECT id FROM posts WHERE slug=?)', (slug,)) == [(1,)]
                            and flow.sql('SELECT tag_id FROM post_tags WHERE post_id=(SELECT id FROM posts WHERE slug=?)', (slug,)) == [(1,)])
                flow.step(action, 'POST', '/api/v1/admin/' + table, 201, auth='login-access', data=data, effect=created)
            else:
                rows = flow.sql('SELECT id FROM ' + table + ' WHERE slug=?', (slug,))
                require(len(rows) == 1, 'content fixture missing')
                identity = str(rows[0][0])
                if action.startswith('update-'):
                    body = {**data, 'status': 'published'}
                    if is_post:
                        body['published_at'] = SEED
                    expected_html = '<h1 id="atomic-' + ('post' if is_post else 'page') + '">' + data['title'] + '</h1>'
                    flow.step(action, 'PATCH', '/api/v1/admin/' + table + '/' + identity, 200,
                              auth='login-access', data=body,
                              effect=lambda: flow.sql('SELECT status,body_html FROM ' + table + ' WHERE slug=?', (slug,)) ==
                              [('published', expected_html)])
                elif action.startswith('delete-'):
                    def deleted():
                        if flow.sql('SELECT id FROM ' + table + ' WHERE id=?', (identity,)):
                            return False
                        return (not is_post or
                                (not flow.sql('SELECT post_id FROM post_categories WHERE post_id=?', (identity,)) and
                                 not flow.sql('SELECT post_id FROM post_tags WHERE post_id=?', (identity,))))
                    flow.step(action, 'DELETE', '/api/v1/admin/' + table + '/' + identity, 200,
                              auth='login-access', effect=deleted)
                elif action == 'admin-created-page':
                    flow.step(action, 'GET', '/api/v1/admin/pages/' + identity, 200, auth='login-access')
                else:
                    flow.step(action, 'GET', '/api/' + table + '/' + slug, 200)
        require(flow.records[-1]['valid'], 'content action failed')
    finally:
        flow.server.__exit__(*sys.exc_info())
        write_json(flow.directory / 'final-effects.json', flow.effects())
        with closing(sqlite3.connect(flow.database)) as db:
            require(db.execute('PRAGMA integrity_check').fetchall() == [('ok',)], 'shutdown database integrity')
        write_json(flow.directory / 'coverage.json', {'covered': sorted(flow.covered), 'registered': flow.registered_routes,
            'uncovered': [row for row in flow.registered_routes if (row['method'], row['path']) not in flow.covered]})
