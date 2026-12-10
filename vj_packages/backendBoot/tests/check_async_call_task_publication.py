"""Verify that async calls publish a pending Task before their first await settles."""
import argparse
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[3]
TESTS = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('runtime', type=Path)
parser.add_argument('--evidence', type=Path, required=True)
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=True)

runtime = args.runtime.resolve()
entry = TESTS / 'taskReadinessDirectIntrinsicAwaitProbe.vj'
program = args.evidence / 'taskReadinessDirectIntrinsicAwaitProbe.vjp'
environment = dict(os.environ)

node_version = subprocess.check_output(['node', '--version'], text=True).strip()
node_reference = subprocess.run(
    ['node', '--input-type=module', '-e', """
let settled = false;
const pending = (async () => {
  await new Promise(resolve => setTimeout(resolve, 80));
  settled = true;
  return 'ready';
})();
console.log(`beforeAwait=${settled ? 'ready' : 'pending'}`);
await pending;
console.log(`afterAwait=${settled ? 'ready' : 'pending'}`);
"""], capture_output=True, text=True, env=environment, timeout=10,
)
(args.evidence / 'node-reference.log').write_text(
    node_reference.stdout + node_reference.stderr)
if node_version != 'v26.13.0' or node_reference.returncode or node_reference.stdout.splitlines() != [
        'beforeAwait=pending', 'afterAwait=ready'
]:
    raise RuntimeError(f'Node async-call reference mismatch: {node_version} / {node_reference.stdout!r}')

build = subprocess.run(
    [str(runtime), 'build', str(entry), '--no-env', '-o', str(program)],
    capture_output=True, text=True, env=environment, cwd=ROOT, timeout=60,
)
(args.evidence / 'vjp-build.log').write_text(build.stdout + build.stderr)
if build.returncode:
    raise RuntimeError(f'VJP build exited {build.returncode}')

lanes = []
for name, input_path in (('source', entry), ('vjp', program)):
    result = subprocess.run(
        [str(runtime), 'run', str(input_path), '--no-env'],
        capture_output=True, text=True, env=environment, cwd=ROOT, timeout=10,
    )
    (args.evidence / f'{name}.log').write_text(result.stdout + result.stderr)
    lanes.append({
        'lane': name,
        'exitCode': result.returncode,
        'stdout': result.stdout,
        'stderr': result.stderr,
    })

failures = []
for lane in lanes:
    lines = lane['stdout'].splitlines()
    if lane['exitCode'] or 'beforeAwait=pending' not in lines or 'afterAwait=ready' not in lines:
        failures.append(f"{lane['lane']} did not publish a pending Task before its await")
result = {
    'passed': not failures,
    'node': node_version,
    'nodeReference': node_reference.stdout.splitlines(),
    'lanes': lanes,
    'failures': failures,
}
(args.evidence / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
if failures:
    raise SystemExit('\n'.join(failures))
print('PASS async calls return pending Tasks in source and VJP')
