#!/usr/bin/env python3
"""Qualify portable generic functions through declared checked packages."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess


LogicalIdentity = tuple[str, int]


def runtime_identities(events: list[dict]) -> set[LogicalIdentity]:
    """Require a complete runtime owner table, independent of physical placement."""
    owners: dict[int, LogicalIdentity] = {}
    counts = []
    for event in events:
        phase = event.get('phase', '')
        if phase.startswith('cpp.runtime-function.count.'):
            counts.append(int(phase.removeprefix('cpp.runtime-function.count.')))
        if phase.startswith('cpp.runtime-function.owner.'):
            slot_text, package, symbol_text = phase.removeprefix('cpp.runtime-function.owner.').split('.')
            slot, symbol = int(slot_text), int(symbol_text)
            if (slot in owners or len(package) != 64 or bytes.fromhex(package).hex() != package
                    or not 0 <= symbol < (1 << 64)):
                raise AssertionError('duplicate or malformed runtime identity')
            owners[slot] = (package, symbol)
    identities = set(owners.values())
    if (not owners or counts != [len(owners)] or set(owners) != set(range(len(owners)))
            or len(identities) != len(owners)):
        raise AssertionError('runtime identities lack complete unique physical coverage')
    return identities


def verify_runtime_instances(events: list[dict], expected: set[LogicalIdentity]) -> None:
    """Replay must retain both admitted instances even if physical slots change."""
    if len(expected) != 2 or not expected <= runtime_identities(events):
        raise AssertionError('generic logical identities are absent from the runtime')


def generic_identities(events: list[dict], module: Path,
                       runtime_required: bool = True) -> set[LogicalIdentity]:
    """Find both instances of the exact generic declaration, including phantom T."""
    owners = {}
    declarations = {}
    locations = {}
    totals = []
    for event in events:
        phase = event.get('phase', '')
        if phase.startswith('cpp.semantic-package.location.'):
            package, path_hex = phase.removeprefix('cpp.semantic-package.location.').split('.')
            if package in locations:
                raise AssertionError('duplicate semantic package location')
            locations[package] = Path(bytes.fromhex(path_hex).decode())
        if phase.startswith('cpp.semantic-function.owner.'):
            slot, package, symbol, kind = phase.removeprefix('cpp.semantic-function.owner.').split('.')
            if int(slot) in owners:
                raise AssertionError('duplicate semantic function owner')
            owners[int(slot)] = (package, int(symbol), int(kind))
        if phase.startswith('cpp.semantic-function.declaration.'):
            slot, path_hex, offset, name_hex = phase.removeprefix('cpp.semantic-function.declaration.').split('.')
            if int(slot) in declarations:
                raise AssertionError('duplicate semantic declaration provenance')
            declarations[int(slot)] = (Path(bytes.fromhex(path_hex).decode()), int(offset),
                                       bytes.fromhex(name_hex).decode())
        if event.get('metric') == 'cpp.semantic-function.bound-count':
            value = event.get('value')
            if type(value) is not int:
                raise AssertionError('invalid semantic function count')
            totals.append(value)
    if (not owners or totals != [len(owners)] or set(owners) != set(range(len(owners)))
            or set(declarations) != set(owners)):
        raise AssertionError('semantic function provenance is incomplete')
    offset = module.read_text().index('func value') + len('func ')
    selected = [owners[slot] for slot, declaration in declarations.items()
                if declaration == (module, offset, 'value')]
    identities = {(package, symbol) for package, symbol, _ in selected}
    if (len(selected) != 2 or len(identities) != 2
            or len({package for package, _, _ in selected}) != 1
            or len({symbol for _, symbol, _ in selected}) != 2
            or any(kind != 0 or locations.get(package) != module.parent
                   for package, _, kind in selected)):
        raise AssertionError('generic arguments lack two distinct defining-package identities')
    if runtime_required:
        verify_runtime_instances(events, identities)
    return identities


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
    parser.add_argument('--case', choices=('direct', 'facade', 'phantom'), required=True)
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
    identity_proofs: dict[str, list[LogicalIdentity]] = {}
    reused_counts: dict[str, int] = {}

    def finish(status: str, failure: str | None = None) -> None:
        (evidence / 'acceptance.json').write_text(json.dumps({
            'status': status, 'failure': failure, 'producerSha256': producer,
            'checkerSha256': checker_identity, 'cases': cases,
            'scope': 'generic checked-package portability; source/provider/program/AOT equivalence; no performance acceptance',
            'case': args.case,
            'genericIdentityProofs': identity_proofs,
            'reusedProviderInstances': reused_counts,
        }, indent=2) + '\n')

    def run(label: str, arguments: list[str], expected: bytes | None = None,
            reject: bool = False, providers: tuple[str, ...] | None = None) -> list[dict]:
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
            if (result.returncode != 1 or result.stdout or b'absentName' not in result.stderr
                    or b'undefined' not in result.stderr.lower()
                    or str(fixture / 'service/module.vj').encode() not in result.stderr):
                raise AssertionError(label + ': missing before-effects semantic rejection')
        elif result.returncode or result.stderr or (expected is not None and result.stdout != expected):
            raise AssertionError(label + ': invalid exit/output; acquisition retained')
        events = [json.loads(line) for line in trace.read_text().splitlines()]
        if providers is not None:
            roots = [fixture / name for name in providers]
            verify_provider_admissions(events, roots)
        cases.append({'label': label, 'exit': result.returncode, 'expectedRejection': reject})
        finish('running')
        return events

    def prove_instances(label: str, events: list[dict],
                        runtime_required: bool = True) -> set[LogicalIdentity]:
        identities = generic_identities(events, fixture / 'service/module.vj', runtime_required)
        identity_proofs[label] = sorted(identities)
        finish('running')
        return identities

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
        manifest('service', 'service', 'factory.vj',
                 'module.vj' if args.case == 'direct' else 'facade.vj', {})
        service = fixture / 'service'
        (service / 'interfaces').mkdir()
        (service / 'programs').mkdir()
        function = ('export func value<T>() -> int { return state; }\n' if args.case == 'phantom'
            else 'export func value<T>(input: T) -> T { return input; }\n')
        (service / 'module.vj').write_text('import io from "std.io";\n'
            'func initialize() -> int { io.print("PROVIDER"); return 2; }\n'
            'let state = initialize();\n' + function)
        (service / 'facade.vj').write_text('export { value as publicValue } from "./module.vj";\n')
        (service / 'dormant.vj').write_text('import io from "std.io";\n'
            'func initialize() -> int { io.print("DORMANT"); return 7; }\n'
            'let state = initialize();\nexport func value() -> int { return state; }\n')
        public_name = 'value' if args.case == 'direct' else 'publicValue'
        module_name = './module.vj' if args.case == 'direct' else './facade.vj'
        first_call = 'service.' + public_name + '<int>(' + ('' if args.case == 'phantom' else '2') + ')'
        second_call = 'service.' + public_name + '<string>(' + ('' if args.case == 'phantom' else '"ok"') + ')'
        (service / 'factory.vj').write_text('import dormant from "./dormant.vj";\n'
            'import service from "' + module_name + '";\nfunc main() -> int { return ' + first_call + '; }\n')
        manifest('app', 'app', 'entry.vj', 'entry.vj', {'service': {'path': '../service'}})
        app = fixture / 'app'
        (app / 'localFirst.vj').write_text('import io from "std.io";\n'
            'func initialize() -> int { io.print("LOCAL"); return 1; }\n'
            'let state = initialize();\nexport func value() -> int { return state; }\n')
        entry = app / 'entry.vj'
        entry.write_text('import local from "./localFirst.vj";\nimport service from "service";\n'
            'import io from "std.io";\nfunc main() { if local.value() == 1 && ' + first_call + ' == 2 && ' +
            second_call + (' == 2 ' if args.case == 'phantom' else ' == "ok" ') +
            '{ io.print("DONE"); } else { io.print("INVALID"); } }\n')
        expected = b'LOCAL\nPROVIDER\nDONE\n'
        source = prove_instances('source-order-control', run('source-order-control',
            ['run', '--no-env', str(entry)], expected, providers=()))
        repeat = prove_instances('source-repeat', run('source-repeat',
            ['run', '--no-env', str(entry)], expected, providers=()))
        if source != repeat:
            raise AssertionError('unchanged source generic identities are unstable')
        value = json.loads((service / 'vj.json').read_text())
        value['checked'] = {'interface': 'interfaces/provider.vjsi', 'program': 'programs/provider.vjp'}
        (service / 'vj.json').write_text(json.dumps(value) + '\n')
        run('provider-program', ['build', '--no-env', str(service / 'factory.vj'), '--emit', 'program',
            '-o', str(service / 'programs/provider.vjp')])
        run('provider-interface', ['build', '--no-env', str(service / 'factory.vj'), '--emit', 'semantic-interface',
            '-o', str(service / 'interfaces/provider.vjsi')])
        def require_reused_instance(label: str, events: list[dict]) -> list[dict]:
            counts = [event.get('value') for event in events
                      if event.get('metric') == 'cpp.source-construction.reused-instance-count']
            if len(counts) != 1 or type(counts[0]) is not int or counts[0] != 1:
                raise AssertionError(label + ': provider factory instance was not reused exactly once')
            reused_counts[label] = counts[0]
            return events

        checked = prove_instances('checked-order', require_reused_instance('checked-order', run('checked-order',
            ['run', '--no-env', str(entry)], expected, providers=('service',))))
        for lane, flags in (('program', []), ('aot', ['--aot'])):
            product = app / (lane + '.vjp')
            built = prove_instances(lane + '-build', require_reused_instance(lane + '-build', run(lane + '-build',
                ['build', '--no-env', str(entry), '--emit', 'program', *flags,
                 '-o', str(product)], providers=('service',))), runtime_required=False)
            if built != checked:
                raise AssertionError(lane + ': build changed unchanged checked generic identities')
            events = run(lane + '-run', ['run', '--no-env', str(product)], expected, providers=())
            verify_runtime_instances(events, built)
            identity_proofs[lane + '-run'] = sorted(built)
            phases = {event.get('phase') for event in events}
            if not {'artifact.file-read.digest', 'artifact.load'} <= phases:
                raise AssertionError(lane + ': missing authenticated artifact load')
            if any(isinstance(phase, str) and phase.startswith(('source.', 'cpp.lower', 'cpp.semantic-', 'cpp.source-construction.', 'cpp.checked-program-lowering')) for phase in phases):
                raise AssertionError(lane + ': artifact re-entered source compiler')
            if lane == 'aot' and 'artifact.native-image-decode' not in phases:
                raise AssertionError('AOT image restore was not observed')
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
        print('PORTABLE_TEMPLATE_PACKAGE_PASS')
    except BaseException as failure:
        finish('failed', str(failure))
        raise


if __name__ == '__main__':
    main()
