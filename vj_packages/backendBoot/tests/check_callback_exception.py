"""Compare render callback throws with pinned Express over a real TCP listener."""

import argparse
from contextlib import contextmanager
import http.client
import json
import os
from pathlib import Path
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

EXPECTED_MESSAGE = 'response render callback failure'
EXPECTED_ORIGIN = 'uncaughtException'
EXPECTED_ORDER_MESSAGE = 'nextTick ordering failure'
EXPECTED_TICK_ORDER = 'A,first,second,B,wait'
EXPECTED_BODY = b'callback-sent'
EXPECTED_ENGINE_ERROR_BODY = b'engine-error:engine failed:undefined'
EXPECTED_MISSING_VIEW_BODY = b'missing-html:undefined'


def normalize_raw_response(raw):
    head, separator, body = raw.partition(b'\r\n\r\n')
    assert separator, raw
    lines = head.split(b'\r\n')
    status_line = lines[0].decode('latin1')
    status = int(lines[0].split(b' ')[1])
    headers = []
    for line in lines[1:]:
        name, delimiter, value = line.partition(b':')
        if delimiter and name.lower() == b'date':
            line = name + b': <dynamic>'
        headers.append(line.decode('latin1'))
    return dict(status=status, statusLine=status_line, headers=headers,
                bodyHex=body.hex(), bodyUtf8=body.decode('utf8', errors='replace'), rawHex=raw.hex())


def get_state(port):
    connection = http.client.HTTPConnection('127.0.0.1', port, timeout=3)
    try:
        connection.request('GET', '/callback-state', headers={'Connection': 'close'})
        response = connection.getresponse()
        body = response.read()
        return json.loads(body)
    finally:
        connection.close()


def raw_request(port, pathname):
    with socket.create_connection(('127.0.0.1', port), timeout=3) as connection:
        connection.settimeout(4)
        request = (f'GET {pathname} HTTP/1.1\r\nHost: localhost\r\n'
                   'Connection: close\r\n\r\n').encode('ascii')
        connection.sendall(request)
        received = bytearray()
        while True:
            try:
                block = connection.recv(4096)
            except (ConnectionResetError, TimeoutError) as error:
                raise AssertionError(f'TCP response did not close cleanly: {error}') from error
            if not block:
                break
            received.extend(block)
    return bytes(received)


@contextmanager
def live_server(command, environment, port, log_path):
    with log_path.open('w') as log:
        process = subprocess.Popen(command, env={**environment, 'VJ_CALLBACK_EXCEPTION_PORT': str(port)},
                                   stdout=log, stderr=subprocess.STDOUT)
        try:
            deadline = time.monotonic() + 12
            while True:
                try:
                    with socket.create_connection(('127.0.0.1', port), timeout=0.2):
                        break
                except OSError:
                    assert process.poll() is None and time.monotonic() < deadline, log_path.read_text()
                    time.sleep(0.025)
            yield process
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


reference_root = args.reference
if not (reference_root / 'express' / 'package.json').is_file():
    reference_root = reference_root / 'node_modules'
versions = {
    name: json.loads((reference_root / name / 'package.json').read_text())['version']
    for name in ('express', 'router', 'path-to-regexp', 'body-parser', 'finalhandler', 'iconv-lite')
}
expected_versions = {
    'express': '5.3.0', 'router': '2.3.0', 'path-to-regexp': '8.4.2',
    'body-parser': '2.4.0', 'finalhandler': '2.1.1', 'iconv-lite': '0.7.3',
}
node_version = subprocess.check_output(['node', '--version'], text=True).strip()
if versions != expected_versions or node_version != 'v26.13.0':
    raise RuntimeError(f'callback oracle requires Node v26.13.0 and pinned package versions; got {node_version} / {versions}')

tests = Path(__file__).resolve().parent
fixture = tests / 'callbackExceptionLiveService.vj'
reference_script = tests / 'callbackExceptionReference.cjs'
missing_view_fixture = tests / 'callbackMissingViewBoundary.vj'
missing_view_reference = tests / 'callbackMissingViewReference.cjs'
runtime = str(args.runtime.resolve())
results = []
failures = []
with tempfile.TemporaryDirectory(prefix='backend-callback-exception-') as directory:
    root = Path(directory)
    (root / 'hello.txt').write_text('hello')
    (root / 'reject.txt').write_text('unused engine-error fixture')
    environment = dict(os.environ, BOOT_VIEWS_ROOT=str(root), NODE_ENV='production')
    reference_run = subprocess.run(
        ['node', str(reference_script), str(reference_root.resolve()), str(root)],
        env=environment, capture_output=True, text=True, timeout=20,
    )
    (args.evidence / 'express-reference.log').write_text(reference_run.stdout + reference_run.stderr)
    if reference_run.returncode != 0:
        raise RuntimeError(f'Express reference failed: {reference_run.stderr}')
    reference = json.loads(reference_run.stdout.splitlines()[-1])
    if reference['node'] != node_version or reference['express'] != expected_versions['express']:
        raise RuntimeError(f'Express reference metadata changed: {reference}')
    missing_view_run = subprocess.run(
        ['node', str(missing_view_reference), str(reference_root.resolve()), str(root / 'views')],
        env=environment, capture_output=True, text=True, timeout=10,
    )
    (args.evidence / 'express-missing-view-callback.log').write_text(
        missing_view_run.stdout + missing_view_run.stderr)
    if missing_view_run.returncode != 0:
        raise RuntimeError(f'Express missing-view callback probe failed: {missing_view_run.stderr}')
    missing_view_node = json.loads(missing_view_run.stdout.splitlines()[-1])
    expected_missing_view = {
        'callbackInvoked': True,
        'caughtSynchronously': True,
        'callbackAfterReturn': False,
        'caughtValue': 'missing-view-callback-sentinel',
        'callbackHtmlType': 'undefined',
    }
    if any(missing_view_node.get(key) != value for key, value in expected_missing_view.items()):
        raise AssertionError(f'Express missing-view callback boundary changed: {missing_view_node}')
    (args.evidence / 'express-missing-view-callback.json').write_text(
        json.dumps(missing_view_node, indent=2) + '\n')
    express_response = normalize_raw_response(bytes.fromhex(reference['responseHex']))
    express_cached_response = normalize_raw_response(bytes.fromhex(reference['cachedResponseHex']))
    express_missing_view_response = normalize_raw_response(bytes.fromhex(reference['missingViewResponseHex']))
    express_engine_error_response = normalize_raw_response(bytes.fromhex(reference['engineErrorResponseHex']))
    express_state = reference['state']
    expected_events = [
        {'message': EXPECTED_ORDER_MESSAGE, 'origin': EXPECTED_ORIGIN},
        {'message': EXPECTED_MESSAGE, 'origin': EXPECTED_ORIGIN},
    ]
    if (express_state.get('events') != expected_events
            or express_state.get('requestErrorCount') != 0
            or express_state.get('tickOrder') != EXPECTED_TICK_ORDER
            or express_state.get('callbackListenerOrder') != 'first,second'
            or express_state.get('callbackSecondOrigin') != EXPECTED_ORIGIN
            or express_state.get('asyncEngineOrder') != ['callback', 'marker']
            or express_state.get('asyncCachedEngineOrder') != ['callback', 'marker']
            or express_state.get('engineErrorCallbackCount') != 1
            or express_state.get('engineErrorValue') != 'engine failed'
            or express_state.get('engineErrorHtmlType') != 'undefined'
            or express_state.get('asyncEngineErrorOrder') != ['callback', 'marker']):
        raise AssertionError(f'Node/Express uncaughtException contract changed: {express_state}')
    if express_response['status'] != 425 or bytes.fromhex(express_response['bodyHex']) != EXPECTED_BODY:
        raise AssertionError(f'Node/Express already-sent response changed: {express_response}')
    if (express_cached_response['status'] != 200
            or bytes.fromhex(express_cached_response['bodyHex']) != b'cached-callback'):
        raise AssertionError(f'Node/Express cached-render callback response changed: {express_cached_response}')
    if (express_missing_view_response['status'] != 422
            or bytes.fromhex(express_missing_view_response['bodyHex']) != EXPECTED_MISSING_VIEW_BODY):
        raise AssertionError(f'Node/Express missing-view response changed: {express_missing_view_response}')
    if (express_engine_error_response['status'] != 424
            or bytes.fromhex(express_engine_error_response['bodyHex']) != EXPECTED_ENGINE_ERROR_BODY):
        raise AssertionError(f'Node/Express engine-error callback response changed: {express_engine_error_response}')
    (args.evidence / 'express-reference.json').write_text(json.dumps(
        dict(node=node_version, packages=versions, response=express_response,
             cachedResponse=express_cached_response,
             missingViewResponse=express_missing_view_response,
             engineErrorResponse=express_engine_error_response, state=express_state), indent=2,
    ) + '\n')

    missing_view_program = args.evidence / 'callbackMissingViewBoundary.vjp'
    missing_view_build = subprocess.run(
        [runtime, 'build', str(missing_view_fixture), '--no-env', '-o', str(missing_view_program)],
        env=environment, capture_output=True, text=True, timeout=60,
    )
    (args.evidence / 'missing-view-vjp-build.log').write_text(
        missing_view_build.stdout + missing_view_build.stderr)
    if missing_view_build.returncode != 0:
        raise RuntimeError(f'missing-view callback VJP build failed: {missing_view_build.stderr}')

    expected_vj_missing_view = {
        **expected_missing_view,
        'callbackAfterReturn': False,
        'uncaughtCount': 0,
    }
    for lane, input_path in [('source', missing_view_fixture), ('vjp', missing_view_program)]:
        missing_run = subprocess.run(
            [runtime, 'run', str(input_path), '--no-env'],
            env={**environment, 'BOOT_VIEWS_ROOT': str(root / 'views')},
            capture_output=True, text=True, timeout=30,
        )
        (args.evidence / f'missing-view-{lane}.log').write_text(
            missing_run.stdout + missing_run.stderr)
        if missing_run.returncode != 0:
            raise RuntimeError(f'missing-view callback {lane} run failed: {missing_run.stderr}')
        actual_missing_view = json.loads(missing_run.stdout.splitlines()[-1])
        if actual_missing_view != expected_vj_missing_view:
            raise AssertionError(
                f'{lane} missing-view callback boundary differs from Express: {actual_missing_view}')
        results.append(dict(lane=f'missing-view-{lane}', passed=True,
                            state=actual_missing_view, expectedState=expected_vj_missing_view))

    program = args.evidence / 'callbackExceptionLiveService.vjp'
    build = subprocess.run([runtime, 'build', str(fixture), '--no-env', '-o', str(program)],
                           env=environment, capture_output=True, text=True, timeout=60)
    (args.evidence / 'vjp-build.log').write_text(build.stdout + build.stderr)
    if build.returncode != 0:
        raise RuntimeError(f'live callback consumer VJP build failed: {build.stderr}')

    for lane, input_path in [('source', fixture), ('vjp', program)]:
        with socket.socket() as lease:
            lease.bind(('127.0.0.1', 0))
            port = lease.getsockname()[1]
        command = [runtime, 'run', str(input_path), '--no-env']
        try:
            with live_server(command, environment, port, args.evidence / f'{lane}.log') as process:
                actual_raw = raw_request(port, '/callback-throws-after-send')
                actual_cached_raw = raw_request(port, '/callback-cached-order')
                actual_missing_view_raw = raw_request(port, '/callback-missing-view')
                actual_engine_error_raw = raw_request(port, '/callback-engine-error')
                deadline = time.monotonic() + 4
                actual_state = None
                while time.monotonic() < deadline:
                    if process.poll() is not None:
                        break
                    try:
                        actual_state = get_state(port)
                    except (OSError, http.client.HTTPException, json.JSONDecodeError):
                        time.sleep(0.05)
                        continue
                    if actual_state and actual_state.get('callbackEventCount', 0) >= 1:
                        break
                    time.sleep(0.05)
                service_log = (args.evidence / f'{lane}.log').read_text()
        except AssertionError as error:
            results.append(dict(lane=lane, passed=False, error=str(error)))
            failures.append(f'{lane} live callback consumer did not start')
            continue

        actual_response = normalize_raw_response(actual_raw)
        expected_state = {
            'orderingEventCount': 1,
            'tickOrder': EXPECTED_TICK_ORDER,
            'waitFailurePreserved': True,
            'callbackEventCount': 1,
            'callbackMessage': EXPECTED_MESSAGE,
            'callbackOrigin': EXPECTED_ORIGIN,
            'callbackListenerOrder': 'first,second',
            'callbackSecondOrigin': EXPECTED_ORIGIN,
            'asyncEngineOrder': 'callback,marker,',
            'asyncEngineErrorOrder': 'callback,marker,',
            'asyncCachedEngineOrder': 'callback,marker,',
            'engineErrorCallbackCount': 1,
            'engineErrorValue': 'engine failed',
            'engineErrorHtmlType': 'undefined',
            'requestErrorCount': 0,
        }
        state_is_expected = actual_state == expected_state
        def response_matches(actual, expected):
            return (actual['status'] == expected['status']
                    and actual['statusLine'].split(' ', 2)[2:] == expected['statusLine'].split(' ', 2)[2:]
                    and actual['headers'] == expected['headers']
                    and actual['bodyHex'] == expected['bodyHex'])

        response_matches_main = response_matches(actual_response, express_response)
        actual_cached_response = normalize_raw_response(actual_cached_raw)
        response_matches_cached = response_matches(actual_cached_response, express_cached_response)
        response_matches_missing_view = response_matches(
            normalize_raw_response(actual_missing_view_raw), express_missing_view_response)
        response_matches_engine_error = response_matches(
            normalize_raw_response(actual_engine_error_raw), express_engine_error_response)
        event_lines = [line for line in service_log.splitlines()
                       if line.startswith('uncaught-event:') and EXPECTED_MESSAGE in line]
        request_error_lines = [line for line in service_log.splitlines()
                               if line.startswith('request-error-middleware:')]
        wait_failure_lines = [line for line in service_log.splitlines()
                              if line == 'nextTickAndWait:task-rejection-preserved']
        tick_order_lines = [line for line in service_log.splitlines()
                            if line == 'nextTick-order:' + EXPECTED_TICK_ORDER]
        passed = (state_is_expected and response_matches_main and response_matches_cached
                  and response_matches_missing_view
                  and response_matches_engine_error and len(event_lines) == 2
                  and len(wait_failure_lines) == 1 and len(tick_order_lines) == 1
                  and not request_error_lines)
        results.append(dict(lane=lane, passed=passed, state=actual_state,
                            response=actual_response, expressResponse=express_response,
                            cachedResponse=actual_cached_response,
                            expressCachedResponse=express_cached_response,
                            missingViewResponse=normalize_raw_response(actual_missing_view_raw),
                            expressMissingViewResponse=express_missing_view_response,
                            engineErrorResponse=normalize_raw_response(actual_engine_error_raw),
                            expressEngineErrorResponse=express_engine_error_response,
                            uncaughtEventLines=event_lines, requestErrorLines=request_error_lines,
                            waitFailureLines=wait_failure_lines, tickOrderLines=tick_order_lines,
                            expectedState=expected_state, serviceLog=service_log))
        if not passed:
            failures.append(f'{lane} callback exception event, request task, or TCP response differs from Express')

(args.evidence / 'result.json').write_text(json.dumps(
    dict(passed=not failures, node=node_version, packages=versions,
         expressResponse=express_response, expressState=express_state, lanes=results), indent=2,
) + '\n')
if failures:
    raise AssertionError('\n'.join(failures))
print('PASS callback exception boundary in source and VJP over TCP')
