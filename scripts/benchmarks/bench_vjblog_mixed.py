"""Acquire equivalent D14K post lifecycle and independent public-read cohorts."""
import argparse
from contextlib import closing
import hashlib
import json
import math
import os
from pathlib import Path
import signal
import socket
import sqlite3
import subprocess
import sys
import time

from bench_vjblog_d14k import cpu_delta, observe, write
from check_vjblog_d14k_products import REPO, REQUIRED_HEADERS, digest, fetch, retire, validate_headers

MIXED_WORKLOAD_VERSION = 'D14K-post-lifecycle/v1'
MIXED_READ_PATHS = {'/api/posts/post-00001', '/api/posts/post-00007', '/api/posts/post-12501',
                    '/api/pages/page-001', '/api/pages/page-199',
                    '/api/search?q=Alpha&page=100000', '/api/search?q=NoSuchTerm'}


def business_state(database):
    with closing(sqlite3.connect(database.resolve().as_uri() + '?mode=ro', uri=True)) as db:
        names = [row[0] for row in db.execute("SELECT name FROM sqlite_master WHERE type='table' ORDER BY name")]
        result = {}
        for name in names:
            if name in ('post_revisions', 'sqlite_sequence'):
                continue
            quoted = '"' + name.replace('"', '""') + '"'
            rows = list(db.execute('SELECT * FROM ' + quoted + ' ORDER BY rowid'))
            result[name] = hashlib.sha256(json.dumps(rows, ensure_ascii=True).encode()).hexdigest()
        return result


def validate_persistence(database, lifecycles, baseline, revision_seed, expected_cycles):
    assert len(lifecycles) == expected_cycles, 'Unexpected lifecycle count'
    assert len({(life['worker'], life['cycle']) for life in lifecycles}) == expected_cycles, 'Duplicate lifecycle owner'
    assert len({life['slug'] for life in lifecycles}) == expected_cycles, 'Duplicate lifecycle slug'
    for life in lifecycles:
        assert life['slug'] == f'mixed-lifecycle-{life["worker"]}-{life["cycle"]}', 'Incorrect owned slug'
    assert business_state(database) == baseline, 'Seeded business state changed or lifecycle rows remain'
    with closing(sqlite3.connect(database.resolve().as_uri() + '?mode=ro', uri=True)) as db:
        db.row_factory = sqlite3.Row
        all_rows = [dict(row) for row in db.execute('SELECT * FROM post_revisions ORDER BY id')]
        assert all_rows[:len(revision_seed)] == revision_seed, 'Existing audit revisions changed'
        new_rows = all_rows[len(revision_seed):]
        assert len(new_rows) == 6 * len(lifecycles), 'Missing or unexpected audit revisions'
        assert {row['slug'] for row in new_rows} == {life['slug'] for life in lifecycles}, 'Unassigned audit revisions'
        for life in lifecycles:
            rows = [row for row in new_rows if row['slug'] == life['slug']]
            assert len(rows) == 6 and life['completed']
            for row, (status, published, title) in zip(rows, [
                    ('draft', '', 'Created'), ('draft', '', 'Edited'),
                    ('scheduled', '9999-01-01 00:00:00', 'Future'),
                    ('scheduled', '2024-01-01 00:00:00', 'Due'),
                    ('published', '2024-01-01 00:00:00', 'Published'), ('archived', '', 'Archived')]):
                for key, expected in {'post_id': int(life['id']), 'title': title, 'status': status,
                        'published_at': published, 'excerpt': 'Lifecycle excerpt', 'body_source': 'Lifecycle body.',
                        'body_html': '<p>Lifecycle body.</p>', 'cover_media_id': 1,
                        'seo_title': 'Lifecycle SEO', 'seo_description': 'Lifecycle description',
                        'category_ids_csv': '1,2', 'tag_ids_csv': '3,4', 'editor_user_id': 1,
                        'editor_username': 'admin', 'editor_display_name': 'User 001'}.items():
                    assert row[key] == expected, f'Revision mismatch: {life["slug"]}/{key}'
        return {'passed': True, 'checkedLifecycles': len(lifecycles), 'newRevisions': len(new_rows)}


def acquire(root, command, args, cases, environment, workers=False):
    root.mkdir()
    record = {'passed': False, 'command': command, 'workingDirectory': str(args.working_directory)}
    server = client = None
    streams = []
    try:
        for name in ('data', 'content', 'media/uploads', 'media/derived'):
            (root / name).mkdir(parents=True)
        database = root / 'data/vjblog.db'
        with closing(sqlite3.connect((args.dataset / 'data/vjblog.db').as_uri() + '?mode=ro', uri=True)) as seed:
            with closing(sqlite3.connect(database)) as target:
                seed.backup(target)
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0))
            port = sock.getsockname()[1]
        env = dict(environment, VJBLOG_ROOT=str(root), VJBLOG_PORT=str(port), VJBLOG_RATE_LIMIT_ENABLED='0', VJBLOG_RATE_LIMIT_MAX_REQUESTS='0', VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS='0')
        if workers:
            env.update(VJBLOG_NODE_DB_MODE='workers', VJBLOG_DB_WORKERS='2')
        record['environment'] = env

        def launch(argv, name, child_env):
            out = (root / (name + '.stdout.log')).open('w')
            err = (root / (name + '.stderr.log')).open('w')
            streams.extend((out, err))
            return subprocess.Popen(argv, cwd=args.working_directory, env=child_env,
                                    stdout=out, stderr=err, start_new_session=True)

        started = time.monotonic_ns()
        server = launch(command, 'server', env)
        deadline = time.monotonic() + 30
        while True:
            assert server.poll() is None, 'Server exited before readiness'
            try:
                ready = fetch(port, '/health', root / 'readiness')
                assert ready['status'] == 200 and ready['body']['database']['published_post_count'] == 11000
                validate_headers(ready)
                completed = time.monotonic_ns()
                record['startupTiming'] = {'launchStartedMonotonicNanoseconds': str(started),
                    'firstHealthCaptureCompletedMonotonicNanoseconds': str(completed),
                    'scope': 'launch to first validated health capture; includes evidence I/O, not separate listen readiness'}
                record['readyAndFirstValidResponseMs'] = (completed - started) / 1e6
                break
            except (OSError, TimeoutError):
                if time.monotonic() >= deadline:
                    raise
                time.sleep(.005)
        login_started = time.monotonic_ns()
        login = fetch(port, '/api/auth/login', root / 'login', 'POST', {'username': 'admin', 'password': 'admin'})
        validate_headers(login)
        assert login['status'] == 200
        token = login['body']['access_token']
        record['authenticationMs'] = (time.monotonic_ns() - login_started) / 1e6
        baseline = business_state(database)
        with closing(sqlite3.connect(database.resolve().as_uri() + '?mode=ro', uri=True)) as db:
            db.row_factory = sqlite3.Row
            revision_seed = [dict(row) for row in db.execute('SELECT * FROM post_revisions ORDER BY id')]
        write(root / 'business-before.json', baseline)
        write(root / 'revisions-before.json', revision_seed)
        config = dict(port=port, token=token, writers=args.writers, cycles=args.cycles,
                      readers=args.readers, readRepetitions=args.read_repetitions, cases=cases,
                      requiredHeaders=REQUIRED_HEADERS, output=str(root / 'client'))
        write(root / 'client-config.json', config)
        before = observe(args.observer, server.pid, environment)
        write(root / 'resources-before.json', before)
        client = launch([str(args.node), str(REPO / 'scripts/benchmarks/d14k_mixed_client.mjs'),
                         str(root / 'client-config.json')], 'client', environment)
        assert client.wait(timeout=300) == 0, 'Mixed client failed'
        after = observe(args.observer, server.pid, environment)
        write(root / 'resources-after.json', after)
        result = json.loads((root / 'client/result.json').read_text())
        requests = [json.loads(line) for line in (root / 'client/requests.jsonl').read_text().splitlines()]
        lifecycles = json.loads((root / 'client/lifecycles.json').read_text())
        expected_cycles = args.writers * args.cycles
        count = expected_cycles * 14 + args.readers * args.read_repetitions * len(cases)
        assert result['passed'] and result['completedLifecycles'] == expected_cycles
        assert {(life['worker'], life['cycle']) for life in lifecycles} == {
            (worker, cycle) for worker in range(args.writers) for cycle in range(args.cycles)}
        assert len(requests) == count and result['validatedResponses'] == count
        assert {r['sequence'] for r in requests} == set(range(count)) and all(r['validated'] for r in requests)
        for request in requests:
            assert request['latencyNanoseconds'] == int(request['completedMonotonicNanoseconds']) - int(request['dispatchMonotonicNanoseconds'])
            assert request['latencyNanoseconds'] >= 0
        elapsed = result['phaseElapsedNanoseconds'] / 1e9
        assert result['phaseElapsedNanoseconds'] == int(result['phaseEndedMonotonicNanoseconds']) - int(result['phaseStartedMonotonicNanoseconds'])
        assert all(int(result['phaseStartedMonotonicNanoseconds']) <= int(r['dispatchMonotonicNanoseconds'])
                   <= int(r['completedMonotonicNanoseconds']) <= int(result['phaseEndedMonotonicNanoseconds']) for r in requests)
        assert elapsed > 0
        metrics = {'validatedResponses': count, 'completedLifecycles': expected_cycles,
            'throughputPerSecond': count / elapsed, 'lifecyclesPerSecond': expected_cycles / elapsed,
            'cpuNanosecondsPerResponse': cpu_delta(before, after) / count,
            'cpuNanosecondsPerLifecycle': cpu_delta(before, after) / expected_cycles,
            'peakResidentSetBytes': int(after['peakResidentSetBytes']),
            'cpuScope': 'server observer bracket includes client startup/teardown; all mixed work',
            'elapsedScope': 'client phase includes attempt/outcome evidence I/O; excludes final archive serialization',
            'latencyScope': 'dispatch to response completion; excludes validation/outcome capture'}
        for kind in ('all', 'write', 'lifecycle-read', 'background-read'):
            durations = sorted(r['latencyNanoseconds'] / 1e6 for r in requests if kind == 'all' or r['kind'] == kind)
            if durations:
                metrics[kind + 'P95Milliseconds'] = durations[math.ceil(len(durations) * .95) - 1]
        record['metrics'] = metrics
        record['persistenceBeforeShutdown'] = validate_persistence(database, lifecycles, baseline, revision_seed, expected_cycles)
        server.send_signal(signal.SIGTERM)
        assert server.wait(timeout=20) == 0, 'Graceful shutdown failed'
        record['persistenceAfterShutdown'] = validate_persistence(database, lifecycles, baseline, revision_seed, expected_cycles)
        record['passed'] = True
    except BaseException as error:
        record['error'] = repr(error)
        if isinstance(error, (KeyboardInterrupt, SystemExit)):
            raise
    finally:
        previous_mask = signal.pthread_sigmask(signal.SIG_BLOCK, {signal.SIGINT})
        try:
            for name, process in (('client', client), ('server', server)):
                if process is None:
                    continue
                status = {'name': name, 'pid': process.pid, 'passed': True}
                try:
                    if name == 'server' and process.poll() is None:
                        status['gracefulShutdownRequestedDuringCleanup'] = True
                        process.send_signal(signal.SIGTERM)
                        try:
                            process.wait(timeout=20)
                        except subprocess.TimeoutExpired:
                            status['gracefulShutdownTimedOut'] = True
                    retire(process, status)
                except BaseException as error:
                    status.update(passed=False, error=repr(error))
                record.setdefault('retirement', []).append(status)
                if not status['passed'] or not status.get('processGroupExited') or status.get('forcedCleanup') or status.get('finalExitCode') != 0:
                    record['passed'] = False
            for stream in streams:
                try:
                    stream.close()
                except BaseException as error:
                    record.update(passed=False, streamCloseError=repr(error))
        finally:
            try:
                if signal.SIGINT in signal.sigpending():
                    record.update(passed=False, interruptedDuringCleanup=True)
                write(root / 'result.json', record)
            finally:
                signal.pthread_sigmask(signal.SIG_SETMASK, previous_mask)
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('vj', 'node', 'app', 'workspace', 'dataset', 'observer', 'working-directory', 'evidence'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--artifact', type=Path)
    for name, default in (('rounds', 10), ('writers', 4), ('readers', 12), ('cycles', 100), ('read-repetitions', 100)):
        parser.add_argument('--' + name, type=int, default=default)
    args = parser.parse_args()
    for name, value in vars(args).items():
        if isinstance(value, Path):
            setattr(args, name, value.resolve())
    assert sys.platform == 'darwin' and args.working_directory.is_dir()
    assert args.rounds > 0 and args.writers > 0 and args.cycles > 0 and args.read_repetitions > 0 and args.readers >= 0
    assert args.app.is_relative_to(args.workspace) and args.app.is_file()
    manifest = json.loads((args.dataset / 'manifest.json').read_text())
    assert manifest['version'] == 'D14K/v1'
    for name, key in (('data/vjblog.db', 'databaseSha256'), ('oracle.json', 'oracleSha256'),
                      ('model.json', 'modelSha256'), ('schema.sql', 'schemaSha256')):
        assert digest(args.dataset / name) == manifest[key]
    cases = [case for case in json.loads((args.dataset / 'oracle.json').read_text())['cases'] if case['path'] in MIXED_READ_PATHS]
    assert len(cases) == len(MIXED_READ_PATHS)
    args.evidence.mkdir(parents=True, exist_ok=False)
    paths = {args.vj, args.node, args.observer, Path(__file__).resolve(),
             REPO / 'scripts/benchmarks/d14k_mixed_client.mjs',
             REPO / 'scripts/benchmarks/bench_vjblog_d14k.py',
             REPO / 'scripts/benchmarks/replay_vjblog_mixed_benchmark.py',
             REPO / 'scripts/benchmarks/check_vjblog_d14k_products.py'}
    if args.artifact:
        paths.add(args.artifact)
    # Source-lane startup legitimately publishes `.vjbuild` and artifact
    # generations. Exclude generated products from input identity accounting;
    # the pinned source, workload, binary, and benchmark scripts remain hashed.
    volatile_roots = [args.evidence, args.workspace / '.codegraph', args.workspace / '.git',
                      args.workspace / 'zig-out', args.workspace / '.zig-cache',
                      args.workspace / '.cache', args.workspace / 'vjblog' / '.vjbuild']
    for owner in (args.workspace, args.vj.parent.parent, args.dataset, REPO / 'benchmarks/http', REPO / 'website/node_modules'):
        paths.update(p for p in owner.rglob('*')
                     if p.is_file() and p.suffix not in ('.vjp', '.pyc') and '__pycache__' not in p.parts
                     and not p.name.endswith('.vjp.manifest')
                     and not any(p.is_relative_to(root) for root in volatile_roots))
    identities = {str(p): digest(p) for p in sorted(paths)}
    write(args.evidence / 'input-identities.json', identities)
    write(args.evidence / 'configuration.json', {'workloadVersion': MIXED_WORKLOAD_VERSION,
          **{k: str(v) if isinstance(v, Path) else v for k, v in vars(args).items()}})
    environment = {k: v for k, v in os.environ.items() if k in ('HOME', 'USER', 'LOGNAME', 'TMPDIR')}
    environment['PATH'] = '/usr/bin:/bin:/usr/sbin:/sbin'
    info = json.loads(subprocess.check_output([str(args.vj), 'build-info'], env=environment, text=True))
    assert info['executionSolution'] == 'component-runtime' and info['startupPolicy'] == 'component'
    assert info['buildConfiguration']['optimization'] == 'ReleaseFast' and info['buildConfiguration']['sanitizer'] == 'none'
    write(args.evidence / 'build-info.json', info)
    controls = [('vj-source', [str(args.vj), 'run', str(args.app)])]
    if args.artifact:
        controls.append(('vj-artifact', [str(args.vj), 'run', str(args.artifact)]))
    controls.extend((name, [str(args.node), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')])
                    for name in ('node-sync', 'node-workers'))
    records = []
    for index in range(args.rounds):
        for name, command in controls if index % 2 == 0 else reversed(controls):
            record = acquire(args.evidence / f'r{index:02d}-{name}', command, args, cases, environment, name == 'node-workers')
            record.update(round=index, variant=name)
            records.append(record)
            write(args.evidence / 'results.json', records)
            print(index, name, record['passed'], flush=True)
            if not record['passed']:
                raise SystemExit(1)
    current_identities = {p: digest(Path(p)) for p in identities if Path(p).is_file()}
    unchanged = len(current_identities) == len(identities) and identities == current_identities
    write(args.evidence / 'final-result.json', {'passed': unchanged, 'inputsUnchanged': unchanged,
          'scope': 'D14K post lifecycle mix; full production acceptance incomplete'})
    assert unchanged


if __name__ == '__main__':
    main()
