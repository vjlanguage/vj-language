"""Compare application mounting and registered view engines against Express."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('runtime', type=Path)
parser.add_argument('--reference', type=Path, required=True)
parser.add_argument('--evidence', type=Path, required=True)
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=True)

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

    environment = dict(os.environ, BOOT_VIEWS_ROOT=str(root), NODE_ENV='production')
    expected = json.loads(subprocess.check_output(
        ['node', str(tests / 'viewsReference.cjs'), str(args.reference.resolve()), str(root)],
        text=True, env=environment, timeout=30,
    ))
    entry = tests / 'viewsService.vj'
    runtime = str(args.runtime.resolve())
    program = root / 'views.vjp'
    for lane, input_path in [('source', entry), ('program', program)]:
        if lane == 'program':
            subprocess.run([runtime, 'build', str(entry), '--no-env', '-o', str(program)], check=True)
        result = subprocess.run(
            [runtime, 'run', str(input_path), '--no-env'],
            env=environment, capture_output=True, text=True, timeout=30,
        )
        (args.evidence / f'{lane}.log').write_text(result.stdout + result.stderr)
        assert result.returncode == 0, result.stderr
        got = result.stdout.splitlines()
        assert got == expected, (got, expected)
    shutil.copyfile(program, args.evidence / 'viewsService.vjp')
    (args.evidence / 'result.json').write_text(json.dumps(
        dict(passed=True, lanes=2, casesPerLane=len(expected), expected=expected), indent=2,
    ) + '\n')
print(f'PASS {len(expected)} application mounting and view cases in source and independent VJP')
