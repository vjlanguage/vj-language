"""Acquire ordinary-product post rollback behavior under injected SQL faults."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from threading import Barrier
from datetime import datetime, timezone
from contextlib import closing
import json
import os
from pathlib import Path
import signal
import socket
import sqlite3
import subprocess
import time

from check_vjblog_d14k_products import REPO, build_artifact, digest, fetch, retire, validate_headers


def state(database, identifier):
    with closing(sqlite3.connect(database.resolve().as_uri()+'?mode=ro', uri=True)) as db:
        db.row_factory = sqlite3.Row
        return {'post': [dict(row) for row in db.execute('SELECT * FROM posts WHERE id=?', [identifier])],
                'categories': [dict(row) for row in db.execute('SELECT * FROM post_categories WHERE post_id=? ORDER BY category_id', [identifier])],
                'tags': [dict(row) for row in db.execute('SELECT * FROM post_tags WHERE post_id=? ORDER BY tag_id', [identifier])],
                'revisions': [dict(row) for row in db.execute('SELECT * FROM post_revisions WHERE post_id=? ORDER BY id', [identifier])]}


def lifecycle(port, root, database, token, record):
    identifier = 14501
    path = '/api/v1/admin/posts'
    created_at = None
    phases = [('draft', '', 'Created'), ('draft', '', 'Edited'),
              ('scheduled', '9999-01-01 00:00:00', 'Future'),
              ('scheduled', '2024-01-01 00:00:00', 'Due'),
              ('published', '2024-01-01 00:00:00', 'Published'),
              ('archived', '', 'Archived')]
    record['lifecycleSteps'] = []
    for index, (status, published, title) in enumerate(phases):
        form = {'title': title, 'slug': 'lifecycle-post', 'excerpt': 'Lifecycle excerpt',
                'body_source': 'Lifecycle body.', 'status': status, 'published_at': published,
                'cover_media_id': '1', 'category_ids': ['1','2'], 'tag_ids': ['3','4'],
                'seo_title': 'Lifecycle SEO', 'seo_description': 'Lifecycle description'}
        started = time.time()
        step = {'phase': title, 'passed': False}
        record['lifecycleSteps'].append(step)
        try:
            response = fetch(port, path if index == 0 else path+'/14501', root/f'life-{index}-write',
                             'POST' if index == 0 else 'PATCH', form, token)
            step['status'] = response['status']
        finally:
            snapshot = state(database, identifier)
            step['state'] = snapshot
        validate_headers(response)
        assert response['status'] == (201 if index == 0 else 200)
        assert response['body'] == {'post': {'id':'14501','slug':'lifecycle-post','status':status}}
        assert len(snapshot['post']) == 1
        row = snapshot['post'][0]
        for key, expected in {**{key:form[key] for key in ['title','slug','excerpt','body_source','status','seo_title','seo_description']},
                              'body_html':'<p>Lifecycle body.</p>', 'cover_media_id':1, 'author_id':1,
                              'published_at':published or None}.items():
            assert row[key] == expected, f'Persisted field mismatch: {key}'
        if index == 0:
            created_at = row['created_at']
            timestamp = datetime.strptime(created_at, '%Y-%m-%d %H:%M:%S').replace(tzinfo=timezone.utc).timestamp()
            assert started-1 <= timestamp <= time.time()+1, 'Creation timestamp outside POST interval'
        else:
            assert row['created_at'] == created_at, 'PATCH changed creation timestamp'
        timestamp = datetime.strptime(row['updated_at'], '%Y-%m-%d %H:%M:%S').replace(tzinfo=timezone.utc).timestamp()
        assert started-1 <= timestamp <= time.time()+1, 'Update timestamp outside write interval'
        assert snapshot['categories'] == [{'post_id':identifier,'category_id':n} for n in [1,2]]
        assert snapshot['tags'] == [{'post_id':identifier,'tag_id':n} for n in [3,4]]
        assert len(snapshot['revisions']) == index+1
        revision = snapshot['revisions'][-1]
        for key in ['title','slug','excerpt','body_source','status','seo_title','seo_description','published_at']:
            assert revision[key] == form[key], f'Revision field mismatch: {key}'
        assert revision['body_html']=='<p>Lifecycle body.</p>' and revision['cover_media_id']==1
        assert revision['editor_display_name']=='User 001'
        assert revision['category_ids_csv']=='1,2' and revision['tag_ids_csv']=='3,4'
        assert revision['editor_user_id']==1 and revision['editor_username']=='admin'
        public = fetch(port, '/api/posts/lifecycle-post', root/f'life-{index}-public')
        validate_headers(public)
        if status in ['published','scheduled'] and published != '9999-01-01 00:00:00':
            assert public['status']==200
            expected = {'id':'14501','title':title,'slug':'lifecycle-post','excerpt':'Lifecycle excerpt',
                'published_at':published,'author_username':'admin','author_display_name':'User 001',
                'cover_media_id':'1','cover_storage_path':'media/uploads/cover-0001.png',
                'cover_alt_text':'Cover 0001','cover_mime_type':'image/png','updated_at':row['updated_at'],
                'body_html':'<p>Lifecycle body.</p>','created_at':row['created_at'],
                'cover_original_name':'cover-0001.png','cover_size_bytes':'68',
                'categories':[{'id':str(n),'name':f'Category {n:03d}','slug':f'category-{n:03d}',
                               'description':f'Category description {n:03d}'} for n in [1,2]],
                'tags':[{'id':str(n),'name':f'Tag {n:03d}','slug':f'tag-{n:03d}','description':''} for n in [3,4]]}
            assert public['body']=={'post':expected}
        else:
            assert public['status']==404 and public['body']=={'error':'not_found','message':'Post not found.'}
        step['passed'] = True
    try:
        deleted = fetch(port, path+'/14501', root/'life-delete', 'DELETE', token=token)
    finally:
        final = state(database, identifier)
        record['lifecycleFinalState'] = final
    validate_headers(deleted)
    assert deleted['status']==200 and deleted['body']=={'ok':True,'id':'14501'}
    assert final['post']==[] and final['categories']==[] and final['tags']==[]
    assert len(final['revisions'])==6  # Current contract retains audit revisions after deletion.
    public = fetch(port,'/api/posts/lifecycle-post',root/'life-deleted-public')
    validate_headers(public)
    assert public['status']==404 and public['body']=={'error':'not_found','message':'Post not found.'}
    record['lifecyclePassed'] = True


def busy_case(port, root, database, token, record, operation):
    action = operation.removeprefix('busy-')
    identifier = 14501 if action == 'create' else 1
    record['before'] = state(database, identifier)
    with closing(sqlite3.connect(database)) as locker:
        locker.execute('BEGIN IMMEDIATE')
        try:
            form = {'title':'Busy probe','slug':'busy-probe','excerpt':'Busy excerpt',
                    'body_source':'Busy body.', 'status':'draft','category_ids':['1','2'],'tag_ids':['3','4']}
            path = '/api/v1/admin/posts' + ('' if action == 'create' else '/1')
            started = time.monotonic()
            try:
                response = fetch(port, path, root/'busy-response',
                    {'create':'POST','update':'PATCH','delete':'DELETE'}[action],
                    form if action != 'delete' else None, token, json_required=False)
                record['faultStatus'] = response['status']; record['faultBody'] = response['body']
                try:
                    validate_headers(response)
                    record['apiHeadersValid'] = True
                except AssertionError as header_error:
                    record['apiHeadersValid'] = False
                    record['headerError'] = repr(header_error)
            finally:
                record['after'] = state(database, identifier)
                record['atomicStatePreserved'] = record['before']==record['after']
                record['diagnosticElapsedSeconds'] = time.monotonic()-started
        finally:
            locker.rollback()
    expected = {'error':'internal_error','message':f'The post could not be {dict(create="created",update="updated",delete="deleted")[action]}.'}
    record['errorMatchesContract'] = response['status']==500 and response['body']==expected
    assert record['atomicStatePreserved'], 'Busy mutation left partial state'
    assert record['diagnosticElapsedSeconds']<10, 'Busy request exceeded correctness deadline'
    recovery = fetch(port, '/health', root/'busy-recovery')
    validate_headers(recovery)
    record['serviceHealthyAfterFault'] = recovery['status']==200
    record['busyPassed'] = record['errorMatchesContract'] and record.get('apiHeadersValid',False) and record['serviceHealthyAfterFault']


def concurrent_case(port, root, database, token, record):
    record['concurrentRounds'] = []
    for number in range(10):
        barrier = Barrier(2)
        forms = [{'title':f'Writer {writer}/{number}','slug':'post-00001', 'excerpt':f'Writer {writer}',
                  'body_source':f'Writer {writer} body.', 'status':'published', 'published_at':'2024-01-01 00:00:00',
                  'category_ids':[str(10+writer)], 'tag_ids':[str(20+writer)]} for writer in [0,1]]
        def write(writer):
            barrier.wait(timeout=5)
            return fetch(port, '/api/v1/admin/posts/1', root/f'concurrent-{number}-{writer}', 'PATCH', forms[writer], token)
        step={'round':number,'statuses':[],'passed':False,'requestErrors':[]}
        record['concurrentRounds'].append(step)
        responses=[]
        try:
            with ThreadPoolExecutor(max_workers=2) as executor:
                futures=[executor.submit(write,writer) for writer in [0,1]]
                for future in futures:
                    try:
                        responses.append(future.result())
                    except Exception as request_error:
                        responses.append(None)
                        step['requestErrors'].append(repr(request_error))
        finally:
            snapshot=state(database,1)
            step['state']=snapshot
        assert all(response is not None for response in responses), 'Concurrent request response failed; round state retained'
        step['statuses']=[response['status'] for response in responses]
        successful=[]
        for writer,response in enumerate(responses):
            validate_headers(response)
            if response['status']==200:
                assert response['body']=={'post':{'id':'1','slug':'post-00001','status':'published'}}
                successful.append(writer)
            else:
                assert response['status']==500 and response['body']=={'error':'internal_error','message':'The post could not be updated.'}
        assert successful, 'No concurrent writer committed'
        row=snapshot['post'][0]
        winner=next((writer for writer in successful if row['title']==forms[writer]['title']),None)
        assert winner is not None, 'Final state did not match any successful writer'
        assert row['excerpt']==forms[winner]['excerpt'] and row['body_source']==forms[winner]['body_source']
        assert row['body_html']==f'<p>Writer {winner} body.</p>'
        assert row['status']=='published' and row['slug']=='post-00001' and row['published_at']=='2024-01-01 00:00:00'
        assert row['cover_media_id']==0 and row['seo_title']=='' and row['seo_description']==''
        assert snapshot['categories']==[{'post_id':1,'category_id':10+winner}]
        assert snapshot['tags']==[{'post_id':1,'tag_id':20+winner}]
        step['passed']=True
    record['after']=state(database,1)
    record['concurrencyPassed']=True


def acquire(lane, operation, command, args):
    root = args.evidence / f'{lane}-{operation}'
    for directory in ['data', 'content', 'media/uploads', 'media/derived']:
        (root / directory).mkdir(parents=True, exist_ok=False)
    database = root / 'data/vjblog.db'
    with closing(sqlite3.connect((args.dataset/'data/vjblog.db').as_uri()+'?mode=ro', uri=True)) as source:
        with closing(sqlite3.connect(database)) as destination:
            source.backup(destination)
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
    env = {key: value for key, value in os.environ.items() if not key.startswith(('VJ', 'BENCHMARK', 'DYLD', 'LD_LIBRARY_PATH', 'LIBRARY_PATH', 'NODE_'))}
    env.update(PATH='/usr/bin:/bin:/usr/sbin:/sbin', VJBLOG_ROOT=str(root), VJBLOG_PORT=str(port), VJBLOG_RATE_LIMIT_ENABLED='0', VJBLOG_RATE_LIMIT_MAX_REQUESTS='0', VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS='0')
    if lane == 'node-workers':
        env.update(VJBLOG_NODE_DB_MODE='workers', VJBLOG_DB_WORKERS='2')
    record = {'lane': lane, 'operation': operation, 'command': command,
              'environment': {key: value for key, value in env.items() if key.startswith('VJBLOG_')}, 'passed': False}
    record['workingDirectory'] = str(getattr(args, 'working_directory', args.evidence))
    process = None
    try:
        with (root/'stdout.log').open('wb') as stdout, (root/'stderr.log').open('wb') as stderr:
            process = subprocess.Popen(command, cwd=getattr(args, 'working_directory', args.evidence), env=env, stdout=stdout, stderr=stderr, start_new_session=True)
            record['pid'] = process.pid
            deadline = time.monotonic()+30
            while True:
                if process.poll() is not None:
                    raise RuntimeError('Exited before readiness')
                try:
                    ready = fetch(port, '/health', root/'ready'); break
                except (OSError, TimeoutError):
                    if time.monotonic() >= deadline:
                        raise
                    time.sleep(0.05)
            assert ready['status'] == 200
            validate_headers(ready)
            login = fetch(port, '/api/auth/login', root/'login', 'POST', {'username':'admin','password':'admin'})
            assert login['status'] == 200, 'Fixture login failed'
            validate_headers(login)
            token = login['body']['access_token']
            assert isinstance(token, str) and token
            if operation.startswith('busy-') or operation == 'concurrent':
                if operation == 'concurrent':
                    concurrent_case(port, root, database, token, record)
                else:
                    busy_case(port, root, database, token, record, operation)
                process.send_signal(signal.SIGTERM)
                record['exitCode'] = process.wait(timeout=20)
                record['passed'] = record['exitCode']==0 and (record.get('concurrencyPassed',False) or record.get('busyPassed',False))
            elif operation == 'lifecycle':
                lifecycle(port, root, database, token, record)
                process.send_signal(signal.SIGTERM)
                record['exitCode'] = process.wait(timeout=20)
                record['passed'] = record['lifecyclePassed'] and record['exitCode']==0
            else:
                identifier = 14501 if operation == 'create' else 1
                before = state(database, identifier)
                record['before'] = before
                trigger = "CREATE TRIGGER injected_failure BEFORE INSERT ON post_tags BEGIN SELECT RAISE(ABORT,'injected association failure'); END" if operation != 'delete' else "CREATE TRIGGER injected_failure BEFORE DELETE ON posts WHEN OLD.id=1 BEGIN SELECT RAISE(ABORT,'injected post deletion failure'); END"
                with closing(sqlite3.connect(database)) as db:
                    db.execute(trigger); db.commit()
                form = {'title':'Atomicity probe','slug':'atomicity-probe','excerpt':'Explicit excerpt',
                        'body_source':'Atomic body.', 'status':'draft','category_ids':['1','2'], 'tag_ids':['3','4']}
                method = {'create':'POST','update':'PATCH','delete':'DELETE'}[operation]
                path = '/api/v1/admin/posts' + ('' if operation == 'create' else '/1')
                response = None
                try:
                    response = fetch(port, path, root/'fault', method, form if operation != 'delete' else None, token)
                except Exception as response_error:
                    record['responseError'] = repr(response_error)
                finally:
                    after = state(database, identifier)
                    record['after'] = after
                    record['atomicStatePreserved'] = before == after
                if response is None:
                    raise RuntimeError('Fault response invalid; state evidence retained separately')
                validate_headers(response)
                record['faultStatus'] = response['status']; record['faultBody'] = response['body']
                record['expectedErrorBody'] = {'error':'internal_error', 'message':{'create':'The post could not be created.','update':'The post could not be updated.','delete':'The post could not be deleted.'}[operation]}
                record['errorMatchesContract'] = response['status']==500 and response['body']==record['expectedErrorBody']
                health = fetch(port, '/health', root/'afterHealth')
                validate_headers(health)
                record['serviceHealthyAfterFault'] = health['status']==200
                process.send_signal(signal.SIGTERM)
                record['exitCode'] = process.wait(timeout=20)
                record['passed'] = record['atomicStatePreserved'] and record['errorMatchesContract'] and record['serviceHealthyAfterFault'] and record['exitCode']==0
            if record['exitCode'] == 0:
                verified_id = 14501 if operation in ['create', 'lifecycle', 'busy-create'] else 1
                record['postShutdownState'] = state(database, verified_id)
                expected = record['lifecycleFinalState'] if operation == 'lifecycle' else record['after']
                record['persistentStateMatches'] = record['postShutdownState'] == expected
                record['passed'] = record['passed'] and record['persistentStateMatches']
    except Exception as error:
        record['passed'] = False
        record['error'] = repr(error)
    finally:
        try:
            if process is not None:
                retire(process, record)
        finally:
            (root/'result.json').write_text(json.dumps(record, indent=2)+'\n')
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['vj','node','app','dataset','evidence']:
        parser.add_argument('--'+name, type=Path, required=True)
    parser.add_argument('--working-directory', type=Path)
    parser.add_argument('--cases', nargs='+', choices=['create','update','delete','lifecycle','busy-create','busy-update','busy-delete','concurrent'],
                        default=['create','update','delete','lifecycle','busy-create','busy-update','busy-delete','concurrent'])
    args = parser.parse_args()
    for name in ['vj','node','app','dataset','evidence']:
        setattr(args,name,getattr(args,name).resolve())
    args.working_directory = (args.working_directory or args.evidence).resolve()
    if args.working_directory != args.evidence and not args.working_directory.is_dir():
        parser.error('Working directory must exist')
    manifest = json.loads((args.dataset/'manifest.json').read_text())
    assert manifest['version'] == 'D14K/v1'
    for name, key in [('data/vjblog.db','databaseSha256'),('schema.sql','schemaSha256'),
                      ('model.json','modelSha256'),('oracle.json','oracleSha256')]:
        assert digest(args.dataset/name)==manifest[key], 'Dataset manifest identity mismatch'
    args.evidence.mkdir(parents=True,exist_ok=False)
    paths={args.vj,args.node,args.app,Path(__file__).resolve(),REPO/'scripts/benchmarks/check_vjblog_d14k_products.py'}
    for owner in [REPO/'vjblog',REPO/'stdlib/express',REPO/'benchmarks/http',REPO/'website/node_modules',args.vj.parent.parent,args.dataset]:
        paths.update(path for path in owner.rglob('*') if path.is_file())
    paths.add(REPO/'vj.json')
    identities={str(path):digest(path) for path in sorted(paths)}
    snapshot=args.evidence/'sourceSnapshot'
    for path in sorted(paths):
        if path.is_relative_to(REPO) and path.suffix in {'.py','.vj','.mjs','.cjs'} and not path.is_relative_to(REPO/'website/node_modules'):
            target=snapshot/path.relative_to(REPO)
            target.parent.mkdir(parents=True,exist_ok=True)
            target.write_bytes(path.read_bytes())
    artifact=args.evidence/'app.vjp'
    build_artifact([str(args.vj),'build',str(args.app),'--emit','program','-o',str(artifact)],args.evidence,args.working_directory)
    identities[str(artifact)]=digest(artifact)
    (args.evidence/'execution-input-identities.json').write_text(json.dumps(identities,indent=2)+'\n')
    lanes={'vj-source':[str(args.vj),'run',str(args.app)],'vj-artifact':[str(args.vj),'run',str(artifact)],
           'node-sync':[str(args.node),str(REPO/'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')],
           'node-workers':[str(args.node),str(REPO/'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')]}
    records=[]
    for lane,command in lanes.items():
        for operation in args.cases:
            records.append(acquire(lane,operation,command,args))
            (args.evidence/'results.json').write_text(json.dumps({'scope':'Post/taxonomy atomic rollback product diagnostic; not timing','records':records},indent=2)+'\n')
    unchanged=identities=={path:digest(Path(path)) for path in identities}
    summary={'cases':len(records),'passedCases':sum(record['passed'] for record in records),'inputsUnchanged':unchanged,
             'atomicCases':{lane:{'observed':sum('atomicStatePreserved' in r for r in records if r['lane']==lane), 'preserved':sum(r.get('atomicStatePreserved',False) for r in records if r['lane']==lane)} for lane in lanes}}
    (args.evidence/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps(summary))
    if not unchanged or not all(record['passed'] for record in records):
        raise SystemExit(1)


if __name__=='__main__':
    main()
