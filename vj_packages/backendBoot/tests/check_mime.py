"""Compare every pinned MIME extension and declared charset in source and VJP."""
import argparse
import json
import os
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('runtime', type=Path)
    parser.add_argument('--reference', type=Path, required=True)
    parser.add_argument('--evidence', type=Path, required=True)
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=True)
    oracle_script = """
const load=require('node:module').createRequire(require('node:path').resolve(process.argv[1],'package.json'));
const mime=load('mime-types'),db=load('mime-db');
const entries=Object.keys(mime.types).sort().map(key=>[key,mime.lookup(key)]);
const charsets=Object.entries(db).filter(([,value])=>value.charset).sort(([a],[b])=>a<b?-1:a>b?1:0).map(([key])=>[key,mime.charset(key)]);
console.log(JSON.stringify({versions:{mimeTypes:load('mime-types/package.json').version,mimeDb:load('mime-db/package.json').version},entries,charsets}));
"""
    oracle = json.loads(subprocess.check_output(['node', '-e', oracle_script, str(args.reference.resolve())], text=True, timeout=15))
    (args.evidence / 'oracle.json').write_text(json.dumps(oracle, indent=2) + '\n')
    inputs = {'extensions': [key for key, _ in oracle['entries']], 'charsets': [key for key, _ in oracle['charsets']]}
    expected = [f'{key}:{value}' for key, value in oracle['entries'] + oracle['charsets']]
    runtime = str(args.runtime.resolve())
    source = Path(__file__).with_name('mimeExecution.vj').resolve()
    program = args.evidence.resolve() / 'mimeExecution.vjp'
    environment = dict(os.environ, MIME_INPUTS=json.dumps(inputs))
    for lane, entry in [('source', source), ('program', program)]:
        if lane == 'program':
            subprocess.run([runtime, 'build', str(source), '--no-env', '-o', str(program)], check=True, timeout=30)
        result = subprocess.run([runtime, 'run', str(entry), '--no-env'], env=environment, capture_output=True, text=True, timeout=30)
        (args.evidence / f'{lane}.log').write_text(result.stdout + result.stderr)
        assert result.returncode == 0, result.stderr
        assert result.stdout.splitlines() == expected, f'{lane} MIME lookup or charset mismatch'
    (args.evidence / 'result.json').write_text(json.dumps({'passed': True, 'casesPerLane': len(expected), 'lanes': 2, 'versions': oracle['versions']}, indent=2) + '\n')
    print(f'PASS {len(expected)} MIME lookups/charsets in source and VJP')


if __name__ == '__main__':
    main()
