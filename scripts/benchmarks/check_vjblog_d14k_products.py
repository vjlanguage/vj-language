"""Qualify D14K public reads on ordinary source/artifact product paths."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing
import hashlib
import json
import os
from pathlib import Path
import signal
import socket
import sqlite3
import subprocess
import time
import urllib.error
import urllib.request

REPO = Path(__file__).resolve().parents[2]
REQUIRED_HEADERS = {'content-type': 'application/json; charset=utf-8',
                    'cache-control': 'no-store, max-age=0, must-revalidate',
                    'x-content-type-options': 'nosniff', 'x-frame-options': 'SAMEORIGIN',
                    'referrer-policy': 'strict-origin-when-cross-origin',
                    'permissions-policy': 'camera=(), microphone=(), geolocation=()'}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def alive(pid):
    try:
        os.killpg(pid, 0)
        return True
    except ProcessLookupError:
        return False


def fetch(port, path, output, method="GET", body=None, token=None, json_required=True):
    headers = {}
    if body is not None:
        headers['content-type'] = 'application/json'
    if token:
        headers['authorization'] = 'Bearer ' + token
    request = urllib.request.Request(f'http://127.0.0.1:{port}{path}',
        data=json.dumps(body).encode() if body is not None else None, method=method, headers=headers)
    try:
        response = urllib.request.urlopen(request, timeout=20)
    except urllib.error.HTTPError as error:
        response = error
    with response:
        raw = response.read()
        metadata = {'path': path, 'status': response.status, 'headers': dict(response.headers.items()),
                    'headerPairs': list(response.headers.raw_items())}
        output.with_suffix('.bytes').write_bytes(raw)
        output.with_suffix('.metadata.json').write_text(json.dumps(metadata, indent=2) + '\n')
        try:
            metadata['body'] = json.loads(raw.decode())
        except (UnicodeDecodeError, json.JSONDecodeError):
            if json_required:
                raise
            metadata['body'] = raw.decode(errors='replace')
        return metadata


def validate_headers(record):
    pairs = [(key.lower(), value) for key, value in record['headerPairs']]
    for key, value in REQUIRED_HEADERS.items():
        assert [item for name, item in pairs if name == key] == [value], f'Header mismatch/duplicate: {key}'
    identities = [value for name, value in pairs if name == 'x-request-id']
    assert len(identities) == 1 and identities[0], 'Missing/duplicate request identity'


def validate(record, case):
    assert record['status'] == case['status'], f'Status mismatch: {record["status"]}'
    assert record['body'] == case['body'], 'Response does not match independent model'
    validate_headers(record)


def retire(process, record):
    try:
        if alive(process.pid):
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            record['forcedCleanup'] = True
            record['passed'] = False
        process.wait(timeout=10)
        deadline = time.monotonic() + 5
        while alive(process.pid) and time.monotonic() < deadline:
            time.sleep(0.05)
        record['finalExitCode'] = process.returncode
        record['processGroupExited'] = not alive(process.pid)
        if not record['processGroupExited']:
            record['passed'] = False
    except Exception as error:
        record['cleanupError'] = repr(error)
        record['passed'] = False


def build_artifact(command, evidence, working_directory=None):
    env = {key: value for key, value in os.environ.items()
           if not key.startswith(('VJ', 'BENCHMARK', 'DYLD', 'LD_LIBRARY_PATH', 'LIBRARY_PATH', 'NODE_'))}
    env['PATH'] = '/usr/bin:/bin:/usr/sbin:/sbin'
    record = {'command': command, 'workingDirectory': str(working_directory or Path.cwd()),
              'passed': False}
    process = None
    try:
        with (evidence / 'artifact-build.stdout.log').open('wb') as stdout, (evidence / 'artifact-build.stderr.log').open('wb') as stderr:
            process = subprocess.Popen(command, cwd=working_directory, env=env, stdout=stdout, stderr=stderr, start_new_session=True)
            record['pid'] = process.pid
            record['exitCode'] = process.wait(timeout=60)
            record['passed'] = record['exitCode'] == 0 and not alive(process.pid)
    except Exception as error:
        record['error'] = repr(error)
    finally:
        try:
            if process is not None:
                retire(process, record)
        finally:
            (evidence / 'artifact-build.json').write_text(json.dumps(record, indent=2) + '\n')
    if not record['passed']:
        raise RuntimeError('Artifact build failed; see retained build receipt')


def acquire(lane, command, args, cases):
    root = args.evidence / lane
    root.mkdir()
    for directory in ['data', 'content', 'media/uploads', 'media/derived', 'responses']:
        (root / directory).mkdir(parents=True)
    database = root / 'data/vjblog.db'
    with closing(sqlite3.connect(args.dataset.resolve().as_uri() + '/data/vjblog.db?mode=ro', uri=True)) as source:
        with closing(sqlite3.connect(database)) as target:
            source.backup(target)
    seed_hash = digest(database)
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
    env = {key: value for key, value in os.environ.items()
           if not key.startswith(('VJ', 'BENCHMARK', 'DYLD', 'LD_LIBRARY_PATH', 'LIBRARY_PATH', 'NODE_'))}
    env.update(PATH='/usr/bin:/bin:/usr/sbin:/sbin', VJBLOG_ROOT=str(root), VJBLOG_PORT=str(port), VJBLOG_RATE_LIMIT_ENABLED='0', VJBLOG_RATE_LIMIT_MAX_REQUESTS='0', VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS='0')
    if lane == 'node-workers':
        env.update(VJBLOG_NODE_DB_MODE='workers', VJBLOG_DB_WORKERS='2')
    record = {'lane': lane, 'command': command, 'passed': False, 'cohorts': [], 'environment': {key: value for key, value in env.items() if key.startswith('VJBLOG_')}}
    record['workingDirectory'] = str(getattr(args, 'working_directory', args.evidence))
    process = None
    try:
        with (root / 'stdout.log').open('wb') as stdout, (root / 'stderr.log').open('wb') as stderr:
            process = subprocess.Popen(command, cwd=getattr(args, 'working_directory', args.evidence), env=env, stdout=stdout, stderr=stderr, start_new_session=True)
            record['pid'] = process.pid
            deadline = time.monotonic() + 30
            while True:
                if process.poll() is not None:
                    raise RuntimeError('Product exited before readiness')
                try:
                    ready = fetch(port, '/health', root / 'readiness')
                    break
                except (OSError, TimeoutError):
                    if time.monotonic() >= deadline:
                        raise
                    time.sleep(0.05)
            assert ready['status'] == 200 and ready['body']['status'] == 'ok'
            assert ready['body']['database']['published_post_count'] == 11000
            validate_headers(ready)
            for concurrency in [1, 16, 64]:
                cohort = {'concurrency': concurrency, 'responses': []}
                def exercise(item):
                    index, case = item
                    result = {'index': index, 'path': case['path'], 'passed': False}
                    try:
                        response = fetch(port, case['path'], root / 'responses' / f'c{concurrency}-{index:04d}')
                        result['status'] = response['status']
                        validate(response, case)
                        result['passed'] = True
                    except Exception as error:
                        result['error'] = repr(error)
                    return result
                with ThreadPoolExecutor(max_workers=concurrency) as executor:
                    cohort['responses'] = list(executor.map(exercise, enumerate(cases * 3)))
                cohort['passed'] = all(item['passed'] for item in cohort['responses'])
                record['cohorts'].append(cohort)
            process.send_signal(signal.SIGTERM)
            record['exitCode'] = process.wait(timeout=20)
            assert record['exitCode'] == 0 and not alive(process.pid), 'Graceful group exit failed'
            record['databaseUnchanged'] = digest(database) == seed_hash
            assert record['databaseUnchanged'], 'Read-only workload changed persistent database bytes'
            record['passed'] = all(cohort['passed'] for cohort in record['cohorts'])
    except Exception as error:
        record['error'] = repr(error)
    finally:
        try:
            if process is not None:
                retire(process, record)
        finally:
            (root / 'result.json').write_text(json.dumps(record, indent=2) + '\n')
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ['vj', 'node', 'app', 'dataset', 'evidence']:
        parser.add_argument('--' + option, type=Path, required=True)
    parser.add_argument('--working-directory', type=Path)
    args = parser.parse_args()
    for option in ['vj', 'node', 'app', 'dataset', 'evidence']:
        setattr(args, option, getattr(args, option).resolve())
    args.working_directory = (args.working_directory or args.evidence).resolve()
    if args.working_directory != args.evidence and not args.working_directory.is_dir():
        parser.error('Working directory must exist')
    manifest = json.loads((args.dataset / 'manifest.json').read_text())
    for name, key in [('data/vjblog.db', 'databaseSha256'), ('oracle.json', 'oracleSha256'),
                      ('model.json', 'modelSha256'), ('schema.sql', 'schemaSha256')]:
        assert digest(args.dataset / name) == manifest[key], f'Dataset identity mismatch: {name}'
    cases = json.loads((args.dataset / 'oracle.json').read_text())['cases']
    args.evidence.mkdir(parents=True, exist_ok=False)
    paths = {args.vj, args.node, args.app, Path(__file__).resolve()}
    for owner in [REPO / 'benchmarks/http', REPO / 'website/node_modules', REPO / 'vjblog',
                  REPO / 'stdlib/express', args.vj.parent.parent, args.dataset]:
        paths.update(path for path in owner.rglob('*') if path.is_file())
    paths.add(REPO / 'vj.json')
    identities = {str(path): digest(path) for path in sorted(paths)}
    (args.evidence / 'input-identities.json').write_text(json.dumps(identities, indent=2) + '\n')
    snapshot = args.evidence / 'sourceSnapshot'
    for path in sorted(paths):
        if path.is_relative_to(REPO) and path.suffix in {'.vj', '.mjs', '.cjs', '.js'}:
            # Installed npm dependencies have their own retained, pinned owner.
            if path.is_relative_to(REPO / 'website/node_modules'):
                continue
            target = snapshot / path.relative_to(REPO)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(path.read_bytes())
    for name in ['vjblog_d14k.py', 'test_vjblog_d14k.py', 'check_vjblog_d14k_products.py']:
        path = REPO / 'scripts/benchmarks' / name
        target = snapshot / 'scripts/benchmarks' / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(path.read_bytes())
    artifact = args.evidence / 'app.vjp'
    build_command = [str(args.vj), 'build', str(args.app), '--emit', 'program', '-o', str(artifact)]
    build_artifact(build_command, args.evidence, args.working_directory)
    identities[str(artifact)] = digest(artifact)
    (args.evidence / 'execution-input-identities.json').write_text(json.dumps(identities, indent=2) + '\n')
    lanes = {'vj-source': [str(args.vj), 'run', str(args.app)],
             'vj-artifact': [str(args.vj), 'run', str(artifact)],
             'node-sync': [str(args.node), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')],
             'node-workers': [str(args.node), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')]}
    records = []
    for lane, command in lanes.items():
        records.append(acquire(lane, command, args, cases))
        (args.evidence / 'results.json').write_text(json.dumps({'scope': 'D14K selected read correctness; not timing evidence', 'records': records}, indent=2) + '\n')
    unchanged = identities == {path: digest(Path(path)) for path in identities}
    summary = {'lanes': len(records), 'passedLanes': sum(record['passed'] for record in records),
               'responseCases': len(cases), 'validatedResponses': sum(item['passed'] for record in records for cohort in record['cohorts'] for item in cohort['responses']),
               'inputsUnchanged': unchanged, 'artifactSha256': digest(artifact)}
    (args.evidence / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(json.dumps(summary))
    if not unchanged or not all(record['passed'] for record in records):
        raise SystemExit(1)


if __name__ == '__main__':
    main()
