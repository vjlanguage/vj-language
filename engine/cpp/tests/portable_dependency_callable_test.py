#!/usr/bin/env python3
"""Qualify canonical dependency calls inside ordinary checked package templates."""
from __future__ import annotations
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys


LogicalIdentity = tuple[str, int]


class AcquisitionInterrupted(BaseException):
    """Escape subprocess EINTR retries so the owning finally block can retire it."""


def runtime_identities(events: list[dict]) -> set[LogicalIdentity]:
    """Require a complete runtime owner table, independent of physical placement."""
    owners: dict[int, LogicalIdentity] = {}
    count: int | None = None
    active: set[LogicalIdentity] | None = None
    def finish_table() -> set[LogicalIdentity]:
        identities = set(owners.values())
        if (count is None or not owners or count != len(owners)
                or set(owners) != set(range(len(owners))) or len(identities) != len(owners)):
            raise AssertionError('runtime identities lack complete unique physical coverage')
        return identities
    for event in events:
        phase = event.get('phase', '')
        if phase.startswith('cpp.runtime-function.count.'):
            if count is not None:
                finish_table()
            count = int(phase.removeprefix('cpp.runtime-function.count.'))
            owners = {}
        if phase.startswith('cpp.runtime-function.owner.'):
            if count is None:
                raise AssertionError('runtime owner precedes its table')
            slot_text, package, symbol_text = phase.removeprefix('cpp.runtime-function.owner.').split('.')
            slot, symbol = int(slot_text), int(symbol_text)
            if (slot in owners or len(package) != 64 or bytes.fromhex(package).hex() != package
                    or not 0 <= symbol < (1 << 64)):
                raise AssertionError('duplicate or malformed runtime identity')
            owners[slot] = (package, symbol)
        if phase == 'vm.execute.begin':
            active = finish_table()
    if count is not None:
        finish_table()
    if active is None:
        raise AssertionError('runtime table lacks an execution boundary')
    return active


def verify_runtime_instances(events: list[dict], expected: set[LogicalIdentity]) -> None:
    """Replay must retain the admitted instance even if physical slots change."""
    if not expected or not expected <= runtime_identities(events):
        raise AssertionError('generic logical identities are absent from the runtime')


def generic_identities(events: list[dict], module: Path,
                       runtime_required: bool = True,
                       closure_required: bool = False) -> set[LogicalIdentity]:
    """Find the instance of the exact generic declaration in its defining package."""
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
    offset = module.read_text().index('func echo') + len('func ')
    selected = [owners[slot] for slot, declaration in declarations.items()
                if declaration == (module, offset, 'echo')]
    identities = {(package, symbol) for package, symbol, _ in selected}
    expected_count = 2 if closure_required else 1
    if (len(selected) != expected_count or len(identities) != expected_count
            or len({package for package, _, _ in selected}) != 1
            or len({symbol for _, symbol, _ in selected}) != expected_count
            or sorted(kind for _, _, kind in selected) != ([0, 1] if closure_required else [0])
            or any(locations.get(package) != module.parent
                   for package, _, kind in selected)):
        raise AssertionError('generic arguments lack one exact defining-package identity')
    if runtime_required:
        verify_runtime_instances(events, identities)
    return identities


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def snapshot_file(source: Path, target: Path, identity: str) -> None:
    """Retain exact bytes; APFS clones avoid repeated physical producer copies."""
    if sys.platform == 'darwin':
        subprocess.run(['/bin/cp', '-c', '-p', str(source.resolve()), str(target)], check=True)
    else:
        shutil.copy2(source, target)
    if digest(target) != identity or digest(source) != identity:
        raise AssertionError('snapshot identity changed: ' + str(source))


def verify_dependency_members(events: list[dict], identities: set[LogicalIdentity],
                              expected_modules: set[Path]) -> None:
    """Require each dependency once under the generic's exact defining package."""
    packages = {package for package, _ in identities}
    if len(packages) != 1 or not expected_modules:
        raise AssertionError('dependency proof lacks one defining package and modules')
    package = next(iter(packages))
    members: dict[Path, list[str]] = {path: [] for path in expected_modules}
    prefix = 'cpp.semantic-package.member.'
    for event in events:
        phase = event.get('phase', '')
        if phase.startswith(prefix):
            owner, encoded = phase[len(prefix):].split('.')
            path = Path(bytes.fromhex(encoded).decode())
            if path in members:
                members[path].append(owner)
    if any(owners != [package] for owners in members.values()):
        raise AssertionError('dependency membership lacks exact unique defining-package ownership')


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
    parser.add_argument('--case', choices=('direct', 'providerOnly', 'renamed', 'privateFirst',
                                         'privateLocal', 'privateGeneric', 'privateNominal',
                                         'genericClosure', 'privateAlias', 'plainMethod', 'outerStructMethod', 'outerImplMethod', 'ownMethodGeneric', 'outerStructSibling', 'outerStructOwnGeneric', 'coreAssert', 'sourceIntrinsic', 'intrinsicCallable', 'intrinsicReturned', 'intrinsicForwarded', 'constrainedFunction', 'constrainedStructMethod', 'constrainedImplMethod', 'recursiveGeneric', 'defaultGeneric', 'nullableGeneric', 'nullableLocal', 'concreteNullable', 'dependentBound', 'dependentDefault', 'defaultReturn', 'chainedDefault', 'defaultOverride', 'nominalApplication', 'nestedNominalApplication', 'nominalTypeOnly', 'nominalTypeConstraint', 'nominalTypeAlias', 'nominalTypeReexport', 'nominalTypeDiamond', 'nominalForeignValue', 'nominalShadowValue', 'nominalFactoryWitness'), required=True)
    args = parser.parse_args()
    intrinsic_cases = {'sourceIntrinsic', 'intrinsicCallable', 'intrinsicReturned', 'intrinsicForwarded'}
    nominal_dependency_cases = {'nominalTypeOnly', 'nominalTypeConstraint', 'nominalTypeAlias',
                                'nominalTypeReexport', 'nominalTypeDiamond', 'nominalForeignValue',
                                'nominalShadowValue', 'nominalFactoryWitness'}
    binary = args.binary.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    fixture = evidence / 'fixture'
    fixture.mkdir()
    repository = Path(__file__).resolve().parents[3]
    spec = importlib.util.spec_from_file_location('dependency_callable_guard',
        repository / 'scripts/lib/maintenance/with_vj_build_lock.py')
    guard = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = guard
    spec.loader.exec_module(guard)

    def interrupted(signum: int, _frame: object) -> None:
        raise AcquisitionInterrupted(f'acquisition interrupted by signal {signum}')

    for signum in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(signum, interrupted)
    producer = digest(binary)
    checker_identity = digest(Path(__file__))
    snapshot_file(binary, evidence / 'producer', producer)
    snapshot_file(Path(__file__), evidence / 'checker.py', checker_identity)
    environment = {k: v for k, v in os.environ.items() if not k.startswith('VJ_')}
    stdlib = binary.parent.parent / 'cpp-runtime'
    installed = {str(p): digest(p) for tree in (stdlib, binary.parent.parent / 'stdlib') for p in tree.rglob('*') if p.is_file() and p.suffix in {'.vj', '.json', '.vjp', '.vjsi', '.manifest'}}
    (evidence / 'stdlib-inputs.json').write_text(json.dumps(installed, indent=2) + '\n')
    cases: list[dict] = []
    identity_proofs: dict[str, list[LogicalIdentity]] = {}

    def finish(status: str, failure: str | None = None) -> None:
        (evidence / 'acceptance.json').write_text(json.dumps({
            'status': status, 'failure': failure, 'producerSha256': producer,
            'checkerSha256': checker_identity, 'cases': cases,
            'scope': 'canonical decoded dependency calls; source/provider/program/AOT equivalence; no performance acceptance',
            'case': args.case,
            'genericIdentityProofs': identity_proofs,
        }, indent=2) + '\n')

    def run(label: str, arguments: list[str], expected: bytes | None = None,
            reject: bool = False, assert_failure: bool = False, private_reject: bool = False,
            constraint_reject: bool = False, argument_reject: bool = False,
            dependent_reject: bool = False, default_reject: bool = False, nominal_reject: bool = False,
            providers: tuple[str, ...] | None = None) -> list[dict]:
        command = [str(binary), *arguments]
        trace = evidence / (label + '.trace.jsonl')
        snapshot = evidence / (label + '-inputs')
        inputs = {}
        outputs = {Path(arguments[i + 1]).resolve() for i, arg in enumerate(arguments[:-1]) if arg == '-o'}
        outputs |= {Path(str(path) + '.manifest') for path in outputs}
        for path in fixture.rglob('*'):
            if path.resolve() not in outputs and path.is_file() and path.suffix in {'.vj', '.json', '.vjp', '.vjsi', '.manifest'}:
                inputs[str(path)] = digest(path)
                dst = snapshot / path.relative_to(fixture)
                dst.parent.mkdir(parents=True, exist_ok=True)
                snapshot_file(path, dst, inputs[str(path)])
        record = {'command': command, 'state': 'running', 'producerSha256': producer,
                  'inputSha256': inputs, 'controls': {'VJ_STARTUP_TRACE_FILE': str(trace)}}
        (evidence / (label + '.json')).write_text(json.dumps(record, indent=2) + '\n')
        process = None
        stdout, stderr = b'', b''
        try:
            process = subprocess.Popen(command, env={**environment, 'VJ_STARTUP_TRACE_FILE': str(trace)},
                                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True)
            record.update(pid=process.pid)
            (evidence / (label + '.json')).write_text(json.dumps(record, indent=2) + '\n')
            try:
                stdout, stderr = process.communicate(timeout=120)
            except subprocess.TimeoutExpired as failure:
                stdout, stderr = failure.output or b'', failure.stderr or b''
                record['state'] = 'timed-out'
                raise
            record.update(state='completed', exit=process.returncode)
        except BaseException as failure:
            record['failure'] = repr(failure)
            if record['state'] != 'timed-out':
                record['state'] = 'failed'
            raise
        finally:
            try:
                if process is not None:
                    guard.retire(process)
                    stdout, stderr = process.communicate(timeout=5)
            except BaseException as failure:
                record.update(state='cleanup-failed', cleanupFailure=repr(failure))
                if isinstance(failure, subprocess.TimeoutExpired):
                    stdout, stderr = failure.output or stdout, failure.stderr or stderr
                raise
            finally:
                try:
                    if process is not None:
                        record['exit'] = process.poll()
                        record['processGroupExited'] = None
                        try:
                            record['processGroupExited'] = not guard.group_alive(process.pid, 1)
                            if not record['processGroupExited']:
                                raise RuntimeError('owned dependency-call process group remains live')
                        except BaseException as failure:
                            record.update(state='cleanup-failed', cleanupObservationFailure=repr(failure))
                            raise
                finally:
                    (evidence / (label + '.stdout')).write_bytes(stdout)
                    (evidence / (label + '.stderr')).write_bytes(stderr)
                    (evidence / (label + '.json')).write_text(json.dumps(record, indent=2) + '\n')
        result = subprocess.CompletedProcess(command, process.returncode, stdout, stderr)
        if digest(binary) != producer:
            raise AssertionError('producer changed')
        if digest(Path(__file__)) != checker_identity:
            raise AssertionError('checker changed')
        for name, identity in {**installed, **inputs}.items():
            if not Path(name).is_file() or digest(Path(name)) != identity:
                raise AssertionError('input changed: ' + name)
        if nominal_reject:
            bound = 'Box<Box<int>>' if args.case == 'nestedNominalApplication' else 'Box<int>'
            required = ("does not satisfy constraint '" + bound + "' for parameter 'U'").encode()
            if result.returncode != 1 or result.stdout or required not in result.stderr:
                raise AssertionError(label + ': missing applied nominal rejection before effects')
        elif dependent_reject:
            if (result.returncode != 1 or result.stdout
                    or b"does not satisfy constraint 'string' for parameter 'B'" not in result.stderr):
                raise AssertionError(label + ': missing dependent constraint rejection before effects')
        elif default_reject:
            if (result.returncode != 1 or result.stdout
                    or b"Initializer type does not match declared type" not in result.stderr):
                raise AssertionError(label + ': missing observable default rejection before effects')
        elif argument_reject:
            if (result.returncode != 1 or result.stdout
                    or b"Argument 1 type mismatch" not in result.stderr):
                raise AssertionError(label + ": missing argument rejection before effects")
        elif constraint_reject:
            if (result.returncode != 1 or result.stdout
                    or b"does not satisfy constraint 'string' for parameter 'T'" not in result.stderr):
                raise AssertionError(label + ': missing constraint rejection before effects')
        elif private_reject:
            if (result.returncode != 1 or result.stdout
                    or b"Private builtin '_vjStringByteLength'" not in result.stderr
                    or b'only available through its owning module' not in result.stderr):
                raise AssertionError(label + ': missing private host rejection before effects')
        elif assert_failure:
            if result.returncode != 1 or result.stdout or b'CORE_HOST_FAILURE' not in result.stderr:
                raise AssertionError(label + ': missing runtime assertion failure before later effects')
        elif reject:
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
        cases.append({'label': label, 'exit': result.returncode,
                      'expectedRejection': reject or assert_failure or private_reject or constraint_reject or argument_reject or dependent_reject or default_reject or nominal_reject})
        finish('running')
        return events

    def prove_instances(label: str, events: list[dict],
                        runtime_required: bool = True) -> set[LogicalIdentity]:
        identities = generic_identities(events, fixture / 'service/module.vj', runtime_required,
                                         closure_required=args.case == 'genericClosure')
        if args.case in nominal_dependency_cases:
            expected_modules = {'foreign.vj'}
            if args.case == 'nominalTypeReexport':
                expected_modules.add('bridge.vj')
            if args.case == 'nominalTypeDiamond':
                expected_modules |= {'left.vj', 'right.vj'}
            verify_dependency_members(events, identities,
                                      {fixture / 'service' / name for name in expected_modules})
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
        manifest('service', 'service', 'factory.vj', 'module.vj', {})
        service = fixture / 'service'
        (service / 'interfaces').mkdir()
        (service / 'programs').mkdir()
        dependency_import = ('import { print as emit } from "std.io";\n'
                             if args.case == 'renamed' else 'import io from "std.io";\n')
        print_call = 'emit' if args.case == 'renamed' else 'io.print'
        if args.case == 'privateFirst':
            (service / 'dependency.vj').write_text('import io from "std.io";\n'
                'func emit(value: int) { io.print("INVALID"); }\n'
                'export func emit(value: string) { io.print(value); }\n')
            dependency_import = 'import { emit as write } from "./dependency.vj";\n'
            print_call = 'write'
        (service / 'module.vj').write_text(dependency_import +
            f'export func echo<T>(input: T) -> T {{ {print_call}("HOST"); return input; }}\n' +
            f'export func verify(input: string) {{ if input == "BODY" {{ {print_call}("DONE"); }} else {{ {print_call}("INVALID"); }} }}\n')
        if args.case == 'privateLocal':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'mut calls = 0;\n'
                'func emit(value: string) { calls = calls + 1; io.print(value); }\n'
                'export func echo<T>(input: T) -> T { emit("HOST"); return input; }\n'
                'export func verify(input: string) { if input == "BODY" && calls == 1 { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'privateGeneric':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'func forward<U>(value: U) -> U { return value; }\n'
                'export func echo<T>(input: T) -> T { io.print("HOST"); return forward<T>(input); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case in {'recursiveGeneric', 'defaultGeneric', 'nullableGeneric',
                         'nullableLocal', 'concreteNullable'}:
            helper = 'func forward<U>(value: U, remaining: int) -> U { if remaining == 0 { return value; } return forward<U>(value, remaining - 1); }\n'
            body = 'io.print("HOST"); return forward<T>(input, 8);'
            verify = 'input == "BODY"'
            if args.case == 'defaultGeneric':
                helper = 'func marker<U = string>() -> string { return "HOST"; }\n'
                body = 'io.print(marker()); return input;'
            elif args.case in {'nullableGeneric', 'nullableLocal', 'concreteNullable'}:
                helper = 'func present<U>(value: U?) -> bool { return value != null; }\n'
                setup, supplied = 'let missing: T? = null; ', 'input'
                if args.case == 'nullableLocal':
                    setup += 'let provided: T? = input; '
                    supplied = 'provided'
                body = setup + 'if present<T>(' + supplied + ') && !present<T>(missing) { io.print("HOST"); } else { io.print("INVALID_NULLABLE"); } return input;'
                if args.case == 'concreteNullable':
                    helper = 'func present(value: string?) -> bool { return value != null; }\n'
                    body = 'io.print("HOST"); return input;'
                    verify += ' && present(input) && !present(null)'
            (service / 'module.vj').write_text('import io from "std.io";\n' + helper +
                'export func echo<T>(input: T) -> T { ' + body + ' }\n' +
                'export func requirePresent(input: string) { io.print("INVALID_EFFECT"); }\n' +
                'export func verify(input: string) { if ' + verify + ' { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case in {'dependentBound', 'dependentDefault', 'defaultReturn', 'chainedDefault', 'defaultOverride'}:
            helper = 'export func forward<A, B: A>(value: B) -> B { return value; }\n'
            body = 'io.print("HOST"); return forward<T, T>(input);'
            if args.case != 'dependentBound':
                helper = 'export func marker<A, B = A>() -> B? { return null; }\n'
                body = 'let implicit: T? = marker<T>(); let explicit: T? = marker<T, T>(); '
                if args.case == 'defaultReturn':
                    helper = 'export func marker<U = string>() -> U? { return null; }\n'
                    body = 'let implicit: string? = marker(); let explicit: string? = marker<string>(); '
                elif args.case == 'chainedDefault':
                    helper = 'export func marker<A, B = A, C = B>() -> C? { return null; }\n'
                    body = 'let implicit: T? = marker<T>(); let explicit: T? = marker<T, T, T>(); '
                elif args.case == 'defaultOverride':
                    helper = 'export func marker<U = string>() -> U? { return null; }\n'
                    body = 'let implicit: int? = marker<int>(); let explicit: string? = marker<string>(); '
                body += 'if implicit == null && explicit == null { io.print("HOST"); } else { io.print("INVALID_DEFAULT"); } return input;'
            (service / 'module.vj').write_text('import io from "std.io";\n' + helper +
                'export func echo<T>(input: T) -> T { ' + body + ' }\n' +
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'privateNominal':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'struct Box<U> { value: U }\n'
                'func unbox<U>(box: Box<U>) -> U { return box.value; }\n'
                'export func echo<T>(input: T) -> T { let box: Box<T> = Box { value: input }; io.print("HOST"); return unbox<T>(box); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'genericClosure':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'export func echo<T>(input: T) -> T { let read: func() -> T = () => { return input; }; io.print("HOST"); return read(); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'privateAlias':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'struct Box<U> { value: U }\n'
                'type BoxAlias<U> = Box<U>\n'
                'func unbox<U>(box: BoxAlias<U>) -> U { return box.value; }\n'
                'export func echo<T>(input: T) -> T { let box: BoxAlias<T> = Box { value: input }; io.print("HOST"); return unbox<T>(box); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'plainMethod':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'struct Box { value: string; func read(self: Box) -> string { return self.value; } }\n'
                'export func echo<T>(input: T) -> T { let box = Box { value: "HOST" }; io.print(box.read()); return input; }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'outerStructMethod':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'struct Box<U> { value: U; func read(self: Box<U>) -> U { return self.value; } }\n'
                'export func echo<T>(input: T) -> T { let box: Box<T> = Box { value: input }; io.print("HOST"); return box.read(); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'outerImplMethod':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'struct Box<U> { value: U }\n'
                'impl<U> Box<U> { func read() -> U { return self.value; } }\n'
                'export func echo<T>(input: T) -> T { let box: Box<T> = Box { value: input }; io.print("HOST"); return box.read(); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'ownMethodGeneric':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'struct Box<U> { value: U }\n'
                'impl<U> Box<U> { func choose<V>(value: V) -> V { return value; } }\n'
                'export func echo<T>(input: T) -> T { let box: Box<int> = Box { value: 41 }; io.print("HOST"); return box.choose(input); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'outerStructSibling':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'struct Box<U> { value: U; func read(self: Box<U>) -> U { return self.leaf(); } func leaf(self: Box<U>) -> U { return self.value; } }\n'
                'export func echo<T>(input: T) -> T { let box: Box<T> = Box { value: input }; io.print("HOST"); return box.read(); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'outerStructOwnGeneric':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'struct Box<U> { value: U; func choose<V>(self: Box<U>, value: V) -> V { return value; } }\n'
                'export func echo<T>(input: T) -> T { let box: Box<int> = Box { value: 41 }; io.print("HOST"); return box.choose(input); }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case == 'coreAssert':
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'mut enabled = true;\n'
                'export func triggerFailure() { enabled = false; }\n'
                'export func echo<T>(input: T) -> T { assert(enabled, "CORE_HOST_FAILURE"); io.print("HOST"); return input; }\n'
                'export func verify(input: string) { assert(input == "BODY", "INVALID_BODY"); io.print("DONE"); }\n')
        if args.case in intrinsic_cases:
            helper = ''
            operation = 'strings.byteLen("HÖST")'
            setup = ''
            if args.case == 'intrinsicCallable':
                setup = 'let length: func(string) -> int = strings.byteLen; '
                operation = 'length("HÖST")'
            elif args.case == 'intrinsicReturned':
                helper = 'export func lengthOperation() -> func(string) -> int { return strings.byteLen; }\n'
                setup = 'let length = lengthOperation(); '
                operation = 'length("HÖST")'
            elif args.case == 'intrinsicForwarded':
                helper = 'func apply<T>(operation: func(T) -> int, value: T) -> int { return operation(value); }\n'
                operation = 'apply<string>(strings.byteLen, "HÖST")'
            (service / 'module.vj').write_text('import io from "std.io";\nimport strings from "std.string";\n' +
                helper + 'export func echo<T>(input: T) -> T { ' + setup +
                'if ' + operation + ' == 5 && strings.scalarLen("HÖST") == 4 { io.print("HOST"); } '
                'else { io.print("INVALID_LENGTH"); } return input; }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case in {'constrainedFunction','constrainedStructMethod','constrainedImplMethod'}:
            prefix = 'import io from "std.io";\n'
            body = 'input'
            if args.case == 'constrainedStructMethod':
                prefix += 'struct Box<U: string> { value: U; func read(self: Box<U>) -> U { return self.value; } }\n'
                body = 'box.read()'
            elif args.case == 'constrainedImplMethod':
                prefix += 'struct Box<U: string> { value: U }\nimpl<U: string> Box<U> { func read() -> U { return self.value; } }\n'
                body = 'box.read()'
            setup = 'let box: Box<T> = Box { value: input }; ' if body != 'input' else ''
            (service / 'module.vj').write_text(prefix +
                'export func echo<T: string>(input: T) -> T { ' + setup + 'io.print("HOST"); return ' + body + '; }\n' +
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case in nominal_dependency_cases:
            foreign = 'export struct Item { value: int }\n'
            imports = 'import { Item as ForeignItem } from "./foreign.vj";\n'
            required, actual = 'ForeignItem', 'ForeignItem'
            helper = ''
            body = 'let result = forward<' + actual + '>(); if result == 7'
            if args.case in {'nominalTypeConstraint', 'nominalForeignValue', 'nominalShadowValue', 'nominalFactoryWitness'}:
                foreign += 'export func make() -> Item { return Item { value: 7 }; }\n'
                imports = 'import { Item as ForeignItem, make } from "./foreign.vj";\n'
            if args.case in {'nominalTypeConstraint', 'nominalShadowValue', 'nominalFactoryWitness'}:
                helper = 'struct Item { value: int }\n'
            elif args.case == 'nominalTypeAlias':
                helper = 'type LocalItem = ForeignItem\n'
                required = actual = 'LocalItem'
                body = 'let result = forward<LocalItem>(); if result == 7'
            elif args.case == 'nominalTypeReexport':
                (service / 'bridge.vj').write_text('export { Item } from "./foreign.vj";\n')
                imports = 'import { Item as ForeignItem } from "./bridge.vj";\n'
            elif args.case == 'nominalTypeDiamond':
                for side in ('left', 'right'):
                    (service / (side + '.vj')).write_text('export { Item } from "./foreign.vj";\n')
                imports = 'import { Item as LeftItem } from "./left.vj";\nimport { Item as RightItem } from "./right.vj";\n'
                required, actual = 'LeftItem', 'RightItem'
                body = 'let result = forward<RightItem>(); if result == 7'
            parameter, returned = '', 'int'
            operation = '7'
            if args.case in {'nominalForeignValue', 'nominalShadowValue'}:
                parameter, returned, operation = 'value: U', 'U', 'value'
                body = 'let result = forward<ForeignItem>(make()); if result.value == 7'
            if args.case == 'nominalFactoryWitness':
                body = 'let witness = make(); let result = forward<ForeignItem>(); if result == 7 && witness.value == 7'
            (service / 'foreign.vj').write_text(foreign)
            (service / 'module.vj').write_text('import io from "std.io";\n' + imports + helper +
                'func forward<U: ' + required + '>(' + parameter + ') -> ' + returned + ' { return ' + operation + '; }\n'
                'export func echo<T>(input: T) -> T { ' + body +
                ' { io.print("HOST"); } else { io.print("INVALID_PAYLOAD"); } return input; }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        if args.case in {'nominalApplication', 'nestedNominalApplication'}:
            nested = args.case == 'nestedNominalApplication'
            required_box = 'Box<Box<int>>' if nested else 'Box<int>'
            setup = 'let box: Box<int> = Box { value: 7 }; '
            observed = 'result.value'
            if nested:
                setup += 'let nested: Box<Box<int>> = Box { value: box }; '
                observed = 'result.value.value'
            actual = 'nested' if nested else 'box'
            (service / 'module.vj').write_text('import io from "std.io";\n'
                'export struct Box<V> { value: V }\n'
                'export func forward<U: ' + required_box + '>(value: U) -> U { return value; }\n'
                'export func requireIntBox(value: ' + required_box + ') { io.print("INVALID_ARGUMENT"); }\n'
                'export func echo<T>(input: T) -> T { ' + setup +
                'let result = forward<' + required_box + '>(' + actual + '); '
                'if ' + observed + ' == 7 { io.print("HOST"); } else { io.print("INVALID_VALUE"); } return input; }\n'
                'export func verify(input: string) { if input == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        (service / 'factory.vj').write_text('import service from "./module.vj"; func main() -> int { return 0; }\n')
        manifest('app', 'app', 'entry.vj', 'entry.vj', {'service': {'path': '../service'}})
        app = fixture / 'app'
        entry = app / 'entry.vj'
        if args.case != 'direct':
            entry.write_text('import service from "service"; func main() { service.verify(service.echo<string>("BODY")); }\n')
        else:
            entry.write_text('import service from "service"; import io from "std.io";\n'
                'func main() { if service.echo<string>("BODY") == "BODY" { io.print("DONE"); } else { io.print("INVALID"); } }\n')
        expected = b'HOST\nDONE\n'
        source = prove_instances('source-order-control', run('source-order-control',
            ['run', '--no-env', str(entry)], expected, providers=()))
        repeat = prove_instances('source-repeat', run('source-repeat',
            ['run', '--no-env', str(entry)], expected, providers=()))
        if source != repeat:
            raise AssertionError('unchanged source generic identity is unstable')
        value = json.loads((service / 'vj.json').read_text())
        value['checked'] = {'interface': 'interfaces/provider.vjsi', 'program': 'programs/provider.vjp'}
        (service / 'vj.json').write_text(json.dumps(value) + '\n')
        run('provider-program', ['build', '--no-env', str(service / 'factory.vj'), '--emit', 'program',
            '-o', str(service / 'programs/provider.vjp')])
        run('provider-interface', ['build', '--no-env', str(service / 'factory.vj'), '--emit', 'semantic-interface',
            '-o', str(service / 'interfaces/provider.vjsi')])
        checked = prove_instances('checked-order', run('checked-order',
            ['run', '--no-env', str(entry)], expected, providers=('service',)))
        for lane, flags in (('program', []), ('aot', ['--aot'])):
            product = app / (lane + '.vjp')
            built = prove_instances(lane + '-build', run(lane + '-build',
                ['build', '--no-env', str(entry), '--emit', 'program', *flags,
                 '-o', str(product)], providers=('service',)), runtime_required=False)
            if built != checked:
                raise AssertionError(lane + ': concrete dependency-call identity changed')
            events = run(lane + '-run', ['run', '--no-env', str(product)], expected, providers=())
            verify_runtime_instances(events, built)
            identity_proofs[lane + '-run'] = sorted(built)
            phases = {event.get('phase') for event in events}
            if not {'artifact.file-read.digest', 'artifact.load'} <= phases:
                raise AssertionError(lane + ': missing authenticated artifact load')
            if any(isinstance(phase, str) and phase.startswith(('source.', 'cpp.lower', 'cpp.semantic-', 'cpp.source-construction.', 'cpp.checked-program-lowering')) for phase in phases):
                raise AssertionError(lane + ': artifact re-entered source compilation')
            if lane == 'aot' and 'artifact.native-image-decode' not in phases:
                raise AssertionError('AOT image restore was not observed')
        if args.case in {'nullableGeneric', 'nullableLocal', 'concreteNullable'}:
            manifest_path = service / 'vj.json'
            checked_manifest = manifest_path.read_bytes()
            source_manifest = json.loads(checked_manifest)
            source_manifest.pop('checked')
            for control, operation in (
                ('wrongPayload', 'service.echo<int>("BODY")'),
                ('nullableToRequired', 'service.requirePresent(null)'),
            ):
                invalid_entry = app / (control + '.vj')
                invalid_entry.write_text('import service from "service"; import io from "std.io"; '
                    'func main() { io.print("INVALID_EFFECT"); ' + operation + '; }\n')
                manifest_path.write_text(json.dumps(source_manifest) + '\n')
                run(control + '-source', ['run', '--no-env', str(invalid_entry)], argument_reject=True, providers=())
                manifest_path.write_bytes(checked_manifest)
                run(control + '-checked', ['run', '--no-env', str(invalid_entry)], argument_reject=True, providers=('service',))
                for lane, flags in (('program', []), ('aot', ['--aot'])):
                    output = app / (control + '-' + lane + '.vjp')
                    run(control + '-' + lane, ['build', '--no-env', str(invalid_entry), '--emit', 'program', *flags, '-o', str(output)],
                        argument_reject=True, providers=('service',))
                    if output.exists():
                        raise AssertionError(control + ': invalid nullable program was published')
        if args.case in {'nominalApplication', 'nestedNominalApplication'}:
            nested = args.case == 'nestedNominalApplication'
            wrong_box = 'Box<Box<string>>' if nested else 'Box<string>'
            setup = 'let text: Box<string> = Box { value: "WRONG" }; '
            if nested:
                setup += 'let bad: Box<Box<string>> = Box { value: text }; '
            else:
                setup += 'let bad: Box<string> = text; '
            invalid_bound = setup + 'forward<' + wrong_box + '>(bad);'
            manifest_path = service / 'vj.json'
            checked_manifest = manifest_path.read_bytes()
            source_manifest = json.loads(checked_manifest)
            source_manifest.pop('checked')
            for control, operation, rejection in (
                ('wrongNominalBound', invalid_bound, {'nominal_reject': True}),
                ('wrongNominalArgument', setup + 'requireIntBox(bad);', {'argument_reject': True}),
            ):
                invalid_entry = app / (control + '.vj')
                invalid_entry.write_text('import { Box, forward, requireIntBox } from "service"; '
                    'import io from "std.io"; func main() { io.print("INVALID_EFFECT"); ' + operation + ' }\n')
                manifest_path.write_text(json.dumps(source_manifest) + '\n')
                run(control + '-source', ['run', '--no-env', str(invalid_entry)], providers=(), **rejection)
                manifest_path.write_bytes(checked_manifest)
                run(control + '-checked', ['run', '--no-env', str(invalid_entry)], providers=('service',), **rejection)
                for lane, flags in (('program', []), ('aot', ['--aot'])):
                    output = app / (control + '-' + lane + '.vjp')
                    run(control + '-' + lane, ['build', '--no-env', str(invalid_entry), '--emit', 'program', *flags,
                        '-o', str(output)], providers=('service',), **rejection)
                    if output.exists():
                        raise AssertionError(control + ': invalid nominal program was published')
            manifest_path.write_text(json.dumps(source_manifest) + '\n')
            original = (service / 'module.vj').read_bytes()
            with (service / 'module.vj').open('a') as stream:
                stream.write('func invalidNeverCalled() { ' + invalid_bound + ' }\n')
            for lane, emit, flags in (('provider-program', 'program', []), ('provider-interface', 'semantic-interface', []),
                                      ('provider-aot', 'program', ['--aot'])):
                output = service / ('invalid-' + lane + ('.vjsi' if emit == 'semantic-interface' else '.vjp'))
                run('uncalled-' + lane, ['build', '--no-env', str(service / 'factory.vj'), '--emit', emit, *flags,
                    '-o', str(output)], nominal_reject=True, providers=())
                if output.exists():
                    raise AssertionError(lane + ': provider with invalid nominal body was published')
            (service / 'module.vj').write_bytes(original)
            manifest_path.write_bytes(checked_manifest)
        if args.case in {'dependentBound', 'dependentDefault', 'defaultReturn', 'chainedDefault', 'defaultOverride'}:
            manifest_path = service / 'vj.json'
            checked_manifest = manifest_path.read_bytes()
            source_manifest = json.loads(checked_manifest)
            source_manifest.pop('checked')
            if args.case == 'dependentBound':
                invalid = 'service.forward<string, int>(7);'
            elif args.case == 'defaultReturn':
                invalid = 'let invalid: int? = service.marker();'
            elif args.case == 'defaultOverride':
                invalid = 'let invalid: string? = service.marker<int>();'
            else:
                invalid = 'let invalid: int? = service.marker<string>();'
            controls = [('wrongDependentType', 'func main() { io.print("INVALID_EFFECT"); ' + invalid + ' }')]
            if args.case == 'dependentBound':
                controls.append(('unboundedDependentCaller', 'func unbounded<U>(input: U) { service.forward<string, U>(input); } func main() { io.print("INVALID_EFFECT"); }'))
            for control, code in controls:
                invalid_entry = app / (control + '.vj')
                invalid_entry.write_text('import service from "service"; import io from "std.io"; ' + code + '\n')
                rejection = {'dependent_reject': True} if args.case == 'dependentBound' else {'default_reject': True}
                manifest_path.write_text(json.dumps(source_manifest) + '\n')
                run(control + '-source', ['run', '--no-env', str(invalid_entry)], providers=(), **rejection)
                manifest_path.write_bytes(checked_manifest)
                run(control + '-checked', ['run', '--no-env', str(invalid_entry)], providers=('service',), **rejection)
                for lane, flags in (('program', []), ('aot', ['--aot'])):
                    output = app / (control + '-' + lane + '.vjp')
                    run(control + '-' + lane, ['build', '--no-env', str(invalid_entry), '--emit', 'program', *flags, '-o', str(output)], providers=('service',), **rejection)
                    if output.exists():
                        raise AssertionError(control + ': invalid dependent program was published')
            if args.case == 'dependentBound':
                manifest_path.write_text(json.dumps(source_manifest) + '\n')
                original = (service / 'module.vj').read_bytes()
                with (service / 'module.vj').open('a') as stream:
                    stream.write('func invalidNeverCalled() { forward<string, int>(7); }\n')
                for lane, emit, flags in (('provider-program', 'program', []), ('provider-interface', 'semantic-interface', []), ('provider-aot', 'program', ['--aot'])):
                    suffix = '.vjsi' if emit == 'semantic-interface' else '.vjp'
                    output = service / ('invalid-' + lane + suffix)
                    run('uncalled-' + lane, ['build', '--no-env', str(service / 'factory.vj'), '--emit', emit, *flags, '-o', str(output)], dependent_reject=True, providers=())
                    if output.exists():
                        raise AssertionError(lane + ': provider with an invalid uncalled body was published')
                (service / 'module.vj').write_bytes(original)
                manifest_path.write_bytes(checked_manifest)
        if args.case == 'coreAssert':
            failure_entry = app / 'failure.vj'
            failure_entry.write_text('import service from "service"; func main() { service.triggerFailure(); service.verify(service.echo<string>("BODY")); }\n')
            manifest_path = service / 'vj.json'
            checked_manifest = manifest_path.read_bytes()
            source_manifest = json.loads(checked_manifest)
            source_manifest.pop('checked')
            manifest_path.write_text(json.dumps(source_manifest) + '\n')
            run('assert-failure-source', ['run', '--no-env', str(failure_entry)], assert_failure=True, providers=())
            manifest_path.write_bytes(checked_manifest)
            run('assert-failure-checked', ['run', '--no-env', str(failure_entry)], assert_failure=True, providers=('service',))
            for lane, flags in (('program', []), ('aot', ['--aot'])):
                product = app / ('failure-' + lane + '.vjp')
                run('assert-failure-' + lane + '-build', ['build', '--no-env', str(failure_entry), '--emit', 'program', *flags, '-o', str(product)], providers=('service',))
                events = run('assert-failure-' + lane + '-run', ['run', '--no-env', str(product)], assert_failure=True, providers=())
                phases = {event.get('phase') for event in events}
                if not {'artifact.file-read.digest', 'artifact.load'} <= phases:
                    raise AssertionError(lane + ': assertion failure did not load authenticated artifact')
                if any(isinstance(phase, str) and phase.startswith(('source.', 'cpp.lower', 'cpp.semantic-', 'cpp.source-construction.', 'cpp.checked-program-lowering')) for phase in phases):
                    raise AssertionError(lane + ': assertion failure re-entered source compilation')
                if lane == 'aot' and 'artifact.native-image-decode' not in phases:
                    raise AssertionError('AOT assertion failure lacks native image restoration')
        if args.case in {'constrainedFunction','constrainedStructMethod','constrainedImplMethod'}:
            manifest_path = service / 'vj.json'
            checked_manifest = manifest_path.read_bytes()
            source_manifest = json.loads(checked_manifest)
            source_manifest.pop('checked')
            for control, code in (
                ('wrongConcrete', 'func main() { io.print("INVALID_EFFECT"); service.echo<int>(7); }'),
                ('unboundedCaller', 'func unbounded<U>(input: U) { service.echo<U>(input); } func main() { io.print("INVALID_EFFECT"); }'),
            ):
                invalid_entry = app / (control + '.vj')
                invalid_entry.write_text('import service from "service"; import io from "std.io"; ' + code + '\n')
                manifest_path.write_text(json.dumps(source_manifest) + '\n')
                run(control + '-source', ['run', '--no-env', str(invalid_entry)], constraint_reject=True, providers=())
                manifest_path.write_bytes(checked_manifest)
                run(control + '-checked', ['run', '--no-env', str(invalid_entry)], constraint_reject=True, providers=('service',))
                for lane, flags in (('program', []), ('aot', ['--aot'])):
                    output = app / (control + '-' + lane + '.vjp')
                    run(control + '-' + lane, ['build', '--no-env', str(invalid_entry), '--emit', 'program', *flags, '-o', str(output)],
                        constraint_reject=True, providers=('service',))
                    if output.exists():
                        raise AssertionError(control + ': invalid constrained program was published')
        manifest_path = service / 'vj.json'
        value = json.loads(manifest_path.read_text())
        value.pop('checked')
        manifest_path.write_text(json.dumps(value) + '\n')
        if args.case in intrinsic_cases:
            for label, relative in (('private-host-source', 'privateHost.vj'),
                                    ('private-host-owner-spoof', 'engine/vj/cpp/std/string.vj')):
                private_entry = app / relative
                private_entry.parent.mkdir(parents=True, exist_ok=True)
                private_entry.write_text('import io from "std.io"; func main() { '
                    'if _vjStringByteLength("HOST") == 4 { io.print("PRIVATE_OWNER_ESCAPED"); } }\n')
                run(label, ['run', '--no-env', str(private_entry)], private_reject=True, providers=())
        with (service / 'module.vj').open('a') as output:
            output.write('func neverCalled() -> int { return absentName; }\n')
        run('invalid-reexport-body', ['run', '--no-env', str(entry)], reject=True, providers=())
        finish('passed-scoped')
        print('PORTABLE_DEPENDENCY_CALLABLE_PASS')
    except BaseException as failure:
        finish('failed', str(failure))
        raise


if __name__ == '__main__':
    main()
