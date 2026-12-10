"""Compare application mounting and registered view engines against Express."""
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('runtime', type=Path)
parser.add_argument('--reference', type=Path, required=True)
parser.add_argument('--evidence', type=Path, required=True)
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=True)


@contextmanager
def live_server(command, environment, port, log_path):
    with log_path.open('w') as log:
        process = subprocess.Popen(command, env={**environment, 'VJ_VIEWS_LIVE_PORT': str(port)},
                                   stdout=log, stderr=subprocess.STDOUT)
        try:
            deadline = time.monotonic() + 10
            while True:
                try:
                    with socket.create_connection(('127.0.0.1', port), timeout=0.2):
                        break
                except OSError:
                    assert process.poll() is None and time.monotonic() < deadline, log_path.read_text()
                    time.sleep(0.025)
            yield
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def raw_live_request(port):
    with socket.create_connection(('127.0.0.1', port), timeout=3) as connection:
        connection.settimeout(3)
        connection.sendall(b'GET /callback-throws-after-send HTTP/1.1\r\n'
                           b'Host: localhost\r\nConnection: close\r\n\r\n')
        received = bytearray()
        receive_error = None
        while True:
            try:
                block = connection.recv(4096)
            except (ConnectionResetError, TimeoutError) as error:
                receive_error = str(error)
                break
            if not block:
                break
            received.extend(block)
    raw = bytes(received)
    head, separator, body = raw.partition(b'\r\n\r\n')
    if not separator:
        return dict(wireHex=raw.hex(), parseError='missing HTTP header terminator',
                    receiveError=receive_error)
    lines = head.split(b'\r\n')
    status = int(lines[0].split(b' ')[1])
    headers = [line.decode('latin1') for line in lines[1:]]
    return dict(status=status, bodyHex=body.hex(), bodyUtf8=body.decode('utf8', errors='replace'),
                headers=headers, wireHex=raw.hex(), receiveError=receive_error)

fixtures = {
    'hello.txt': 'hello',
    'nested/index.txt': 'nested',
    'first/shared/index.txt': 'first',
    'second/shared.txt': 'second',
    'second/nested/card/index.txt': 'card',
}
tests = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='backend-views-') as directory:
    root = Path(directory)
    for name, contents in fixtures.items():
        target = root / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(contents)

    package_root = args.reference
    if not (package_root / 'express' / 'package.json').is_file():
        package_root = package_root / 'node_modules'
    versions = {
        name: json.loads((package_root / name / 'package.json').read_text())['version']
        for name in ('express', 'router', 'path-to-regexp', 'body-parser', 'finalhandler', 'iconv-lite')
    }
    pinned_versions = {
        'express': '5.3.0',
        'router': '2.3.0',
        'path-to-regexp': '8.4.2',
        'body-parser': '2.4.0',
        'finalhandler': '2.1.1',
        'iconv-lite': '0.7.3',
    }
    node_version = subprocess.check_output(['node', '--version'], text=True).strip()
    if versions != pinned_versions or node_version != 'v26.13.0':
        raise RuntimeError(f'view oracle requires Node v26.13.0 and pinned package versions; got {node_version} / {versions}')
    environment = dict(os.environ, BOOT_VIEWS_ROOT=str(root), NODE_ENV='production')
    reference = json.loads(subprocess.check_output(
        ['node', str(tests / 'viewsReference.cjs'), str(args.reference.resolve()), str(root)],
        text=True, env=environment, timeout=30,
    ))
    expected = reference['cases']
    # Run the process-level callback exception as the final VJ case so it
    # cannot change the owner-loop state used by the remaining view probes.
    comparison_expected = expected[:10] + expected[11:] + expected[10:11]
    expected_live_status, expected_live_body = json.loads(reference['liveResponseCallbackThrow']['response'])
    (args.evidence / 'express-reference.json').write_text(json.dumps(
        dict(node=node_version, packages=versions, cases=len(expected), expected=expected,
             liveResponseCallbackThrow=reference['liveResponseCallbackThrow']), indent=2,
    ) + '\n')
    entry = tests / 'viewsService.vj'
    live_entry = tests / 'viewsLiveService.vj'
    runtime = str(args.runtime.resolve())
    program = root / 'views.vjp'
    live_program = args.evidence / 'viewsLiveService.vjp'
    failures = []
    lane_results = []
    for lane, input_path in [('source', entry), ('program', program)]:
        if lane == 'program':
            subprocess.run([runtime, 'build', str(entry), '--no-env', '-o', str(program)], check=True)
        result = subprocess.run(
            [runtime, 'run', str(input_path), '--no-env'],
            env=environment, capture_output=True, text=True, timeout=30,
        )
        (args.evidence / f'{lane}.log').write_text(result.stdout + result.stderr)
        got = result.stdout.splitlines()
        mismatches = [
            dict(index=index, expected=comparison_expected[index] if index < len(comparison_expected) else None,
                 actual=got[index] if index < len(got) else None)
            for index in range(max(len(comparison_expected), len(got)))
            if index >= len(comparison_expected) or index >= len(got) or comparison_expected[index] != got[index]
        ]
        matching_cases = sum(index < len(got) and got[index] == value
                             for index, value in enumerate(comparison_expected))
        lane_results.append(dict(lane=lane, exitCode=result.returncode, casesActual=len(got),
                                 matchingCases=matching_cases, mismatches=mismatches,
                                 actual=got))
        if result.returncode != 0:
            failures.append(f'{lane} exited {result.returncode}: {result.stderr}')
        if mismatches:
            failures.append(f'{lane} output differs from pinned Express reference')
            (args.evidence / f'{lane}.comparison.json').write_text(json.dumps(
                dict(expected=comparison_expected, actual=got), indent=2,
            ) + '\n')
    if program.is_file():
        shutil.copyfile(program, args.evidence / 'viewsService.vjp')
    live_build = subprocess.run([runtime, 'build', str(live_entry), '--no-env', '-o', str(live_program)],
                                env=environment, capture_output=True, text=True, timeout=30)
    (args.evidence / 'viewsLiveService-build.log').write_text(live_build.stdout + live_build.stderr)
    live_results = []
    if live_build.returncode != 0:
        failures.append(f'live listener build exited {live_build.returncode}: {live_build.stderr}')
    else:
        for lane, input_path in [('source', live_entry), ('program', live_program)]:
            with socket.socket() as lease:
                lease.bind(('127.0.0.1', 0))
                port = lease.getsockname()[1]
            command = [runtime, 'run', str(input_path), '--no-env']
            try:
                with live_server(command, environment, port, args.evidence / f'views-live-{lane}.log'):
                    actual_live = raw_live_request(port)
            except AssertionError as failure:
                live_results.append(dict(lane=lane, passed=False, error=str(failure)))
                failures.append(f'{lane} live listener failed to start')
                continue
            live_log = (args.evidence / f'views-live-{lane}.log').read_text()
            dispatch_error_observed = 'response-render-task-rejected:' in live_log
            passed = (actual_live.get('status') == expected_live_status and
                      actual_live.get('bodyUtf8') == expected_live_body and
                      not dispatch_error_observed)
            live_results.append(dict(lane=lane, passed=passed, expressStatus=expected_live_status,
                                     expressBody=expected_live_body,
                                     expressUncaughtException=reference['liveResponseCallbackThrow']['uncaughtException'],
                                     vjDispatchErrorObserved=dispatch_error_observed,
                                     actual=actual_live, serviceLog=live_log))
            if not passed:
                failures.append(f'{lane} live res.render callback response differs from Express')
    (args.evidence / 'result.json').write_text(json.dumps(
        dict(passed=not failures, node=node_version, packages=versions,
             lanes=lane_results, casesPerLane=len(expected), liveListener=live_results), indent=2,
    ) + '\n')
    if failures:
        raise AssertionError('\n'.join(failures))
print(f'PASS {len(expected)} application mounting and view cases in source and independent VJP')
