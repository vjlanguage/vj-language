"""Check ordinary source/artifact agreement for named function results."""
import argparse
import json
import os
from pathlib import Path
import signal
import subprocess

from check_vjblog_d14k_products import REPO, digest, retire


CASES = {
    'implicitAsyncMain': 'IMPLICIT_ASYNC_UNIT_OK',
    'bareAsyncReturn': 'BARE_ASYNC_UNIT_OK',
    'forwardAsyncMain': 'FORWARD_ASYNC_UNIT_OK',
    'importedAsyncMain': 'IMPORTED_ASYNC_UNIT_OK',
    'implicitSyncMain': 'IMPLICIT_SYNC_UNIT_OK',
    'inferredAsyncValue': 'INFERRED_ASYNC_VALUE_41',
    'forwardAsyncValue': 'FORWARD_ASYNC_VALUE_41',
    'forwardAsyncChain': 'FORWARD_CHAIN_42',
    'forwardScopeIsolation': 'FORWARD_SCOPE_41_caller',
    'annotatedRecursiveResult': 'ANNOTATED_RECURSION_10',
    'forwardImplicitReceiver': 'FORWARD_RECEIVER_41',
    'importedNamespaceReceiver': 'IMPORTED_RECEIVER_6',
    'importedBodyTypeAnnotations': '1',
    'enumPayloadSealing': 'ENUM_PAYLOAD_52',
    'optionalRecordStorage': 'OPTIONAL_RECORD_1236',
    'optionalRecordLookup': 'OPTIONAL_LOOKUP_root_missing',
    'optionalJsonLookup': ['OPTIONAL_JSON_named_null_missing', 'OPTIONAL_JSON_closure_null_missing',
                           'OPTIONAL_JSON_missing'],
    'optionalGenericLookup': 'OPTIONAL_GENERIC_named_closure_missing_missing',
    'taskRejectionCatch': 'TASK_REJECTION_CATCH_OK',
    'exceptionCleanupPaths': 'EXCEPTION_CLEANUP_PATHS_OK',
    'exceptionCleanupRoots': 'EXCEPTION_CLEANUP_ROOTS_OK',
    'repeatedDiscardInitializers': ['DISCARD_1', 'DISCARD_2', 'DISCARDS_DONE'],
    'siblingImplicitReceiver': 'SIBLING_RECEIVER_41',
    'receiverEvaluationOrder': ['RECEIVER_EVALUATED', 'ARGUMENT_EVALUATED', 'RECEIVER_ORDER_41'],
    'receiverAliasRead': 'RECEIVER_ALIAS_82',
    'shadowedMethodGenericBody': 'GENERIC_SHADOW_BODY_OK',
    'shadowedMethodGenericCall': 'GENERIC_CALL_ok',
    'distinctMethodGenericCall': 'GENERIC_CALL_ok',
    'shadowedMethodGenericReturn': None,
    'immutableReceiverMutation': None,
    'forwardGenericImpl': 'FORWARD_GENERIC_IMPL_41',
    'genericTwoInstances': ['GENERIC_INT_41', 'GENERIC_STRING_ok'],
    'genericFiniteRecursion': [*[f'GENERIC_STEP_{step}' for step in range(8, -1, -1)], 'GENERIC_RECURSION_41'],
    'genericClosures': ['GENERIC_CLOSURE_INT_41', 'GENERIC_CLOSURE_STRING_ok'],
    'genericNestedArrays': ['GENERIC_ARRAY_INT_41', 'GENERIC_ARRAY_STRING_ok'],
    'genericPhantomArguments': 'GENERIC_PHANTOM_82',
    'forwardNamespaceResult': 'FORWARD_NAMESPACE_41',
    'forwardOverloadResult': 'FORWARD_OVERLOAD_41',
    'duplicateStructMethod': None,
    'mismatchedReceiver': None,
    'missingAnnotatedReturn': None,
    'mixedUnitValueReturn': None,
    'recursiveInferredResult': None,
}


NEGATIVE_DIAGNOSTICS = {
    'shadowedMethodGenericReturn': 'return type mismatch',
    'immutableReceiverMutation': "cannot assign to immutable binding 'self'",
    'mismatchedReceiver': 'method receiver type does not match its owner struct',
    'duplicateStructMethod': 'struct method already declared',
    'missingAnnotatedReturn': 'must return a value',
    'mixedUnitValueReturn': 'returning value from void function',
    'recursiveInferredResult': 'recursive inferred function result requires an explicit return type',
}


def negative_output_matches(name, stdout, stderr):
    """Require the owning semantic diagnostic and no user-visible effects."""
    return (NEGATIVE_DIAGNOSTICS[name] in stderr.lower()
            and stdout.splitlines() == [])


def expected_output(label, marker, artifact):
    effects = [marker] if isinstance(marker, str) else marker
    if label == 'check':
        return []
    if label in ('run-source', 'run-artifact'):
        return effects
    if label == 'build':
        return ['=== Build Succeeded ===',
                '  Checked program: ' + str(artifact)]
    raise ValueError('Unknown verification command')


def output_matches(stdout, label, marker, artifact):
    return stdout.splitlines() == expected_output(label, marker, artifact)


def command(argv, root, name, environment):
    record = {'argv': argv, 'passed': False}
    process = None
    out_path, err_path = root / (name + '.stdout.log'), root / (name + '.stderr.log')
    try:
        with out_path.open('w') as out, err_path.open('w') as err:
            process = subprocess.Popen(argv, cwd=root, env=environment,
                                       stdout=out, stderr=err, start_new_session=True)
            record['pid'] = process.pid
            record['exitCode'] = process.wait(timeout=20)
            record['completed'] = True
            record['passed'] = True
    except BaseException as error:
        record.update(error=repr(error), passed=False)
        if isinstance(error, (KeyboardInterrupt, SystemExit)):
            raise
    finally:
        old_mask = signal.pthread_sigmask(signal.SIG_BLOCK, {signal.SIGINT})
        try:
            if process is not None:
                retire(process, record)
            if signal.SIGINT in signal.sigpending():
                record.update(passed=False, interruptedDuringCleanup=True)
            (root / (name + '.json')).write_text(json.dumps(record, indent=2) + '\n')
        finally:
            signal.pthread_sigmask(signal.SIG_SETMASK, old_mask)
    return record, out_path.read_text(), err_path.read_text()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--vj', type=Path, required=True)
    parser.add_argument('--evidence', type=Path, required=True)
    args = parser.parse_args()
    args.vj = args.vj.resolve()
    args.evidence = args.evidence.resolve()
    args.evidence.mkdir(parents=True, exist_ok=False)
    fixture = REPO / 'tests/integration/semanticUnitResults'
    paths = [*sorted(p for p in fixture.rglob('*') if p.is_file()), args.vj,
             Path(__file__).resolve(), REPO / 'scripts/benchmarks/check_vjblog_d14k_products.py']
    paths.extend(p for p in args.vj.parent.parent.rglob('*') if p.is_file())
    pins = {str(p): digest(p) for p in paths}
    (args.evidence / 'input-identities.json').write_text(json.dumps(pins, indent=2) + '\n')
    environment = {key: value for key, value in os.environ.items() if key in ('HOME', 'USER', 'LOGNAME', 'TMPDIR')}
    environment['PATH'] = '/usr/bin:/bin:/usr/sbin:/sbin'
    info = json.loads(subprocess.check_output([str(args.vj), 'build-info'], env=environment, text=True))
    (args.evidence / 'build-info.json').write_text(json.dumps(info, indent=2) + '\n')
    results = []
    for name, marker in CASES.items():
        root = args.evidence / name
        root.mkdir()
        source = fixture / (name + '.vj')
        artifact = root / 'program.vjp'
        artifact_sha = None
        commands = [('check', [str(args.vj), 'check', str(source)]),
                    ('run-source', [str(args.vj), 'run', str(source)]),
                    ('build', [str(args.vj), 'build', str(source), '--emit', 'program', '-o', str(artifact)])]
        if marker is not None:
            commands.append(('run-artifact', [str(args.vj), 'run', str(artifact)]))
        for label, argv in commands:
            if label == 'run-artifact' and (artifact_sha is None or digest(artifact) != artifact_sha):
                results.append({'case': name, 'command': label, 'passed': False, 'error': 'No unchanged admitted artifact'})
                (args.evidence / 'results.json').write_text(json.dumps(results, indent=2) + '\n')
                continue
            record, stdout, stderr = command(argv, root, label, environment)
            correct_exit = record.get('exitCode') == 0 if marker is not None else record.get('exitCode', 0) != 0
            passed = record['passed'] and correct_exit and 'FORBIDDEN_UNIT_EFFECT' not in stdout
            if marker is not None:
                passed = passed and output_matches(stdout, label, marker, artifact)
                if label == 'build' and passed:
                    artifact_sha = digest(artifact)
                    (root / 'artifact-identity.json').write_text(json.dumps({'path': str(artifact),
                        'sha256': artifact_sha, 'buildReceipt': 'build.json'}, indent=2) + '\n')
                elif label == 'run-artifact':
                    passed = passed and digest(artifact) == artifact_sha
            else:
                passed = passed and negative_output_matches(name, stdout, stderr)
            result = {'case': name, 'command': label, 'passed': passed}
            results.append(result)
            (args.evidence / 'results.json').write_text(json.dumps(results, indent=2) + '\n')
    unchanged = all(digest(Path(path)) == sha for path, sha in pins.items())
    summary = {'passed': unchanged and all(r['passed'] for r in results), 'inputsUnchanged': unchanged,
               'commands': len(results), 'passedCommands': sum(r['passed'] for r in results)}
    (args.evidence / 'final-result.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(json.dumps(summary))
    if not summary['passed']:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
