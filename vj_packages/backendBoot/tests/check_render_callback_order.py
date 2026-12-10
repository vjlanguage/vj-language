"""Compare backendBoot app.render callback ordering with pinned Express."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
TESTS = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('runtime', type=Path)
parser.add_argument('--reference', type=Path, required=True)
parser.add_argument('--evidence', type=Path, required=True)
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=True)

reference_root = args.reference.resolve()
if not (reference_root / 'express' / 'package.json').is_file():
    reference_root = reference_root / 'node_modules'
packages = {
    name: json.loads((reference_root / name / 'package.json').read_text())['version']
    for name in ('express', 'router', 'path-to-regexp', 'body-parser', 'finalhandler', 'iconv-lite')
}
expected_packages = {
    'express': '5.3.0',
    'router': '2.3.0',
    'path-to-regexp': '8.4.2',
    'body-parser': '2.4.0',
    'finalhandler': '2.1.1',
    'iconv-lite': '0.7.3',
}
node_version = subprocess.check_output(['node', '--version'], text=True).strip()
if node_version != 'v26.13.0' or packages != expected_packages:
    raise RuntimeError(f'expected Node v26.13.0 and pinned packages; got {node_version} / {packages}')

with tempfile.TemporaryDirectory(prefix='backend-render-callback-order-') as directory:
    views_root = Path(directory)
    (views_root / 'hello.txt').write_text('hello')
    environment = dict(os.environ, BOOT_VIEWS_ROOT=str(views_root), NODE_ENV='production')
    reference_process = subprocess.run(
        ['node', str(TESTS / 'renderCallbackOrderReference.cjs'), str(reference_root), str(views_root)],
        capture_output=True, text=True, env=environment, timeout=20,
    )
    (args.evidence / 'express-reference.log').write_text(
        reference_process.stdout + reference_process.stderr)
    if reference_process.returncode:
        raise RuntimeError(f'Express reference exited {reference_process.returncode}')
    reference = json.loads(reference_process.stdout.splitlines()[-1])
    (args.evidence / 'express-reference.json').write_text(json.dumps(
        {'node': node_version, 'packages': packages, 'result': reference}, indent=2) + '\n')

    entry = TESTS / 'renderCallbackOrderContract.vj'
    runtime = args.runtime.resolve()
    program = args.evidence / 'renderCallbackOrderContract.vjp'
    build = subprocess.run([str(runtime), 'build', str(entry), '--no-env', '-o', str(program)],
                           capture_output=True, text=True, env=environment, timeout=60)
    (args.evidence / 'vjp-build.log').write_text(build.stdout + build.stderr)
    if build.returncode:
        raise RuntimeError(f'VJP build exited {build.returncode}')

    lanes = []
    for name, input_path in (('source', entry), ('vjp', program)):
        result = subprocess.run([str(runtime), 'run', str(input_path), '--no-env'],
                                capture_output=True, text=True, env=environment, timeout=30,
                                cwd=ROOT)
        (args.evidence / f'{name}.log').write_text(result.stdout + result.stderr)
        values = {}
        for line in result.stdout.splitlines():
            if line.startswith('order='):
                values['order'] = line.removeprefix('order=')
            elif line.startswith('renderCallElapsedMs='):
                values['renderCallElapsedMs'] = float(line.removeprefix('renderCallElapsedMs='))
            elif line.startswith('callbackAfterReturn='):
                values['callbackAfterReturn'] = line.removeprefix('callbackAfterReturn=') == 'true'
        lanes.append({'lane': name, 'exitCode': result.returncode, 'result': values,
                      'stdout': result.stdout, 'stderr': result.stderr})

expected = {'order': 'callback,marker', 'callbackAfterReturn': True}
failures = []
if (reference['order'] != ['callback', 'marker'] or not reference['callbackAfterReturn'] or
        reference['renderCallElapsedMs'] >= 40):
    failures.append('pinned Express reference did not produce the expected asynchronous order')
for lane in lanes:
    contract = {key: lane['result'].get(key) for key in expected}
    if (lane['exitCode'] != 0 or contract != expected or
            lane['result'].get('renderCallElapsedMs') is None or
            lane['result']['renderCallElapsedMs'] >= 40):
        failures.append(f"{lane['lane']} differs from the Express callback contract")
result = {'passed': not failures, 'node': node_version, 'packages': packages,
          'express': reference, 'expectedVj': expected, 'lanes': lanes, 'failures': failures}
(args.evidence / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
if failures:
    raise SystemExit('\n'.join(failures))
print('PASS app.render callback order matches pinned Express in source and VJP')
