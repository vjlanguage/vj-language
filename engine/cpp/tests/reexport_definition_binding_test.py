#!/usr/bin/env python3
"""Qualify public re-export definition binding, effects, and overload access."""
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
    parser.add_argument('--variant', choices=('named','renamed','transitive','effects','overloaded','reserved','localNamed','privateOverload','privateFirst'), default='named')
    parser.add_argument('--scope-access', action='store_true')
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
    installed = {str(p): digest(p) for tree in (stdlib, binary.parent.parent / 'stdlib') for p in tree.rglob('*') if p.is_file() and p.suffix in {'.vj', '.json', '.vjp', '.vjsi'}}
    (evidence / 'stdlib-inputs.json').write_text(json.dumps(installed, indent=2) + '\n')
    cases: list[dict] = []

    def finish(status: str, failure: str | None = None) -> None:
        (evidence / 'acceptance.json').write_text(json.dumps({
            'status': status, 'failure': failure, 'producerSha256': producer,
            'checkerSha256': checker_identity, 'cases': cases,
            'scope': 'public re-export definition binding and initialization; no performance acceptance',
            'variant': args.variant, 'scopeAccess': args.scope_access,
        }, indent=2) + '\n')

    def run(label: str, arguments: list[str], expected: bytes | None = None,
            reject: bool = False, private_rejection: bool = False, providers: tuple[str, ...] | None = None) -> None:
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
        if private_rejection:
            if (result.returncode != 1 or result.stdout or b'No matching function overload' not in result.stderr
                    or str(fixture / 'app/entry.vj').encode() not in result.stderr):
                raise AssertionError(label + ': private overload was not rejected before effects')
        elif reject:
            if (result.returncode != 1 or result.stdout or b'absentName' not in result.stderr
                    or b'undefined' not in result.stderr.lower()
                    or str(fixture / 'service/module.vj').encode() not in result.stderr):
                raise AssertionError(label + ': missing before-effects semantic rejection')
        elif result.returncode or result.stderr or (expected is not None and result.stdout != expected):
            raise AssertionError(label + ': invalid exit/output; acquisition retained')
        if providers is not None:
            events = [json.loads(line) for line in trace.read_text().splitlines()]
            roots = [fixture / name for name in providers]
            verify_provider_admissions(events, roots)
        cases.append({'label': label, 'exit': result.returncode, 'expectedRejection': reject or private_rejection})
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
        manifest('service', 'service', 'factory.vj', 'facade.vj', {})
        service = fixture / 'service'
        (service / 'interfaces').mkdir()
        (service / 'programs').mkdir()
        (service / 'module.vj').write_text('import io from "std.io";\n'
            'func initialize() -> int { io.print("PROVIDER"); return 2; }\n'
            'let state = initialize();\nexport func value() -> int { return state; }\n')
        public_name = 'value' if args.variant == 'named' else 'publicValue'
        if args.variant in ('transitive', 'effects'):
            (service / 'forward.vj').write_text('export { value as middleValue } from "./module.vj";\n')
            facade = 'export { middleValue as publicValue } from "./forward.vj";\n'
        elif args.variant in ('renamed','overloaded','reserved','localNamed','privateOverload','privateFirst'):
            facade = 'export { value as publicValue } from "./module.vj";\n'
        else:
            facade = 'export { value } from "./module.vj";\n'
        if args.variant == 'effects':
            (service / 'facadeEffect.vj').write_text('import io from "std.io";\n'
                'func initialize() -> int { io.print("FACADE"); return 9; }\nlet initialized = initialize();\n')
            facade = 'import facadeEffect from "./facadeEffect.vj";\n' + facade
        (service / 'facade.vj').write_text(facade)
        if args.variant == 'reserved':
            (service / 'module.vj').write_text('export { len as value } from \"std.string\";\n')
        (service / 'dormant.vj').write_text('import io from "std.io";\n'
            'func initialize() -> int { io.print("DORMANT"); return 7; }\n'
            'let state = initialize();\nexport func value() -> int { return state; }\n')
        if args.variant == 'overloaded':
            with (service / 'module.vj').open('a') as output:
                output.write('export func value(extra: int) -> int { return state + extra; }\n')
        if args.variant == 'localNamed':
            module = service / 'module.vj'
            module.write_text(module.read_text().replace('export func value()', 'func value()') +
                'func value(extra: int) -> int { return state + extra; }\nexport { value };\n')
        if args.variant == 'privateOverload':
            with (service / 'module.vj').open('a') as output:
                output.write('func value(extra: int) -> int { return state + extra; }\n')
        if args.variant == 'privateFirst':
            module = service / 'module.vj'
            module.write_text(module.read_text().replace('export func value() -> int { return state; }',
                'func value(extra: int) -> int { return state + extra; }\n'
                'export func value() -> int { return state; }'))
        (service / 'factory.vj').write_text('import dormant from "./dormant.vj";\nimport service from "./facade.vj";\n'
            'func main() -> int { return service.' + public_name + '(); }\n')
        if args.variant == 'reserved':
            factory = service / 'factory.vj'
            factory.write_text(factory.read_text().replace('service.publicValue()', 'service.publicValue(\"ab\")'))
        manifest('app', 'app', 'entry.vj', 'entry.vj', {'service': {'path': '../service'}})
        app = fixture / 'app'
        (app / 'localFirst.vj').write_text('import io from "std.io";\n'
            'func initialize() -> int { io.print("LOCAL"); return 1; }\n'
            'let state = initialize();\nexport func value() -> int { return state; }\n')
        entry = app / 'entry.vj'
        entry.write_text('import local from "./localFirst.vj";\nimport service from "service";\n'
            'import io from "std.io";\nfunc main() { '
            'if local.value() == 1 && service.' + public_name + '() == 2 { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.variant in ('overloaded', 'localNamed'):
            entry.write_text(entry.read_text().replace('service.publicValue() == 2', 'service.publicValue() == 2 && service.publicValue(3) == 5'))
        if args.variant == 'reserved':
            entry.write_text(entry.read_text().replace('service.publicValue()', 'service.publicValue(\"ab\")'))
        if args.scope_access:
            factory = service / 'factory.vj'
            factory.write_text(factory.read_text().replace('service.', 'service::'))
            entry.write_text(entry.read_text().replace('service.', 'service::'))
        expected = b'LOCAL\nFACADE\nPROVIDER\nDONE\n' if args.variant=='effects' else b'LOCAL\nPROVIDER\nDONE\n'
        if args.variant == 'reserved':
            expected = b'LOCAL\nDONE\n'
        run('source-order-control', ['run', '--no-env', str(entry)], expected, providers=())
        value = json.loads((service / 'vj.json').read_text())
        value['checked'] = {'interface': 'interfaces/provider.vjsi', 'program': 'programs/provider.vjp'}
        (service / 'vj.json').write_text(json.dumps(value) + '\n')
        run('provider-program', ['build', '--no-env', str(service / 'factory.vj'), '--emit', 'program',
            '-o', str(service / 'programs/provider.vjp')])
        run('provider-interface', ['build', '--no-env', str(service / 'factory.vj'), '--emit', 'semantic-interface',
            '-o', str(service / 'interfaces/provider.vjsi')])
        run('checked-order', ['run', '--no-env', str(entry)], expected, providers=('service',))
        for lane, flags in (('program', []), ('aot', ['--aot'])):
            product = app / (lane + '.vjp')
            run(lane + '-build', ['build', '--no-env', str(entry), '--emit', 'program', *flags,
                '-o', str(product)], providers=('service',))
            run(lane + '-run', ['run', '--no-env', str(product)], expected, providers=())
            events = [json.loads(line) for line in (evidence / (lane + '-run.trace.jsonl')).read_text().splitlines()]
            phases = {event.get('phase') for event in events}
            if not {'artifact.file-read.digest', 'artifact.load'} <= phases:
                raise AssertionError(lane + ': missing authenticated artifact load')
            if any(isinstance(phase, str) and phase.startswith(('source.', 'cpp.lower', 'cpp.semantic-', 'cpp.source-construction.', 'cpp.checked-program-lowering')) for phase in phases):
                raise AssertionError(lane + ': artifact re-entered source compiler')
            if lane == 'aot' and 'artifact.native-image-decode' not in phases:
                raise AssertionError('AOT image restore was not observed')
        if args.variant in ('privateOverload', 'privateFirst'):
            original_entry = entry.read_text()
            separator = '::' if args.scope_access else '.'
            entry.write_text(original_entry.replace('service' + separator + 'publicValue() == 2',
                'service' + separator + 'publicValue(3) == 5'))
            run('private-overload-checked', ['run', '--no-env', str(entry)],
                private_rejection=True, providers=('service',))
            manifest_path = service / 'vj.json'
            checked_manifest = manifest_path.read_text()
            value = json.loads(checked_manifest)
            value.pop('checked')
            manifest_path.write_text(json.dumps(value) + '\n')
            run('private-overload-source', ['run', '--no-env', str(entry)],
                private_rejection=True, providers=())
            manifest_path.write_text(checked_manifest)
            entry.write_text(original_entry)
        # Uncalled bodies reached only through re-export edges must be
        # checked before any initializer or main can expose an effect.
        manifest_path = service / 'vj.json'
        value = json.loads(manifest_path.read_text())
        value.pop('checked')
        manifest_path.write_text(json.dumps(value) + '\n')
        with (service / 'module.vj').open('a') as output:
            output.write('func neverCalled() -> int { return absentName; }\n')
        run('invalid-reexport-body', ['run', '--no-env', str(entry)], reject=True, providers=())
        finish('passed-scoped')
        print('Public re-export binding, effects and before-effects semantic checking passed')
    except BaseException as failure:
        finish('failed', str(failure))
        raise


if __name__ == '__main__':
    main()
