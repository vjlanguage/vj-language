"""Generate D14K/v1 and SQL-independent public response expectations."""
import argparse
from collections import Counter
from contextlib import closing
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import sqlite3

VERSION = 'D14K/v1'
COUNTS = {'users': 500, 'categories': 200, 'tags': 200, 'media': 1000,
          'pages': 200, 'posts': 14500, 'post_categories': 14500,
          'post_tags': 58000, 'comments': 30000, 'vjblog_schema_migrations': 1}


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def post(number: int) -> dict:
    status = 'published' if number <= 10000 else 'draft' if number <= 12500 else 'scheduled'
    future = number > 13500
    date = f'2024-{1 + (number // 28) % 12:02d}-{1 + number % 28:02d} 12:00:00'
    published = None if status == 'draft' else '9999-01-01 00:00:00' if future else date
    author = 1 + (number - 1) % 500
    cover = 0 if number % 7 == 0 else 1 + (number - 1) % 1000
    category = 1 + (number - 1) % 200
    tags = [1 + (number - 1 + offset * 37) % 200 for offset in range(4)]
    topic = 'Alpha' if number % 10 == 0 else 'Beta'
    body = f'Post {number:05d} {topic} payload. ' * (4 + number % 17)
    return {'id': number, 'title': f'Post {number:05d} {topic}', 'slug': f'post-{number:05d}',
            'excerpt': f'Excerpt {number:05d} {topic}', 'body_source': body,
            'body_html': f'<p>{body}</p>', 'status': status, 'cover_media_id': cover or None,
            'seo_title': f'SEO {number:05d}', 'seo_description': f'Description {number:05d}',
            'author_id': author, 'published_at': published, 'created_at': date, 'updated_at': date,
            'category': category, 'tags': tags, 'public': number <= 10000 or 12501 <= number <= 13500}


def summary(row: dict) -> dict:
    author = row['author_id']
    cover = row['cover_media_id'] or 0
    return {'id': str(row['id']), 'title': row['title'], 'slug': row['slug'],
            'excerpt': row['excerpt'], 'published_at': row['published_at'] or row['created_at'],
            'author_username': 'admin' if author == 1 else f'user-{author:03d}',
            'author_display_name': f'User {author:03d}', 'cover_media_id': str(cover),
            'cover_storage_path': f'media/uploads/cover-{cover:04d}.png' if cover else '',
            'cover_alt_text': f'Cover {cover:04d}' if cover else '',
            'cover_mime_type': 'image/png' if cover else '', 'updated_at': row['updated_at']}


def ordered(rows: list[dict]) -> list[dict]:
    # Stable two-key order avoids reversing ID ties with descending dates.
    return sorted(sorted(rows, key=lambda row: row['id']),
                  key=lambda row: row['published_at'] or row['created_at'], reverse=True)


def page(rows: list[dict], number: int = 1, size: int = 10) -> dict:
    pages = max(1, (len(rows) + size - 1) // size)
    number = min(number, pages)
    return {'items': [summary(row) for row in rows[(number - 1) * size:number * size]],
            'page': str(number), 'page_size': str(size), 'total_items': str(len(rows)),
            'total_pages': str(pages)}


def expected_cases(rows: list[dict]) -> list[dict]:
    public = ordered([row for row in rows if row['public']])
    cases = []
    def add(path, body, status=200):
        cases.append({'path': path, 'status': status, 'body': body})
    add('/api/posts', page(public))
    for number, size in [(2, 50), (100000, 50), (1, 1)]:
        add(f'/api/posts?page={number}&limit={size}', page(public, number, size))
    for suffix in ['?page=0&limit=0', '?page=x&limit=x', '?page=1&page=2', '?page=9007199254740992']:
        add('/api/posts' + suffix, page(public))
    archive = Counter((row['published_at'] or row['created_at'])[:7] for row in public)
    add('/api/archive', {'items': [{'year': key[:4], 'month': key[5:], 'post_count': str(archive[key]),
                                  'label': key} for key in sorted(archive, reverse=True)]})
    for kind in ['categories', 'tags']:
        counts = Counter()
        for row in public:
            counts.update([row['category']] if kind == 'categories' else row['tags'])
        label = 'Category' if kind == 'categories' else 'Tag'
        add('/api/' + kind, {'items': [{'id': str(n), 'name': f'{label} {n:03d}',
              'slug': f'{kind[:-1] if kind == "tags" else "category"}-{n:03d}',
              'description': f'Category description {n:03d}' if kind == 'categories' else '',
              'public_post_count': str(counts[n])} for n in sorted(counts)]})
    for yearmonth in ['2024', '2024/12']:
        selected = [row for row in public if (row['published_at'] or row['created_at']).startswith(yearmonth.replace('/', '-'))]
        payload = page(selected)
        fields = ['id', 'title', 'slug', 'excerpt', 'published_at', 'author_username', 'author_display_name']
        payload['items'] = [{key: item[key] for key in fields} for item in payload['items']]
        payload.update(year='2024', month='12' if '/' in yearmonth else '')
        add('/api/archive/' + yearmonth, payload)
    for query in ['Alpha', 'NoSuchTerm']:
        selected = [row for row in public if query.lower() in (row['title'] + row['excerpt'] + row['body_source']).lower()]
        payload = page(selected); payload['query'] = query
        add('/api/search?q=' + query, payload)
    add('/api/search', {'error': 'invalid_query', 'message': 'Search query is required.'}, 400)
    for number in [1, 7, 12501]:
        row = rows[number - 1]; payload = summary(row); cover = row['cover_media_id'] or 0
        payload.update(body_html=row['body_html'], created_at=row['created_at'],
                       cover_original_name=f'cover-{cover:04d}.png' if cover else '',
                       cover_size_bytes='68' if cover else '0',
                       categories=[{'id': str(row['category']), 'name': f'Category {row["category"]:03d}',
                         'slug': f'category-{row["category"]:03d}', 'description': f'Category description {row["category"]:03d}'}],
                       tags=[{'id': str(n), 'name': f'Tag {n:03d}', 'slug': f'tag-{n:03d}', 'description': ''} for n in sorted(row['tags'])])
        add('/api/posts/' + row['slug'], {'post': payload})
    add('/api/metadata', {'site_title': 'D14K Blog', 'site_tagline': 'Deterministic production admission',
                         'site_description': 'D14K/v1 dataset', 'site_about_url': '/about',
                         'site_github_url': '', 'site_x_url': ''})
    add('/api/feed', {'site_title': 'D14K Blog', 'site_description': 'D14K/v1 dataset',
                     'limit': '20', 'items': [summary(row) for row in public[:20]]})
    for number in [1, 199]:
        add(f'/api/pages/page-{number:03d}', {'page': {
            'id': str(number), 'title': f'Page {number:03d}', 'slug': f'page-{number:03d}',
            'excerpt': f'Page excerpt {number:03d}', 'body_html': f'<p>Page {number:03d} body</p>',
            'show_in_nav': '0', 'nav_order': '0', 'nav_label': '', 'cover_media_id': '0',
            'cover_storage_path': '', 'cover_alt_text': '', 'cover_mime_type': '',
            'seo_title': '', 'seo_description': '', 'created_at': '2024-01-01 00:00:00',
            'updated_at': '2024-01-01 00:00:00'}})
    for number in [5, 999]:
        add(f'/api/pages/page-{number:03d}', {'error': 'not_found', 'message': 'Page not found.'}, 404)
    add('/api/archive/2024/13', {'error': 'invalid_archive', 'message': 'Archive year or month is invalid.'}, 400)
    add('/api/archive/1999', {'error': 'not_found', 'message': 'Archive year not found.'}, 404)
    selected = [row for row in public if 'alpha' in row['title'].lower()]
    payload = page(selected, 100000); payload['query'] = 'Alpha'
    add('/api/search?q=Alpha&page=100000', payload)
    for number in [10001, 13501, 99999]:
        add(f'/api/posts/post-{number:05d}', {'error': 'not_found', 'message': 'Post not found.'}, 404)
    return cases


def insert(db, table, records):
    if not records:
        return
    columns = list(records[0])
    db.executemany(f'INSERT INTO {table} ({",".join(columns)}) VALUES ({",".join("?" for _ in columns)})',
                   [[record[key] for key in columns] for record in records])


def generate(template: Path, output: Path) -> dict:
    now = datetime.now(timezone.utc)
    if not datetime(2025, 1, 1, tzinfo=timezone.utc) <= now < datetime(9999, 1, 1, tzinfo=timezone.utc):
        raise ValueError('Clock outside dataset scheduling contract')
    template_identity = sha256(template)
    with closing(sqlite3.connect(template.resolve().as_uri() + '?mode=ro', uri=True)) as source:
        schema = [row[0] for row in source.execute("SELECT sql FROM sqlite_master WHERE sql IS NOT NULL AND name NOT LIKE 'sqlite_%' ORDER BY CASE type WHEN 'table' THEN 0 WHEN 'index' THEN 1 WHEN 'view' THEN 2 ELSE 3 END,name")]
        credential = source.execute("SELECT password_hash FROM users WHERE username='admin' AND role='admin'").fetchone()
        if not credential:
            raise ValueError('Template lacks seeded admin credential')
    rows = [post(number) for number in range(1, 14501)]
    output.mkdir(parents=True, exist_ok=False)
    (output / 'data').mkdir()
    for directory in ['content', 'media/uploads', 'media/derived']:
        (output / directory).mkdir(parents=True)
    schema_text = ';\n'.join(schema) + ';\n'
    (output / 'schema.sql').write_text(schema_text)
    database = output / 'data/vjblog.db'
    date = '2024-01-01 00:00:00'
    with closing(sqlite3.connect(database)) as db:
        db.executescript(schema_text)
        with db:
            insert(db, 'users', [{'id': n, 'username': 'admin' if n == 1 else f'user-{n:03d}',
                  'password_hash': credential[0], 'role': 'admin' if n == 1 else 'editor',
                  'display_name': f'User {n:03d}', 'created_at': date} for n in range(1, 501)])
            insert(db, 'categories', [{'id': n, 'name': f'Category {n:03d}', 'slug': f'category-{n:03d}',
                  'description': f'Category description {n:03d}'} for n in range(1, 201)])
            insert(db, 'tags', [{'id': n, 'name': f'Tag {n:03d}', 'slug': f'tag-{n:03d}'} for n in range(1, 201)])
            insert(db, 'media', [{'id': n, 'storage_path': f'media/uploads/cover-{n:04d}.png',
                  'original_name': f'cover-{n:04d}.png', 'mime_type': 'image/png', 'size_bytes': 68,
                  'alt_text': f'Cover {n:04d}', 'created_at': date} for n in range(1, 1001)])
            insert(db, 'pages', [{'id': n, 'title': f'Page {n:03d}', 'slug': f'page-{n:03d}',
                  'excerpt': f'Page excerpt {n:03d}', 'body_source': f'Page {n:03d} body',
                  'body_html': f'<p>Page {n:03d} body</p>', 'status': 'draft' if n % 5 == 0 else 'published',
                  'created_at': date, 'updated_at': date} for n in range(1, 201)])
            insert(db, 'posts', [{key: value for key, value in row.items() if key not in {'category', 'tags', 'public'}} for row in rows])
            insert(db, 'post_categories', [{'post_id': row['id'], 'category_id': row['category']} for row in rows])
            insert(db, 'post_tags', [{'post_id': row['id'], 'tag_id': tag} for row in rows for tag in row['tags']])
            insert(db, 'comments', [{'id': (n - 1) * 3 + k, 'post_id': n, 'author_name': f'Commenter {k}',
                  'author_email': f'commenter{k}@example.invalid', 'body': f'Comment {n:05d}/{k}',
                  'status': 'approved' if k < 3 else 'pending', 'created_at': date} for n in range(1, 10001) for k in range(1, 4)])
            insert(db, 'site_settings', [{'key': key, 'value': value, 'updated_at': date} for key, value in {
                  'site_title': 'D14K Blog', 'site_tagline': 'Deterministic production admission',
                  'site_description': 'D14K/v1 dataset', 'site_about_url': '/about',
                  'site_github_url': '', 'site_x_url': ''}.items()])
            insert(db, 'vjblog_schema_migrations', [{'id': 1, 'version': 1, 'updated_at': date}])
        actual = {table: db.execute(f'SELECT COUNT(*) FROM {table}').fetchone()[0] for table in COUNTS}
        if actual != COUNTS or db.execute('PRAGMA integrity_check').fetchall() != [('ok',)]:
            raise ValueError('Dataset integrity/count admission failed')
        for link, owner, column in [('post_categories', 'categories', 'category_id'), ('post_tags', 'tags', 'tag_id')]:
            if db.execute(f'SELECT COUNT(*) FROM {link} l LEFT JOIN posts p ON p.id=l.post_id LEFT JOIN {owner} o ON o.id=l.{column} WHERE p.id IS NULL OR o.id IS NULL').fetchone()[0]:
                raise ValueError('Orphan relationship')
    cases = expected_cases(rows)
    (output / 'oracle.json').write_text(json.dumps({'version': VERSION, 'cases': cases}, indent=2) + '\n')
    (output / 'model.json').write_text(json.dumps(rows, separators=(',', ':')) + '\n')
    if sha256(template) != template_identity:
        raise ValueError('Template changed during generation')
    manifest = {'version': VERSION, 'templateSha256': template_identity, 'counts': actual,
                'publicPosts': 11000, 'responseCases': len(cases), 'schemaSha256': sha256(output / 'schema.sql'),
                'databaseSha256': sha256(database), 'modelSha256': sha256(output / 'model.json'),
                'oracleSha256': sha256(output / 'oracle.json'), 'mediaScope': 'Metadata only; asset delivery unqualified'}
    (output / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    return manifest


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--template', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    arguments = parser.parse_args()
    print(json.dumps(generate(arguments.template, arguments.output), indent=2))
