"""Validate search snapshot consistency during ordinary HTTP post mutations."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing
import json
import os
from pathlib import Path
import signal
import socket
import sqlite3
import subprocess
from threading import Barrier
import time

from check_vjblog_d14k_products import REPO, build_artifact, digest, fetch, retire, validate_headers


def run_lane(lane, command, settings, evidence):
    root = evidence / lane
    for name in ['data', 'content', 'media/uploads', 'media/derived']:
        (root / name).mkdir(parents=True)
    with closing(sqlite3.connect((settings['dataset'] / 'data/vjblog.db').as_uri() + '?mode=ro', uri=True)) as source:
        with closing(sqlite3.connect(root / 'data/vjblog.db')) as destination:
            source.backup(destination)
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    env = {k: v for k, v in os.environ.items() if k in ['HOME', 'USER', 'LOGNAME', 'TMPDIR']}
    env.update(PATH='/usr/bin:/bin:/usr/sbin:/sbin', VJBLOG_ROOT=str(root),
               VJBLOG_PORT=str(port), VJBLOG_RATE_LIMIT_ENABLED='0', VJBLOG_RATE_LIMIT_MAX_REQUESTS='0', VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS='0')
    if lane == 'node-workers':
        env.update(VJBLOG_NODE_DB_MODE='workers', VJBLOG_DB_WORKERS='2')
    record = {'lane': lane, 'command': command, 'environment': env,
              'workingDirectory': str(settings['working-directory']), 'passed': False}
    process = None
    try:
        with (root / 'stdout.log').open('w') as out, (root / 'stderr.log').open('w') as err:
            process = subprocess.Popen(command, cwd=settings['working-directory'], env=env,
                                       stdout=out, stderr=err, start_new_session=True)
            record['pid'] = process.pid
            deadline = time.monotonic() + 30
            while True:
                assert process.poll() is None, 'Server exited before readiness'
                try:
                    response = fetch(port, '/health', root / 'ready')
                    assert response['status'] == 200
                    validate_headers(response)
                    break
                except (OSError, TimeoutError):
                    if time.monotonic() >= deadline:
                        raise
                    time.sleep(0.01)
            login = fetch(port, '/api/auth/login', root / 'login', 'POST',
                          {'username': 'admin', 'password': 'admin'})
            validate_headers(login)
            assert login['status'] == 200
            token = login['body']['access_token']
            form = {'title': 'SnapshotProbeToken', 'slug': 'snapshot-probe',
                    'excerpt': 'Snapshot probe', 'body_source': 'Snapshot body.', 'status': 'draft',
                    'published_at': '2024-01-01 00:00:00', 'category_ids': ['1'], 'tag_ids': ['1']}
            created = fetch(port, '/api/v1/admin/posts', root / 'create', 'POST', form, token)
            validate_headers(created)
            assert created['status'] == 201
            identifier = created['body']['post']['id']
            record['controls'] = []
            for status, total in [('published', '1'), ('draft', '0')]:
                changed = fetch(port, '/api/v1/admin/posts/' + identifier,
                                root / ('control-write-' + status), 'PATCH', dict(form, status=status), token)
                validate_headers(changed)
                assert changed['status'] == 200
                checked = fetch(port, '/api/search?q=SnapshotProbeToken&page=100000',
                                root / ('control-read-' + status))
                validate_headers(checked)
                assert checked['status'] == 200 and checked['body']['total_items'] == total
                assert len(checked['body']['items']) == int(total)
                if total == '1':
                    assert checked['body']['items'][0]['id'] == identifier
                record['controls'].append({'status': status, 'total': total, 'passed': True})
            record['writes'] = []
            record['readWorkers'] = [[] for _ in range(8)]
            record['requestErrors'] = []
            barrier = Barrier(9)

            def writer():
                barrier.wait(timeout=10)
                results = record['writes']
                for index in range(40):
                    status = 'published' if index % 2 == 0 else 'draft'
                    started = time.monotonic_ns()
                    receipt = {'startedNs': started, 'status': status, 'passed': False}
                    results.append(receipt)
                    result = fetch(port, '/api/v1/admin/posts/' + identifier,
                                   root / f'write-{index}', 'PATCH', dict(form, status=status), token)
                    ended = time.monotonic_ns()
                    validate_headers(result)
                    assert result['status'] == 200
                    assert result['body'] == {'post': {'id': identifier, 'slug': 'snapshot-probe', 'status': status}}
                    receipt.update(endedNs=ended, passed=True)
                return results

            def reader(worker):
                barrier.wait(timeout=10)
                results = record['readWorkers'][worker]
                for index in range(50):
                    started = time.monotonic_ns()
                    receipt = {'startedNs': started, 'passed': False}
                    results.append(receipt)
                    result = fetch(port, '/api/search?q=SnapshotProbeToken&page=100000',
                                   root / f'read-{worker}-{index}')
                    ended = time.monotonic_ns()
                    validate_headers(result)
                    assert result['status'] == 200
                    body = result['body']
                    assert body['query'] == 'SnapshotProbeToken'
                    assert body['page'] == '1' and body['page_size'] == '10' and body['total_pages'] == '1'
                    total = body['total_items']
                    assert total in ['0', '1'] and len(body['items']) == int(total)
                    if total == '1':
                        item = body['items'][0]
                        assert item['id'] == identifier and item['slug'] == 'snapshot-probe'
                        assert item['title'] == 'SnapshotProbeToken'
                    receipt.update(endedNs=ended, total=total, passed=True)
                return results

            with ThreadPoolExecutor(max_workers=9) as pool:
                write_future = pool.submit(writer)
                reads = [pool.submit(reader, worker) for worker in range(8)]
                for label, future in [('writer', write_future), *[(f'reader-{i}', x) for i, x in enumerate(reads)]]:
                    try:
                        future.result()
                    except Exception as error:
                        record['requestErrors'].append({'task': label, 'error': repr(error)})
            assert not record['requestErrors'], 'Concurrent request failed; all attempt receipts retained'
            writes = record['writes']
            responses = [item for batch in record['readWorkers'] for item in batch]
            assert len(writes) == 40 and len(responses) == 400
            overlap = sum(any(x['startedNs'] < w['endedNs'] and w['startedNs'] < x['endedNs']
                              for w in writes) for x in responses)
            assert overlap > 0, 'No overlapping read/write request intervals observed'
            final = fetch(port, '/api/search?q=SnapshotProbeToken', root / 'final')
            validate_headers(final)
            assert final['status'] == 200 and final['body']['total_items'] == '0' and final['body']['items'] == []
            record.update(writes=writes, reads=responses, overlappingReadIntervals=overlap,
                          successfulWrites=len(writes), validatedSearchResponses=len(responses) + 1)
            process.send_signal(signal.SIGTERM)
            assert process.wait(timeout=20) == 0
            record['passed'] = True
    except Exception as error:
        record['error'] = repr(error)
    finally:
        if process is not None:
            retirement = {}
            try:
                retire(process, retirement)
            except Exception as error:
                retirement.update(passed=False, error=repr(error))
                record['passed'] = False
            record['retirement'] = retirement
            if retirement.get('passed') is False or not retirement.get('processGroupExited') or retirement.get('forcedCleanup') or retirement.get('finalExitCode') != 0:
                record['passed'] = False
        (root / 'result.json').write_text(json.dumps(record, indent=2) + '\n')
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--gate-command', type=Path, required=True)
    parser.add_argument('--evidence', type=Path, required=True)
    args = parser.parse_args()
    command = json.loads(args.gate_command.read_text())
    settings = {key: Path(command[command.index('--' + key) + 1]).resolve()
                for key in ['vj', 'node', 'app', 'dataset', 'working-directory']}
    args.evidence = args.evidence.resolve()
    args.evidence.mkdir(parents=True, exist_ok=False)
    paths = {Path(__file__).resolve(), REPO / 'scripts/benchmarks/check_vjblog_d14k_products.py', args.gate_command.resolve(), *settings.values()}
    paths = {x for x in paths if x.is_file()}
    for owner in [settings['app'].parent.parent, settings['vj'].parent.parent,
                  settings['dataset'], REPO / 'benchmarks/http', REPO / 'website/node_modules']:
        paths.update(x for x in owner.rglob('*') if x.is_file())
    identities = {str(x): digest(x) for x in sorted(paths)}
    (args.evidence / 'input-identities.json').write_text(json.dumps(identities, indent=2) + '\n')
    artifact = args.evidence / 'app.vjp'
    build_artifact([str(settings['vj']), 'build', str(settings['app']), '--emit', 'program', '-o', str(artifact)],
                   args.evidence, settings['working-directory'])
    identities[str(artifact)] = digest(artifact)
    (args.evidence / 'execution-input-identities.json').write_text(json.dumps(identities, indent=2) + '\n')
    lanes = {'vj-source': [str(settings['vj']), 'run', str(settings['app'])],
             'vj-artifact': [str(settings['vj']), 'run', str(artifact)],
             'node-sync': [str(settings['node']), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')],
             'node-workers': [str(settings['node']), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')]}
    results = []
    for lane, invocation in lanes.items():
        result = run_lane(lane, invocation, settings, args.evidence)
        results.append(result)
        print(lane, result['passed'], flush=True)
    unchanged = identities == {path: digest(Path(path)) for path in identities}
    summary = {'scope': 'HTTP search snapshots under committed post status mutations; no performance claim',
               'passedLanes': sum(x['passed'] for x in results), 'lanes': len(results), 'inputsUnchanged': unchanged}
    (args.evidence / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    if not unchanged or not all(x['passed'] for x in results):
        raise SystemExit(1)


if __name__ == '__main__':
    main()
