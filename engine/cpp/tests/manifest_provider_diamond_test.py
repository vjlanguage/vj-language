#!/usr/bin/env python3
"""Qualify independent manifest-owned providers on ordinary product commands."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_provider_admissions(events: list[dict], roots: list[Path]) -> None:
    prefix = 'cpp.package.checked-provider.admitted.'
    observed = [event['phase'][len(prefix):] for event in events
                if isinstance(event.get('phase'), str) and event['phase'].startswith(prefix)]
    expected = [hashlib.sha256(str(root.resolve()).encode()).hexdigest() for root in roots]
    if len(observed) != len(expected) or sorted(observed) != sorted(expected):
        raise AssertionError('distinct declared provider identities differ')


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('binary', type=Path)
    parser.add_argument('--evidence', required=True, type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    fixture = evidence / 'fixture'
    fixture.mkdir()
    producer = digest(binary)
    shutil.copy2(binary, evidence / 'producer')
    shutil.copy2(Path(__file__), evidence / 'checker.py')
    environment = {k: v for k, v in os.environ.items() if not k.startswith('VJ_')}
    checker_identity = digest(Path(__file__))
    stdlib = binary.parent.parent / 'cpp-runtime'
    installed = {str(p): digest(p) for p in stdlib.rglob('*') if p.is_file() and p.suffix in {'.vj', '.json', '.vjp', '.vjsi'}}
    (evidence / 'stdlib-inputs.json').write_text(json.dumps(installed, indent=2) + '\n')
    cases: list[dict] = []

    def finish(status: str, failure: str | None = None) -> None:
        (evidence / 'acceptance.json').write_text(json.dumps({
            'status': status, 'failure': failure, 'producerSha256': producer,
            'checkerSha256': checker_identity, 'cases': cases,
            'scope': 'manifest-owned independent providers and shared state; no performance acceptance',
        }, indent=2) + '\n')

    def run(label: str, arguments: list[str], expected: bytes | None = None,
            reject: bool = False, providers: tuple[str, ...] | None = None) -> None:
        command = [str(binary), *arguments]
        trace = evidence / (label + '.trace.jsonl')
        snapshot = evidence / (label + '-inputs')
        inputs = {}
        outputs = {Path(arguments[i + 1]).resolve() for i, arg in enumerate(arguments[:-1]) if arg == '-o'}
        for path in fixture.rglob('*'):
            if path.resolve() not in outputs and path.is_file() and path.suffix in {'.vj', '.json', '.vjp', '.vjsi'}:
                inputs[str(path)] = digest(path)
                dst = snapshot / path.relative_to(fixture)
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, dst)
        record = {'command': command, 'state': 'running', 'producerSha256': producer,
                  'inputSha256': inputs, 'controls': {'VJ_STARTUP_TRACE_FILE': str(trace)}}
        (evidence / (label + '.json')).write_text(json.dumps(record, indent=2) + '\n')
        try:
            process = subprocess.Popen(command, env={**environment, 'VJ_STARTUP_TRACE_FILE': str(trace)},
                                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True)
        except OSError as failure:
            record.update(state='launch-failed', error=str(failure))
            (evidence / (label + '.json')).write_text(json.dumps(record, indent=2) + '\n')
            raise
        try:
            stdout, stderr = process.communicate(timeout=120)
        except subprocess.TimeoutExpired as timeout:
            stdout, stderr = timeout.output or b'', timeout.stderr or b''
            cleanup_incomplete = True
            for sig in (signal.SIGTERM, signal.SIGKILL):
                try:
                    os.killpg(process.pid, sig)
                except ProcessLookupError:
                    pass
                try:
                    stdout, stderr = process.communicate(timeout=5)
                    cleanup_incomplete = False
                    break
                except subprocess.TimeoutExpired as pending:
                    stdout, stderr = pending.output or stdout, pending.stderr or stderr
                    continue
            (evidence / (label + '.stdout')).write_bytes(stdout)
            (evidence / (label + '.stderr')).write_bytes(stderr)
            record.update(state='timeout', exit=process.returncode, cleanupIncomplete=cleanup_incomplete)
            (evidence / (label + '.json')).write_text(json.dumps(record, indent=2) + '\n')
            raise AssertionError(label + ': command watchdog expired')
        result = subprocess.CompletedProcess(command, process.returncode, stdout, stderr)
        (evidence / (label + '.stdout')).write_bytes(result.stdout)
        (evidence / (label + '.stderr')).write_bytes(result.stderr)
        record.update(state='completed', exit=result.returncode)
        (evidence / (label + '.json')).write_text(json.dumps(record, indent=2) + '\n')
        if digest(binary) != producer:
            raise AssertionError('producer changed')
        if digest(Path(__file__)) != checker_identity:
            raise AssertionError('checker changed')
        for name, identity in {**installed, **inputs}.items():
            if not Path(name).is_file() or digest(Path(name)) != identity:
                raise AssertionError('input changed: ' + name)
        if reject:
            diagnostic = (b'Error: package discovery failed: Package discovery could not resolve import: left\n'
                          if label == 'escaped-interface' else
                          b'Error: package typed product publication failed: typed package identity collides across distinct package namespaces\n'
                          if label == 'duplicate-provider-identity' else
                          ('Error: package discovery failed: Declared checked provider rejected before execution: ' + str(fixture / 'left') + '\n').encode())
            if result.returncode != 1 or result.stdout or result.stderr != diagnostic:
                raise AssertionError(label + ': expected before-effects rejection')
        elif result.returncode or result.stderr or (expected is not None and result.stdout != expected):
            raise AssertionError(label + ': invalid exit/output; acquisition retained')
        if providers is not None:
            events = [json.loads(line) for line in trace.read_text().splitlines()]
            roots = [fixture / name for name in providers]
            verify_provider_admissions(events, roots)
        cases.append({'label': label, 'exit': result.returncode, 'expectedRejection': reject})
        finish('running')

    def manifest(folder: str, name: str, entry: str, exports: str,
                 dependencies: dict, checked: bool = False) -> None:
        path = fixture / folder
        path.mkdir()
        value = {'manifestVersion': 1, 'name': name, 'version': '1.0.0', 'entry': entry,
                 'exports': {'.': exports}, 'dependencies': dependencies}
        if checked:
            value['checked'] = {'interface': 'interfaces/provider.vjsi', 'program': 'programs/provider.vjp'}
        (path / 'vj.json').write_text(json.dumps(value) + '\n')

    try:
        manifest('common', 'common', 'state.vj', 'state.vj', {})
        common = fixture / 'common/state.vj'
        common.write_text('import io from "std.io";\n'
                          'func initialize() -> int { io.print("INIT"); return 40; }\n'
                          'mut counter = initialize();\n'
                          'export func next() -> int { counter = counter + 1; return counter; }\n')
        manifest('bridge', 'bridge', 'api.vj', 'api.vj', {'common': {'path': '../common'}})
        (fixture / 'bridge/api.vj').write_text('import common from "common";\nexport func next() -> int { return common.next(); }\n')
        for name in ('left', 'right'):
            manifest(name, name, 'factory.vj', 'api.vj', {('common' if name == 'left' else 'bridge'): {'path': '../common' if name == 'left' else '../bridge'}}, True)
            folder = fixture / name
            (folder / 'interfaces').mkdir()
            (folder / 'programs').mkdir()
            (folder / 'api.vj').write_text('import common from "' + ('common' if name == 'left' else 'bridge') + '";\n'
                                           'export func next() -> int { return common.next(); }\n')
            if name == 'left':
                value = json.loads((folder / 'vj.json').read_text())
                value['exports']['./second'] = 'second.vj'
                (folder / 'vj.json').write_text(json.dumps(value) + '\n')
                (folder / 'second.vj').write_text((folder / 'api.vj').read_text())
            (folder / 'factory.vj').write_text(('import second from "./second.vj";\n' if name == 'left' else '') +
                                               'import api from "./api.vj";\n'
                                               'func main() -> int { return api.next(); }\n')
            run(name + '-program', ['build', '--no-env', str(folder / 'factory.vj'), '--emit', 'program',
                                    '-o', str(folder / 'programs/provider.vjp')])
            run(name + '-interface', ['build', '--no-env', str(folder / 'factory.vj'), '--emit',
                                      'semantic-interface', '-o', str(folder / 'interfaces/provider.vjsi')])
        manifest('app', 'app', 'entry.vj', 'entry.vj',
                 {'left': {'path': '../left'}, 'right': {'path': '../right'},
                  'unused': {'path': '../absent'}})
        entry = fixture / 'app/entry.vj'
        entry.write_text('import left from "left";\nimport right from "right";\n'
                         'import second from "left/second";\nimport io from "std.io";\n'
                         'func main() { let a = left.next(); let b = right.next(); '
                         'let c = second.next(); let d = right.next(); '
                         'if a == 41 && b == 42 && c == 43 && d == 44 { '
                         'io.print("41"); io.print("42"); io.print("43"); io.print("44"); '
                         '} else { io.print("INVALID"); } }\n')
        expected = b'INIT\n41\n42\n43\n44\n'
        # Controls establish each independently produced owner before the shared
        # diamond. They never substitute for the required diamond acceptance.
        for side in ('left', 'right'):
            control = fixture / 'app' / (side + 'Only.vj')
            control.write_text('import service from "' + side + '";\nimport io from "std.io";\n'
                               'func main() { let first = service.next(); let second = service.next(); '
                               'if first == 41 && second == 42 { io.print("VALID"); } else { io.print("INVALID"); } }\n')
            run(side + '-control-source', ['run', '--no-env', str(control)], b'INIT\nVALID\n', providers=(side,))
            for lane, flags in (('program', []), ('aot', ['--aot'])):
                artifact = fixture / 'app' / (side + '-' + lane + '.vjp')
                run(side + '-control-' + lane + '-build', ['build', '--no-env', str(control), '--emit', 'program',
                                                         *flags, '-o', str(artifact)], providers=(side,))
                run(side + '-control-' + lane + '-run', ['run', '--no-env', str(artifact)], b'INIT\nVALID\n', providers=())
        # The producer imports this public subpath but never calls its export.
        # Its executable authority must survive independently of factory reachability.
        control = fixture / 'app/leftSecondOnly.vj'
        control.write_text('import service from "left/second";\nimport io from "std.io";\n'
                           'func main() { let first = service.next(); let second = service.next(); '
                           'if first == 41 && second == 42 { io.print("VALID"); } else { io.print("INVALID"); } }\n')
        run('left-second-source', ['run', '--no-env', str(control)], b'INIT\nVALID\n', providers=('left',))
        for lane, flags in (('program', []), ('aot', ['--aot'])):
            artifact = fixture / 'app' / ('left-second-' + lane + '.vjp')
            run('left-second-' + lane + '-build', ['build', '--no-env', str(control), '--emit', 'program',
                                                *flags, '-o', str(artifact)], providers=('left',))
            run('left-second-' + lane + '-run', ['run', '--no-env', str(artifact)], b'INIT\nVALID\n', providers=())
        run('diamond-source', ['run', '--no-env', str(entry)], expected, providers=('left', 'right'))
        for lane, flags in (('program', []), ('aot', ['--aot'])):
            product = fixture / 'app' / (lane + '.vjp')
            run(lane + '-build', ['build', '--no-env', str(entry), '--emit', 'program', *flags,
                                  '-o', str(product)], providers=('left', 'right'))
            run(lane + '-run', ['run', '--no-env', str(product)], expected, providers=())
        interface = fixture / 'left/interfaces/provider.vjsi'
        saved_interface = interface.read_bytes()
        interface.unlink()
        run('missing-interface', ['run', '--no-env', str(entry)], reject=True)
        interface.write_bytes(saved_interface)
        run('after-missing-interface', ['run', '--no-env', str(entry)], expected, providers=('left', 'right'))
        product = fixture / 'left/programs/provider.vjp'
        saved_product = product.read_bytes()
        product.write_bytes((fixture / 'right/programs/provider.vjp').read_bytes())
        run('foreign-program', ['run', '--no-env', str(entry)], reject=True)
        product.write_bytes(saved_product)
        run('after-foreign-program', ['run', '--no-env', str(entry)], expected, providers=('left', 'right'))
        factory = fixture / 'left/factory.vj'
        saved_factory = factory.read_bytes()
        factory.write_bytes(saved_factory.replace(b'import second from "./second.vj";\n', b''))
        run('incomplete-provider-program', ['build', '--no-env', str(factory), '--emit', 'program', '-o', str(product)])
        run('incomplete-provider-interface', ['build', '--no-env', str(factory), '--emit', 'semantic-interface', '-o', str(interface)])
        run('missing-second-export-owner', ['run', '--no-env', str(entry)], reject=True)
        factory.write_bytes(saved_factory)
        product.write_bytes(saved_product)
        interface.write_bytes(saved_interface)
        run('after-missing-second', ['run', '--no-env', str(entry)], expected, providers=('left', 'right'))
        original = common.read_bytes()
        common.write_bytes(original.replace(b'return 40;', b'return 90;'))
        run('stale-common-source', ['run', '--no-env', str(entry)], reject=True)
        common.write_bytes(original)
        run('after-stale-source', ['run', '--no-env', str(entry)], expected, providers=('left', 'right'))
        common_manifest = fixture / 'common/vj.json'
        saved_manifest = common_manifest.read_bytes()
        value = json.loads(saved_manifest); value['version'] = '2.0.0'
        common_manifest.write_text(json.dumps(value) + '\n')
        run('stale-common-manifest', ['run', '--no-env', str(entry)], reject=True)
        common_manifest.write_bytes(saved_manifest)
        run('after-stale-manifest', ['run', '--no-env', str(entry)], expected, providers=('left', 'right'))
        # Two independent transitive providers deliberately carry byte-identical
        # manifests under distinct roots. Their package namespace is ambiguous;
        # publication must reject the closure before user effects.
        manifest('commonA', 'common', 'api.vj', 'api.vj', {})
        manifest('commonB', 'common', 'api.vj', 'api.vj', {})
        for name, common in (('duplicateLeft', '../commonA'), ('duplicateRight', '../commonB')):
            manifest(name, name, 'api.vj', 'api.vj', {'common': {'path': common}})
            (fixture / name / 'api.vj').write_text(
                'import common from "common";\n'
                'export func value() -> int { return common.value(); }\n')
        (fixture / 'commonA/api.vj').write_text('export func value() -> int { return 1; }\n')
        (fixture / 'commonB/api.vj').write_text('export func value() -> int { return 1; }\n')
        app_manifest = fixture / 'app/vj.json'
        app_value = json.loads(app_manifest.read_text())
        app_value['dependencies'].update({
            'duplicateLeft': {'path': '../duplicateLeft'},
            'duplicateRight': {'path': '../duplicateRight'},
        })
        app_manifest.write_text(json.dumps(app_value) + '\n')
        duplicate_entry = fixture / 'app/duplicateProvider.vj'
        duplicate_entry.write_text(
            'import duplicateLeft from "duplicateLeft";\n'
            'import duplicateRight from "duplicateRight";\n'
            'func main() -> int { return duplicateLeft.value() + duplicateRight.value(); }\n')
        run('duplicate-provider-identity', ['run', '--no-env', str(duplicate_entry)], reject=True)
        left_manifest = fixture / 'left/vj.json'
        saved_left = left_manifest.read_bytes()
        value = json.loads(saved_left); value['checked']['interface'] = '../right/provider.vjsi'
        left_manifest.write_text(json.dumps(value) + '\n')
        run('escaped-interface', ['run', '--no-env', str(entry)], reject=True)
        left_manifest.write_bytes(saved_left)
        run('restored-source', ['run', '--no-env', str(entry)], expected, providers=('left', 'right'))
        finish('passed-scoped')
        print(f'Manifest provider diamond passed: {len(cases)} acquisitions')
    except BaseException as failure:
        finish('failed', str(failure))
        raise


if __name__ == '__main__':
    main()
