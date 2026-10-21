#!/usr/bin/env python3
"""Qualify numeric conversion through ordinary source, program and AOT commands."""
from __future__ import annotations
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('binary', type=Path)
    parser.add_argument('--evidence', required=True, type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    output = args.evidence.resolve()
    output.mkdir(parents=True, exist_ok=False)
    repository = Path(__file__).resolve().parents[3]
    spec = importlib.util.spec_from_file_location('numeric_acquisition_guard',
        repository / 'scripts/lib/maintenance/with_vj_build_lock.py')
    guard = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = guard
    spec.loader.exec_module(guard)
    producer = digest(binary)
    checker = digest(Path(__file__))
    shutil.copy2(binary, output / 'producer')
    shutil.copy2(Path(__file__), output / 'checker.py')
    environment = {k: v for k, v in os.environ.items() if not k.startswith('VJ_')}
    installed = {str(p): digest(p)
        for tree in [binary.parent.parent / 'stdlib', binary.parent.parent / 'cpp-runtime']
        for p in tree.rglob('*') if p.is_file() and p.suffix in {'.vj', '.json', '.vjp', '.vjsi'}}
    (output / 'stdlib-inputs.json').write_text(json.dumps(installed, indent=2) + '\n')
    results: list[dict] = []

    def finish(status: str, failure: str | None = None) -> None:
        (output / 'acceptance.json').write_text(json.dumps({
            'status': status, 'failure': failure, 'producerSha256': producer,
            'checkerSha256': checker, 'cases': results,
            'scope': 'numeric conversion source/program/AOT equivalence; full replacement incomplete',
        }, indent=2) + '\n')

    cases = {
        'grouped': ('export func calculate(value: int) -> float { return (value + 2); }\n',
            'let value: float = values.calculate(3); if value == 5.0'),
        'captured': ('type Transform = func(int) -> float\n'
            'export func makeTransform(offset: int) -> Transform { return (value: int) => (value + offset); }\n',
            'let transform = values.makeTransform(2); if transform(3) == 5.0'),
        'arrayChildren': ('export func collect(value: int) -> [float] { return [value, value + 1]; }\n',
            'let items = values.collect(3); if items[0] == 3.0 && items[1] == 4.0'),
    }
    try:
        for name, (module, condition) in cases.items():
            folder = output / name
            folder.mkdir()
            (folder / 'vj.json').write_text(json.dumps({'manifestVersion': 1,
                'name': 'numeric-' + name, 'version': '1.0.0', 'entry': 'entry.vj',
                'exports': {'.': 'entry.vj'}, 'dependencies': {}}) + '\n')
            (folder / 'module.vj').write_text(module)
            entry = folder / 'entry.vj'
            entry.write_text('import values from "./module.vj";\n'
                'import { writeStdout } from "intrinsic.io";\nfunc main() -> int { ' + condition +
                ' { writeStdout("CONVERSION_PASS\\n"); return 0; } return 1; }\n')
            source_inputs = {str(p): digest(p) for p in [entry, folder / 'module.vj', folder / 'vj.json']}
            commands = [('source', ['run', '--no-env', str(entry)])]
            for lane in ['program', 'aot']:
                product = folder / (lane + '.vjp')
                commands.append((lane + '-build', ['build', '--no-env', str(entry), '--emit',
                    'program', *(['--aot'] if lane == 'aot' else []), '-o', str(product)]))
                commands.append((lane + '-run', ['run', '--no-env', str(product)]))
            for label, arguments in commands:
                command = [str(binary), *arguments]
                trace = folder / (label + '.trace.jsonl')
                record = {'command': command, 'state': 'launching', 'producerSha256': producer,
                    'sourceSha256': source_inputs, 'trace': str(trace)}
                record_path = folder / (label + '.json')
                record_path.write_text(json.dumps(record, indent=2) + '\n')
                process = None
                stdout, stderr = b'', b''
                try:
                    process = subprocess.Popen(command, env={**environment, 'VJ_STARTUP_TRACE_FILE': str(trace)},
                        stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True)
                    record.update(state='running', pid=process.pid)
                    record_path.write_text(json.dumps(record, indent=2) + '\n')
                    try:
                        stdout, stderr = process.communicate(timeout=120)
                    except subprocess.TimeoutExpired as failure:
                        stdout, stderr = failure.output or b'', failure.stderr or b''
                        record.update(state='timed-out', failure=repr(failure))
                        raise
                    record.update(state='completed', exit=process.returncode)
                except BaseException as failure:
                    record.setdefault('failure', repr(failure))
                    if record['state'] != 'timed-out':
                        record['state'] = 'failed'
                    raise
                finally:
                    try:
                        if process is not None:
                            guard.retire(process)
                            record['processGroupExited'] = not guard.group_alive(process.pid, 1)
                            record['exit'] = process.returncode
                    finally:
                        (folder / (label + '.stdout')).write_bytes(stdout)
                        (folder / (label + '.stderr')).write_bytes(stderr)
                        record_path.write_text(json.dumps(record, indent=2) + '\n')
                if record['exit'] != 0 or stderr or not record['processGroupExited']:
                    raise AssertionError(name + '/' + label + ': command failed')
                if label.endswith('-build'):
                    product = Path(arguments[-1])
                    if stdout != ('=== Build Succeeded ===\n  Checked program: ' + str(product) + '\n').encode():
                        raise AssertionError('invalid build output')
                    record['artifactSha256'] = digest(product)
                else:
                    if stdout != b'CONVERSION_PASS\n':
                        raise AssertionError(name + '/' + label + ': wrong conversion result')
                if label.endswith('-run'):
                    product = Path(arguments[-1])
                    if digest(product) != results[-1]['artifactSha256']:
                        raise AssertionError('artifact changed')
                    phases = {json.loads(line).get('phase') for line in trace.read_text().splitlines()}
                    if not {'artifact.file-read.digest', 'artifact.load'} <= phases:
                        raise AssertionError('artifact load proof missing')
                    if any(isinstance(p, str) and p.startswith(('source.', 'cpp.lower', 'cpp.semantic-',
                            'cpp.source-construction.', 'cpp.checked-program-lowering')) for p in phases):
                        raise AssertionError('artifact re-entered source compilation')
                    if label == 'aot-run' and 'artifact.native-image-decode' not in phases:
                        raise AssertionError('AOT native restore proof missing')
                for path, identity in {**source_inputs, **installed}.items():
                    if digest(Path(path)) != identity:
                        raise AssertionError('input changed: ' + path)
                if digest(binary) != producer or digest(Path(__file__)) != checker:
                    raise AssertionError('producer/checker changed')
                record.update(case=name, label=label)
                record_path.write_text(json.dumps(record, indent=2) + '\n')
                results.append(record)
                finish('running')
        finish('passed-scoped')
        print('NUMERIC_ARTIFACT_CONVERSION_PASS')
    except BaseException as failure:
        finish('failed', repr(failure))
        raise


if __name__ == '__main__':
    main()
