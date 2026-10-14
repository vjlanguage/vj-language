"""Acquire fixed-work D14K CPU diagnostics; never publish scored performance."""
import argparse
from contextlib import closing
import ctypes
import json
import os
from pathlib import Path
import signal
import socket
import sqlite3
import subprocess
import time
import uuid

from check_vjblog_d14k_products import REPO, REQUIRED_HEADERS, digest, fetch, retire, validate_headers


def write(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n')


def select_cases(cases, paths):
    if paths is None:
        return list(cases)
    if not paths or len(paths) != len(set(paths)):
        raise ValueError('Diagnostic paths must be nonempty and unique')
    known = {case['path'] for case in cases}
    if not set(paths) <= known:
        raise ValueError('Diagnostic paths must belong to the fixed oracle')
    return [case for case in cases if case['path'] in set(paths)]


def diagnostic_rate_limit(repetitions, case_count):
    # The bounded readiness loop can also consume HTTP rate-limit slots.
    return max(100000, repetitions * case_count + 1024)


def acquire(lane, command, args, cases, environment):
    root = args.evidence / lane
    root.mkdir()
    record = {'lane': lane, 'command': command, 'workingDirectory': str(args.working_directory),
              'passed': False, 'scoredPerformanceEvidence': False}
    processes = []
    streams = []
    token = None
    notify = None
    try:
        for name in ['data', 'content', 'media/uploads', 'media/derived']:
            (root / name).mkdir(parents=True)
        database = root / 'data/vjblog.db'
        with closing(sqlite3.connect((args.dataset / 'data/vjblog.db').as_uri() + '?mode=ro', uri=True)) as source:
            with closing(sqlite3.connect(database)) as target:
                source.backup(target)
        seed = digest(database)
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0))
            port = sock.getsockname()[1]
        env = dict(environment, VJBLOG_ROOT=str(root), VJBLOG_PORT=str(port),
                   VJBLOG_RATE_LIMIT_MAX_REQUESTS=str(diagnostic_rate_limit(args.repetitions, len(cases))))
        if lane == 'node-workers':
            env.update(VJBLOG_NODE_DB_MODE='workers', VJBLOG_DB_WORKERS='2')
        record['environment'] = env
        notify = ctypes.CDLL('/usr/lib/libSystem.B.dylib')
        candidate = ctypes.c_int()
        notification = ('vj.profile.' + uuid.uuid4().hex).encode()
        assert notify.notify_register_check(notification, ctypes.byref(candidate)) == 0
        token = candidate
        changed = ctypes.c_int()
        assert notify.notify_check(token, ctypes.byref(changed)) == 0
        def launch(argv, name, child_env):
            out = (root / (name + '.stdout.log')).open('w')
            err = (root / (name + '.stderr.log')).open('w')
            streams.extend([out, err])
            proc = subprocess.Popen(argv, cwd=args.working_directory, env=child_env,
                                    stdout=out, stderr=err, start_new_session=True)
            processes.append((name, proc))
            return proc

        server = launch(command, 'server', env)
        record['serverPid'] = server.pid
        deadline = time.monotonic() + 30
        while True:
            assert server.poll() is None, 'Server exited before readiness'
            try:
                ready = fetch(port, '/health', root / 'readiness')
                assert ready['status'] == 200 and ready['body']['database']['published_post_count'] == 11000
                validate_headers(ready)
                break
            except (OSError, TimeoutError):
                if time.monotonic() >= deadline:
                    raise
                time.sleep(0.05)
        profiler_command = ['xcrun', 'xctrace', 'record', '--template', 'Time Profiler',
            '--attach', str(server.pid), '--time-limit', '120s',
            '--notify-tracing-started', notification.decode(), '--output', str(root / 'cpu.trace')]
        record['profilerCommand'] = profiler_command
        profiler = launch(profiler_command, 'profiler', environment)
        deadline = time.monotonic() + 60
        while True:
            assert notify.notify_check(token, ctypes.byref(changed)) == 0
            if changed.value:
                record['tracingNotificationObservedEpochMs'] = time.time_ns() // 1000000
                break
            assert profiler.poll() is None, 'Profiler exited before recording notification'
            assert time.monotonic() < deadline, 'Profiler start notification timed out'
            time.sleep(0.05)
        config = {'port': port, 'concurrency': 16, 'repetitions': args.repetitions,
                  'cases': cases, 'requiredHeaders': REQUIRED_HEADERS, 'output': str(root / 'client')}
        write(root / 'client-config.json', config)
        client_command = [str(args.node), str(REPO / 'scripts/benchmarks/d14k_profile_client.mjs'),
                          str(root / 'client-config.json')]
        record['clientCommand'] = client_command
        client = launch(client_command, 'client', environment)
        assert client.wait(timeout=110) == 0, 'Client acquisition failed'
        assert profiler.poll() is None, 'Profile ended before fixed work completed'
        profiler.send_signal(signal.SIGINT)
        assert profiler.wait(timeout=60) == 0, 'Profiler save failed'
        client_result = json.loads((root / 'client/result.json').read_text())
        assert client_result['passed'] and client_result['counts'] == [args.repetitions] * len(cases), 'Client validation failed'
        assert client_result['validatedResponses'] == args.repetitions * len(cases), 'Unexpected fixed-work response count'
        record['clientResult'] = client_result
        server.send_signal(signal.SIGTERM)
        assert server.wait(timeout=20) == 0, 'Server graceful shutdown failed'
        record['databaseUnchanged'] = digest(database) == seed
        assert record['databaseUnchanged'], 'Read workload changed database bytes'
        record['passed'] = True
    except BaseException as error:
        record['error'] = repr(error)
        if isinstance(error, (KeyboardInterrupt, SystemExit)):
            raise
    finally:
        previous_mask = signal.pthread_sigmask(signal.SIG_BLOCK, {signal.SIGINT})
        record['processes'] = []
        try:
            for name, process in reversed(processes):
                status = {'name': name, 'pid': process.pid, 'passed': True}
                try:
                    retire(process, status)
                except BaseException as error:
                    status.update(passed=False, cleanupError=repr(error))
                record['processes'].append(status)
                if not status['passed'] or not status.get('processGroupExited'):
                    record['passed'] = False
            for stream in streams:
                try:
                    stream.close()
                except BaseException as error:
                    record.update(passed=False, streamCloseError=repr(error))
            if token is not None:
                if notify.notify_cancel(token) != 0:
                    record.update(passed=False, notificationCancelFailed=True)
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
    for name in ['vj', 'node', 'app', 'workspace', 'dataset', 'evidence', 'working-directory']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--repetitions', type=int, default=200)
    parser.add_argument('--paths', nargs='+', help='Select declared oracle routes for CPU diagnosis only; default: all 31')
    args = parser.parse_args()
    for name in ['vj', 'node', 'app', 'workspace', 'dataset', 'evidence', 'working_directory']:
        setattr(args, name, getattr(args, name).resolve())
    assert args.repetitions > 0 and args.working_directory.is_dir()
    manifest = json.loads((args.dataset / 'manifest.json').read_text())
    assert manifest['version'] == 'D14K/v1'
    for name, key in [('data/vjblog.db', 'databaseSha256'), ('oracle.json', 'oracleSha256'),
                      ('model.json', 'modelSha256'), ('schema.sql', 'schemaSha256')]:
        assert digest(args.dataset / name) == manifest[key]
    args.evidence.mkdir(parents=True, exist_ok=False)
    owners = [args.workspace, args.vj.parent.parent, args.dataset,
              REPO / 'benchmarks/http', REPO / 'website/node_modules']
    paths = {args.node, args.vj, args.app, Path(__file__).resolve(),
             REPO / 'scripts/benchmarks/d14k_profile_client.mjs',
             REPO / 'scripts/benchmarks/check_vjblog_d14k_products.py'}
    for owner in owners:
        paths.update(p for p in owner.rglob('*') if p.is_file())
    identities = {str(p): digest(p) for p in sorted(paths)}
    write(args.evidence / 'input-identities.json', identities)
    environment = {key: value for key, value in os.environ.items()
                   if key in ('HOME', 'USER', 'LOGNAME', 'TMPDIR')}
    environment['PATH'] = '/usr/bin:/bin:/usr/sbin:/sbin'
    cases = json.loads((args.dataset / 'oracle.json').read_text())['cases']
    assert len(cases) == 31 and len({case['path'] for case in cases}) == 31, 'Expected complete 31-case oracle'
    cases = select_cases(cases, args.paths)
    write(args.evidence / 'configuration.json', {'scoredPerformanceEvidence': False,
          'workloadVersion': manifest['version'], 'selectedPaths': [case['path'] for case in cases],
          'repetitionsPerPath': args.repetitions, 'concurrency': 16})
    lanes = {'vj-source': [str(args.vj), 'run', str(args.app)],
             'node-sync': [str(args.node), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')],
             'node-workers': [str(args.node), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')]}
    records = []
    for lane, command in lanes.items():
        records.append(acquire(lane, command, args, cases, environment))
        write(args.evidence / 'results.json', records)
        print(lane, records[-1]['passed'], flush=True)
        if not records[-1]['passed']:
            break
    unchanged = identities == {p: digest(Path(p)) for p in identities}
    write(args.evidence / 'final-result.json', {'passed': unchanged and len(records) == 3
          and all(r['passed'] for r in records), 'inputsUnchanged': unchanged,
          'scoredPerformanceEvidence': False})
    if not unchanged or len(records) != 3 or not all(r['passed'] for r in records):
        raise SystemExit(1)


if __name__ == '__main__':
    main()
