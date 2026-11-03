"""Renew current comparator correctness using immutable VJ and SDK generations."""
from pathlib import Path
import argparse
import json
import sys
import tarfile

import native_performance as shared

m = shared.m
ROOT = m.ROOT
STAGE = ROOT / 'docs/plan/evidence/current-native-linux-x86-d73-parity-20261026T6'
COMPLETED = ROOT / 'docs/plan/evidence/current-native-linux-x86-d73-parity-20261026T5'
COMPLETED_SHA = '8a12cb0f67ad7b904ee8a0315183d7f71c1cfad2944b55907a8de43ba3e0e889'
COMPLETED_MANIFEST_SHA = '4214bf23e875b66ed227cce6c8538270d1a1cd9fc28d6ac47a9c113ccbecd160'
REUSED_ROLES = ['paired-computation', 'paired-http', 'paired-blog-source', 'paired-blog-program', 'paired-blog-aot']
STRESS = ROOT / 'docs/plan/evidence/current-native-linux-x86-d73-blog-correctness-20261026T3'
STRESS_SHA = '8873f9891d209aeaca7f06dd9b72f72d4935f33448348ef7ee489cd735a66fa4'
INVENTORY_SHA = '5fa6de5948b57fca42f7553c48c254b8fd710bfd6f2a9fe21e57ea2cadb9aefb'
SOURCES = ['benchmarks/' + name for name in shared.BENCHMARK_SOURCES]
SOURCES += ['benchmarks/' + name for name in ['run_vjblog_api_baseline.mjs',
    'vjblog_response_contract.mjs', 'vjblog_mutation_contract.mjs', 'vjblog_admin_read_contract.mjs',
    'sqlite_profile_contract.mjs', 'vjblog_ordinary_acquisition.test.mjs', 'server_port_plan.test.mjs']]


def overlay_current_verifiers(control):
    baseline = {**control['coreMembers'], **control['extraMembers']}
    paths = list((m.CONTROL / 'checks/product').glob('*.py'))
    paths += [m.CONTROL / 'maintenance' / name for name in ['native_blog.py', 'native_performance.py',
        'native_parity.py', 'native_parity_continue.py', 'blog_fixtures.py', 'native_correctness_renewal.py']]
    paths += [m.CONTROL.parent / 'benchmarks/http' / name for name in
              ['nodeVjblogDatabase.mjs', 'nodeVjblogDatabase.test.mjs']]
    paths += [m.CONTROL.parent / 'docs/plan/metrics/active-correctness-admission.json']
    paths += [m.CONTROL.parent / 'tests/unit' / name for name in ['test_blog_concurrency_correctness.py',
        'test_correctness_admission.py', 'test_current_correctness_evidence.py', 'test_native_correctness_renewal.py',
        'test_native_performance.py', 'test_worker_equivalence_oracle.py']]
    overlays = {}
    for source in paths:
        relative = source.relative_to(m.CONTROL.parent)
        target = ROOT / relative
        before = m.sha(target) if target.exists() else None
        m.require(not target.is_symlink() and before == baseline.get(str(target)),
                  'current correctness overlay baseline differs: ' + str(target))
        m.require(source.is_file() and source.resolve(strict=True) == source and
                  source.stat().st_size <= 1048576, 'unbounded correctness overlay')
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(source.read_bytes())
        overlays[str(target)] = {'before': before, 'after': m.sha(target)}
    m.require(str(ROOT / 'scripts/checks/product/check_blog_concurrency_correctness.py') in overlays,
              'mandatory concurrency checker overlay is missing')
    return overlays


def completed_cohorts():
    sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
    from correctness_evidence import EvidenceSet
    path=COMPLETED/'manifest-paired-blog-aot.json'
    m.require(m.sha(path)==COMPLETED_MANIFEST_SHA, 'completed correctness manifest differs')
    evidence=EvidenceSet(path,m.B,m.TARGET)
    m.require(evidence.manifest_sha256==COMPLETED_MANIFEST_SHA, 'completed manifest changed during authentication')
    evidence.track(path,COMPLETED_MANIFEST_SHA)
    for role in REUSED_ROLES:
        evidence.cohort(role)
    evidence.verify_unchanged()
    return {role:evidence.manifest['cohorts'][role] for role in REUSED_ROLES}


def prepare(bundle, partial, full, node, bootstrap, stress_archive, inventory, completed_archive=None):
    restored = shared.restore_frozen_environment(bundle, partial, full, node, bootstrap,
                                                  stage=STAGE, sources=SOURCES)
    m.require(m.sha(inventory) == INVENTORY_SHA, 'reviewed stress inventory differs')
    shared.c.restore_partial(stress_archive, destination=STRESS, expected_bytes=23031295,
        expected_sha=STRESS_SHA, expanded_budget=134217728)
    shared.c.authenticate_retained_producers(STRESS)
    shared.c.restore_partial(completed_archive,destination=COMPLETED,expected_bytes=15286856,
        expected_sha=COMPLETED_SHA,expanded_budget=402653184)
    for name in ['home', 'tmp']:
        (STAGE / name).mkdir()
    env = {'PATH': str(m.NODE_ROOT / 'bin') + ':' + str(m.PYTHON / 'bin') + ':/usr/local/bin:/usr/bin:/bin',
        'HOME': str(STAGE / 'home'), 'TMPDIR': str(STAGE / 'tmp'), 'LANG': 'C.UTF-8',
        'PYTHONDONTWRITEBYTECODE': '1', 'VJ_ALLOW_CANDIDATE_CORRECTNESS': '1',
        'VJ_STARTUP_TRACE_MAX_BYTES': '4194304', 'VJ_STARTUP_TRACE_MAX_EVENTS': '32768'}
    m.node_probe(env)
    m.share_retired_prerequisite(env)
    overlays = overlay_current_verifiers(restored['control'])
    reused=completed_cohorts()
    m.controller_files(env)
    commands=json.loads((STAGE/'commands.json').read_text())
    commands={role:record for role,record in commands.items() if role in ['prerequisite','paired-worker','paired-drain']}
    (STAGE/'commands.json').write_text(json.dumps(commands,indent=2)+'\n')
    runner = STAGE / 'run_all.py'
    original = runner.read_text()
    marker = "run_role(role,[sys.executable,'-B',str(S/'acquire_role.py'),role,str(prior)]);prior=S/('manifest-'+role+'.json')"
    m.require(marker in original, 'current role controller boundary differs')
    verify = "\n if role=='prerequisite':\n  assert json.loads((S/'prerequisite/gate.json').read_text())['checks']==json.loads(Path(" + repr(str(m.T2 / 'vj-prerequisite.json')) + ").read_text())['checks'],'unchanged VJ raw semantics differ'"
    runner.write_text(original.replace(marker, marker + verify))
    retained_inventory = STAGE / 'blog-concurrency-inventory.json'
    retained_inventory.write_bytes(inventory.read_bytes())
    with tarfile.open(bundle) as package:
        data = package.extractfile('control.json').read()
    source_control = STAGE / 'original-source-control.json'
    source_control.write_bytes(data)
    m.require(m.sha(source_control) == 'f87b7d9de605f6d3e07a3d36e3353bb67917e7387a11a43289af80bbd20a0b83',
              'original source transport control differs')
    manifest = json.loads((STAGE / 'manifest.json').read_text())
    manifest['cohorts'].update(reused)
    manifest['blogConcurrency'] = {'root': str(STRESS), 'inventory': {
        'path': str(retained_inventory), 'sha256': INVENTORY_SHA},
        'sourceControl': {'path': str(source_control), 'sha256': m.sha(source_control)}}
    (STAGE / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    m.write(STAGE / 'current-source-overlay.json', overlays)
    m.write(STAGE / 'completed-cohort-reuse.json', {'originalRun':40260407911,
        'originalArchiveSha256':COMPLETED_SHA,'cohorts':reused,'rawReexecution':False,
        'originalWorkerFailure':'expected sanitized SQLITE_CONSTRAINT_TRIGGER diagnostic rejected by old oracle'})
    covered = {**restored['control']['coreMembers'], **restored['control']['extraMembers']}
    covered.update({name: record['after'] for name, record in restored['overlays'].items()})
    covered.update({name: record['after'] for name, record in overlays.items()})
    m.write(STAGE / 'source-package-members.json', covered)
    m.write(STAGE / 'dependency-package-inputs.json', json.loads((shared.FULL / 'dependency-package-inputs.json').read_text()))
    m.write(STAGE / 'authorization.json', {'scope': 'current correctness only; all routine goal-aligned verification authorized',
        'performance': 'not run', 'fullGateAdmission': 'suspended until current gate and review pass'})
    m.write(STAGE / 'budget.json', {'retainedBudgetBytes': shared.BUDGET, 'retirementReserveBytes': 33554432,
        'stressReadOnlyBudgetBytes': 134217728, 'outerDeadlineSeconds': 3000, 'compilerRebuild': False,
        'dependencyInstall': False, 'vjRawCohortsReused': 13,'pairedRawCohortsReused':5,
        'completedPacketReadOnlyBudgetBytes':402653184})
    inputs = {str(path): m.sha(path) for path in [Path(__file__).resolve(),
        STAGE / 'commands.json', STAGE / 'manifest.json', STAGE / 'blog-concurrency-inventory.json', source_control,
        STAGE / 'current-source-overlay.json', STAGE / 'source-package-members.json', STAGE / 'budget.json', STAGE / 'authorization.json',
        STAGE / 'completed-cohort-reuse.json',
        STAGE / 'acquire_role.py', STAGE / 'acquisition_host.py', STAGE / 'run_all.py', STAGE / 'gate.py']}
    inputs.update({name: record['after'] for name, record in overlays.items()})
    inputs.update({name: record['after'] for name, record in restored['overlays'].items()})
    m.write(STAGE / 'producer-inputs.json', inputs)
    m.snapshot_producers(inputs)
    m.write(STAGE / 'prepared.json', {'status': 'ready-current-correctness; freeze SDK and stress packet before run',
        'producerSha256': m.PRODUCER, 'performance': 'not acquired'})
    print('Current correctness prepared without compiling or installing dependencies.', flush=True)


def run():
    shared.native_platform()
    shared.require_read_only_inputs()
    records = [line.split() for line in Path('/proc/self/mountinfo').read_text().splitlines()]
    for packet in [STRESS,COMPLETED]:
        m.require(any(row[4] == str(packet) and 'ro' in row[5].split(',') for row in records),
                  'retained packet must be read-only before current gate acquisition')
    m.S = STAGE
    inputs = json.loads((STAGE / 'producer-inputs.json').read_text())
    refs = json.loads((STAGE / 'producer-snapshot-references.json').read_text())
    m.verify_producers(inputs, refs)
    dep = m.load('renewal_dependencies', ROOT / 'scripts/lib/maintenance/dependency_archive.py')
    manifests, frozen = shared.retained_dependencies(dep)
    owner = m.load('renewal_owner', ROOT / 'scripts/lib/maintenance/bounded_acquisition.py')
    commands = json.loads((STAGE / 'commands.json').read_text())
    env = commands['prerequisite'][1]
    m.owned('current-correctness', [sys.executable, '-B', str(STAGE / 'run_all.py')],
            env, owner, budget=shared.BUDGET, timeout=3000)
    shared.retained_dependencies(dep)
    m.verify_producers(inputs, refs)
    gate = json.loads((STAGE / 'full-replacement-gate.json').read_text())
    m.require(gate.get('fullReplacementGate') is True and gate['checks']['blogConcurrency']['validatedResponses'] == 262144,
              'current full correctness gate is incomplete')
    runtime = json.loads((shared.c.PARTIAL / 'dependencies/official-node-runtime.json').read_text())['files']
    m.verify_official_node_unchanged(runtime)
    covered = {'coreMembers': json.loads((STAGE / 'source-package-members.json').read_text()), 'extraMembers': {}}
    m.reconcile_inputs(covered, manifests[0][1]['files'], manifests[1][1]['files'], runtime,
                       dependency_stage=shared.c.PARTIAL)
    m.write(STAGE / 'state.json', {'status': 'current-full-correctness-complete; independent review pending',
        'producerSha256': m.PRODUCER, 'fullReplacementGate': True, 'performance': 'not acquired',
        'admission': 'still suspended until independent review'})
    print('Current full correctness and required concurrent Blog regression passed.', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['prepare', 'run'])
    for name in ['bundle', 'partial-archive', 'full-archive', 'node-distribution', 'bootstrap-receipt',
                 'stress-archive', 'stress-inventory', 'completed-archive']:
        parser.add_argument('--' + name, type=Path)
    args = parser.parse_args()
    if args.mode == 'prepare':
        prepare(args.bundle, args.partial_archive, args.full_archive, args.node_distribution,
                args.bootstrap_receipt, args.stress_archive, args.stress_inventory,args.completed_archive)
    else:
        run()
