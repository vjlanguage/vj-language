"""Measure admitted D14K reads on ordinary products, without profiling."""
import argparse
from contextlib import closing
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

from check_vjblog_d14k_products import REPO, REQUIRED_HEADERS, digest, fetch, retire, validate_headers


def write(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n')


def observe(observer, pid, environment):
    value = json.loads(subprocess.check_output([str(observer), str(pid)], env=environment, text=True))
    assert value['schema'] == 'darwin-task-info/v1' and value['pid'] == pid
    assert int(value['snapshotEndTicks']) >= int(value['snapshotBeginTicks'])
    assert int(value['timebaseNumer']) > 0 and int(value['timebaseDenom']) > 0
    return value


def cpu_delta(before, after):
    assert before['pid'] == after['pid'] and before['processStartTicks'] == after['processStartTicks']
    assert before['timebaseNumer'] == after['timebaseNumer'] and before['timebaseDenom'] == after['timebaseDenom']
    delta = int(after['userTicks']) + int(after['systemTicks']) - int(before['userTicks']) - int(before['systemTicks'])
    assert delta >= 0
    return delta * int(after['timebaseNumer']) / int(after['timebaseDenom'])


def application_lane(path):
    """Classify both conventional .vjp files and extensionless checked artifacts."""
    with path.open('rb') as stream:
        magic = stream.read(4)
    return 'artifact' if path.suffix == '.vjp' or magic == b'VJCP' else 'source'


def acquire(root, command, args, cases, environment, worker_mode=False):
    root.mkdir()
    record = {'command': command, 'workingDirectory': str(args.working_directory), 'passed': False,
              'instrumentation': 'no CPU profiler; boundary-only process resource observer'}
    server = client = None
    streams = []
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
        env = dict(environment, VJBLOG_ROOT=str(root), VJBLOG_PORT=str(port), VJBLOG_RATE_LIMIT_ENABLED='0', VJBLOG_RATE_LIMIT_MAX_REQUESTS='0', VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS='0')
        if worker_mode:
            env.update(VJBLOG_NODE_DB_MODE='workers', VJBLOG_DB_WORKERS='2')
        record['environment'] = env
        def launch(argv, name, child_env):
            out = (root / (name + '.stdout.log')).open('w')
            err = (root / (name + '.stderr.log')).open('w')
            streams.extend([out, err])
            return subprocess.Popen(argv, cwd=args.working_directory, env=child_env,
                                    stdout=out, stderr=err, start_new_session=True)
        started = time.monotonic_ns()
        server = launch(command, 'server', env)
        deadline = time.monotonic() + 30
        while True:
            assert server.poll() is None, 'Server exited before readiness'
            try:
                ready = fetch(port, '/health', root / 'readiness')
                record['readyAndFirstValidResponseMs'] = (time.monotonic_ns() - started) / 1000000
                assert ready['status'] == 200 and ready['body']['database']['published_post_count'] == 11000
                validate_headers(ready)
                break
            except (OSError, TimeoutError):
                if time.monotonic() >= deadline:
                    raise
                time.sleep(0.005)
        before = observe(args.observer, server.pid, environment)
        write(root / 'resources-before.json', before)
        config = {'port': port, 'concurrency': args.concurrency, 'repetitions': args.repetitions,
                  'cases': cases, 'requiredHeaders': REQUIRED_HEADERS, 'output': str(root / 'client')}
        write(root / 'client-config.json', config)
        client = launch([str(args.node), str(REPO / 'scripts/benchmarks/d14k_profile_client.mjs'),
                         str(root / 'client-config.json')], 'client', environment)
        assert client.wait(timeout=300) == 0, 'Client validation failed'
        after = observe(args.observer, server.pid, environment)
        write(root / 'resources-after.json', after)
        result = json.loads((root / 'client/result.json').read_text())
        requests = [json.loads(line) for line in (root / 'client/requests.jsonl').read_text().splitlines()]
        count = len(cases) * args.repetitions
        assert result['passed'] and result['validatedResponses'] == count
        assert len(requests) == count and {r['sequence'] for r in requests} == set(range(count))
        assert all(r['validated'] and r['index'] == r['sequence'] % len(cases) for r in requests)
        assert all(r['latencyNanoseconds'] == int(r['completedMonotonicNanoseconds']) - int(r['startedMonotonicNanoseconds']) for r in requests)
        durations = sorted(r['latencyNanoseconds'] / 1000000 for r in requests)
        assert durations[0] >= 0
        elapsed = result['phaseElapsedNanoseconds'] / 1000000
        assert elapsed > 0
        record['metrics'] = {'validatedResponses': count, 'requestPhaseMs': elapsed,
            'throughputPerSecond': count * 1000 / elapsed,
            'p95Milliseconds': durations[math.ceil(count * .95) - 1], 'latencyClock': 'monotonic nanoseconds',
            'cpuNanosecondsPerResponse': cpu_delta(before, after) / count,
            'cpuScope': 'observer-to-observer bracket includes client startup and teardown',
            'peakResidentSetBytes': int(after['peakResidentSetBytes']), 'rssScope': 'process lifetime peak before shutdown'}
        server.send_signal(signal.SIGTERM)
        assert server.wait(timeout=20) == 0, 'Graceful shutdown failed'
        assert digest(database) == seed, 'Read-only workload changed database'
        record['databaseUnchanged'] = True
        record['passed'] = True
    except BaseException as error:
        record['error'] = repr(error)
        if isinstance(error, (KeyboardInterrupt, SystemExit)):
            raise
    finally:
        previous_mask = signal.pthread_sigmask(signal.SIG_BLOCK, {signal.SIGINT})
        try:
            record['processes'] = []
            for name, process in [('client', client), ('server', server)]:
                if process is not None:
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
    for name in ['old-vj', 'new-vj', 'node', 'app', 'workspace', 'dataset', 'observer', 'working-directory', 'evidence']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--rounds', type=int, default=10)
    parser.add_argument('--repetitions', type=int, default=200)
    parser.add_argument('--concurrency', type=int, default=16)
    parser.add_argument('--skip-node-workers', action='store_true',
                        help='omit the separately configured Node worker lane')
    args = parser.parse_args()
    for name in ['old_vj', 'new_vj', 'node', 'app', 'workspace', 'dataset', 'observer', 'working_directory', 'evidence']:
        setattr(args, name, getattr(args, name).resolve())
    assert args.rounds > 0 and args.repetitions > 0 and args.concurrency > 0
    assert sys.platform == 'darwin', 'Resource observer is macOS-specific'
    assert args.working_directory.is_dir()
    assert args.app.is_relative_to(args.workspace) and args.app.is_file(), 'Application must belong to pinned workspace'
    manifest = json.loads((args.dataset / 'manifest.json').read_text())
    for name, key in [('data/vjblog.db', 'databaseSha256'), ('oracle.json', 'oracleSha256'),
                      ('model.json', 'modelSha256'), ('schema.sql', 'schemaSha256')]:
        assert digest(args.dataset / name) == manifest[key]
    cases = json.loads((args.dataset / 'oracle.json').read_text())['cases']
    assert manifest['version'] == 'D14K/v1' and len(cases) == 31 and len({r['path'] for r in cases}) == 31
    args.evidence.mkdir(parents=True, exist_ok=False)
    paths = {args.old_vj, args.new_vj, args.node, args.app, args.observer, Path(__file__).resolve(),
        REPO / 'scripts/benchmarks/d14k_profile_client.mjs', REPO / 'scripts/benchmarks/check_vjblog_d14k_products.py'}
    # `vj run` is an ordinary product path and publishes generation artifacts
    # while it starts. Those products are expected experiment outputs, not
    # workload inputs; hashing them makes an otherwise valid run fail its
    # final identity check.
    volatile_roots = [args.evidence, args.workspace / '.codegraph', args.workspace / '.git',
                      args.workspace / 'zig-out', args.workspace / '.zig-cache',
                      args.workspace / '.cache', args.workspace / 'vjblog' / '.vjbuild',
                      args.workspace / 'docs']
    for owner in [args.workspace, args.old_vj.parent.parent, args.new_vj.parent.parent,
                  args.dataset, REPO / 'benchmarks/http', REPO / 'website/node_modules']:
        paths.update(p for p in owner.rglob('*')
                     if p.is_file() and '__pycache__' not in p.parts
                     and p.suffix != '.vjp' and not p.name.endswith('.vjp.manifest')
                     and not any(p.is_relative_to(root) for root in volatile_roots))
    # The fixed workload is an input even when it is archived below docs/.
    paths.update(p for p in args.dataset.rglob('*') if p.is_file())
    # The application under test is also an input. This explicit addition is
    # required for checked-artifact runs because generated `.vjp` files are
    # excluded from the broad workspace scan above.
    paths.add(args.app)
    identities = {str(p): digest(p) for p in sorted(paths)}
    write(args.evidence / 'input-identities.json', identities)
    write(args.evidence / 'configuration.json', vars(args) | {name: str(value) for name, value in vars(args).items() if isinstance(value, Path)})
    environment = {key: value for key, value in os.environ.items() if key in ('HOME', 'USER', 'LOGNAME', 'TMPDIR')}
    environment['PATH'] = '/usr/bin:/bin:/usr/sbin:/sbin'
    build_infos = {}
    for name, binary in [('old', args.old_vj), ('new', args.new_vj)]:
        info = json.loads(subprocess.check_output([str(binary), 'build-info'], env=environment, text=True))
        assert info['schema'] == 'vj-build-info/v1' and info['executionSolution'] == 'component-runtime'
        config = info['buildConfiguration']
        assert info['startupPolicy'] == 'component' and config['optimization'] == 'ReleaseFast'
        assert config['sanitizer'] == 'none' and config['linkage'] == 'static'
        build_infos[name] = info
    assert build_infos['old'] == build_infos['new'], 'Compared products must share configuration'
    write(args.evidence / 'product-build-info.json', build_infos)
    write(args.evidence / 'node-version.json', {'version': subprocess.check_output([str(args.node), '--version'], env=environment, text=True).strip()})
    lane_kind = application_lane(args.app)
    controls = [(f'old-vj-{lane_kind}', [str(args.old_vj), 'run', str(args.app)]),
                (f'new-vj-{lane_kind}', [str(args.new_vj), 'run', str(args.app)]),
                ('node-sync', [str(args.node), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')])]
    if not args.skip_node_workers:
        controls.append(('node-workers', [str(args.node), str(REPO / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')]))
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
    current_identities = {
        p: digest(Path(p)) for p in identities if Path(p).is_file()
    }
    unchanged = len(current_identities) == len(identities) and identities == current_identities
    write(args.evidence / 'final-result.json', {'passed': unchanged, 'inputsUnchanged': unchanged,
          'rounds': args.rounds, 'nodeWorkersIncluded': not args.skip_node_workers,
          'applicationLane': lane_kind,
          'scope': 'D14K selected application lane; full production matrix incomplete'})
    assert unchanged


if __name__ == '__main__':
    main()
