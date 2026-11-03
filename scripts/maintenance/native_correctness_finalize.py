"""Finalize retained native correctness and dependency closure without applications."""
from pathlib import Path
import argparse
import copy
import json
import sys

import native_correctness_renewal as renewal

shared=renewal.shared
m=shared.m
ROOT=m.ROOT
STAGE=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-parity-20261026T9'
CURRENT=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-parity-20261026T6'
CURRENT_ARCHIVE_SHA='b0a424f92ab843eebc6d27db67f6f974af824bfae695d92837ac9aad93d06fb2'
CURRENT_GATE_SHA='ddfc2c318eee4d6decae2c562e887a49a6bde32ca2eb2fb4166c533dc0533d28'
CURRENT_MANIFEST_SHA='94bd53af1e955c968256854551abe50997a8b8f076b77a40a5b0c3f49f0641b3'
PACKETS=[renewal.COMPLETED,CURRENT,renewal.STRESS]


def prepare(bundle,partial,full,node,bootstrap,stress,completed,current):
    restored=shared.restore_frozen_environment(bundle,partial,full,node,bootstrap,stage=STAGE,sources=renewal.SOURCES)
    for archive,destination,size,expected,budget in [
            (stress,renewal.STRESS,23031295,renewal.STRESS_SHA,134217728),
            (completed,renewal.COMPLETED,15286856,renewal.COMPLETED_SHA,402653184),
            (current,CURRENT,9469259,CURRENT_ARCHIVE_SHA,134217728)]:
        shared.c.restore_partial(archive,destination=destination,expected_bytes=size,expected_sha=expected,expanded_budget=budget)
        shared.c.authenticate_retained_producers(destination)
    overlays=renewal.overlay_current_verifiers(restored['control'])
    overlays.update(overlay_finalization_sources(restored['control']))
    manifest=(CURRENT/'manifest-paired-drain.json').read_bytes()
    import hashlib
    m.require(hashlib.sha256(manifest).hexdigest()==CURRENT_MANIFEST_SHA,'retained complete manifest differs')
    (STAGE/'manifest-paired-drain.json').write_bytes(manifest)
    for name in ['home','tmp']:(STAGE/name).mkdir()
    driver=STAGE/'replay.py'
    driver.write_text('import sys\nsys.path.insert(0,'+repr(str(Path(__file__).resolve().parent))+')\nfrom native_correctness_finalize import replay\nreplay()\n')
    covered={**restored['control']['coreMembers'],**restored['control']['extraMembers']}
    for group in [json.loads((STAGE/'verification-tool-overlay.json').read_text()),restored['overlays'],overlays]:
        covered.update({name:record['after']for name,record in group.items()})
    m.write(STAGE/'source-package-members.json',covered)
    m.write(STAGE/'dependency-package-inputs.json',json.loads((shared.FULL/'dependency-package-inputs.json').read_text()))
    m.write(STAGE/'budget.json',{'retainedBudgetBytes':134217728,'deadlineSeconds':600,
        'immutablePackets':[str(path)for path in PACKETS],'applicationsRun':0,'performance':'not acquired'})
    paths=[Path(__file__).resolve(),Path(renewal.__file__).resolve(),Path(shared.__file__).resolve(),
        Path(m.__file__).resolve(),Path(shared.c.__file__).resolve(),
        STAGE/'source-package-members.json',STAGE/'manifest-paired-drain.json',STAGE/'budget.json',
        STAGE/'dependency-package-inputs.json',driver]
    paths += [ROOT/'scripts/lib/maintenance'/name for name in
              ['bounded_acquisition.py','dependency_archive.py','repository_lock.py']]
    inputs={str(path):m.sha(path)for path in paths}
    inputs.update({name:record['after']for name,record in overlays.items()})
    inputs.update({name:record['after']for name,record in restored['overlays'].items()})
    m.write(STAGE/'producer-inputs.json',inputs);m.snapshot_producers(inputs)
    m.write(STAGE/'prepared.json',{'status':'ready-for-retained-evidence-only-finalization','applicationsRun':0})
    print('Retained complete correctness prepared; no application acquisition.',flush=True)


def overlay_finalization_sources(control):
    baseline={**control['coreMembers'],**control['extraMembers']};overlays={}
    names=['scripts/maintenance/native_correctness_finalize.py',
           'tests/unit/test_native_parity.py','tests/unit/test_native_blog.py',
           'tests/unit/test_native_correctness_finalize.py']
    for name in names:
        source=m.CONTROL.parent/name;target=ROOT/name
        before=m.sha(target)if target.exists()else None
        m.require(not target.is_symlink()and before==baseline.get(str(target))
            and source.resolve(strict=True)==source and source.stat().st_size<=1048576,
            'standalone finalization regression source differs')
        target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(source.read_bytes())
        overlays[str(target)]={'before':before,'after':m.sha(target)}
    return overlays


def require_unchanged_semantics(checks,previous):
    # Only these reviewed maintenance owners differ from the pinned original T6 gate.
    approved={
        'native_parity.py':('8965e959118fedb6912a563d8b70a3b23d5487ff6dd21e84c52bcb22a6a828d1',
                            'a202f3609f134e434d8db773e931d2b86e1a4c6164afb2e614b1c8dddd168a68'),
        'native_blog.py':('b8336e881962c57962db58677b775cf20ddbb7b343190e7700d65e98ba0e9a36',
                          '89be6e5545cdf8ed96fa44ea6d55029f29f5b54c5089ab4d7ac27c88aee63a38')}
    comparable=copy.deepcopy(checks)
    for name,(before,after)in approved.items():
        path=str(ROOT/'scripts/maintenance'/name)
        m.require(previous['blogConcurrency']['replayerInputs'][path]==before
            and checks['blogConcurrency']['replayerInputs'][path]==after,
            'reviewed maintenance replayer generation differs')
        comparable['blogConcurrency']['replayerInputs'][path]=before
    m.require(comparable==previous,'retained semantic predicates changed')


def replay():
    shared.native_platform();shared.require_read_only_inputs();m.S=STAGE
    mounts=[line.split()for line in Path('/proc/self/mountinfo').read_text().splitlines()]
    for path in PACKETS:
        m.require(any(row[4]==str(path)and'ro'in row[5].split(',')for row in mounts),'retained packet must be read-only')
    inputs=json.loads((STAGE/'producer-inputs.json').read_text())
    refs=json.loads((STAGE/'producer-snapshot-references.json').read_text());m.verify_producers(inputs,refs)
    dep=m.load('finalization_dependencies',ROOT/'scripts/lib/maintenance/dependency_archive.py')
    manifests,_=shared.retained_dependencies(dep)
    runtime=json.loads((shared.c.PARTIAL/'dependencies/official-node-runtime.json').read_text())['files']
    m.verify_official_node_unchanged(runtime)
    sys.path.insert(0,str(ROOT/'scripts/checks/product'))
    from correctness_evidence import EvidenceSet
    from check_vj_full_replacement_correctness_gate import check
    evidence=EvidenceSet(STAGE/'manifest-paired-drain.json',m.B,m.TARGET)
    m.require(evidence.manifest_sha256==CURRENT_MANIFEST_SHA,'retained manifest changed during authentication')
    old=evidence.read_pinned(CURRENT/'full-replacement-gate.json',CURRENT_GATE_SHA)
    m.require(old['verifierInputs']==evidence.verifier_inputs,'current semantic verifier identity differs')
    checks=check(evidence)
    require_unchanged_semantics(checks,old['checks'])
    covered={'coreMembers':json.loads((STAGE/'source-package-members.json').read_text()),'extraMembers':{}}
    m.reconcile_inputs(covered,manifests[0][1]['files'],manifests[1][1]['files'],runtime,
                       dependency_stage=shared.c.PARTIAL)
    shared.retained_dependencies(dep);m.verify_official_node_unchanged(runtime);m.verify_producers(inputs,refs)
    closure=STAGE/'dependency-closure.json';evidence.track(closure,m.sha(closure))
    evidence.publish(STAGE/'full-replacement-gate.json',{'status':'passed-full-replacement-correctness',
        'fullReplacementGate':True,'nodeComparisons':'retained correctness-only; no applications acquired',
        'performance':'unknown','checks':checks,'originalCurrentGate':{'path':str(CURRENT/'full-replacement-gate.json'),'sha256':CURRENT_GATE_SHA},
        'dependencyClosure':{'path':str(closure),'sha256':m.sha(closure)},'applicationsAcquired':0})
    m.write(STAGE/'state.json',{'status':'complete-current-full-correctness-and-dependency-closure; independent review pending',
        'producerSha256':m.PRODUCER,'fullReplacementGate':True,'applicationsAcquired':0,'performance':'not acquired',
        'gateSha256':m.sha(STAGE/'full-replacement-gate.json')})
    print('Current full correctness and dependency closure passed from retained bytes; no applications acquired.',flush=True)


def run():
    shared.native_platform();m.S=STAGE
    inputs=json.loads((STAGE/'producer-inputs.json').read_text())
    refs=json.loads((STAGE/'producer-snapshot-references.json').read_text());m.verify_producers(inputs,refs)
    owner=m.load('finalizer_bounded_owner',ROOT/'scripts/lib/maintenance/bounded_acquisition.py')
    environment={'PATH':str(m.NODE_ROOT/'bin')+':'+str(m.PYTHON/'bin')+':/usr/local/bin:/usr/bin:/bin',
        'HOME':str(STAGE/'home'),'TMPDIR':str(STAGE/'tmp'),'LANG':'C.UTF-8','PYTHONDONTWRITEBYTECODE':'1'}
    m.owned('retained-evidence-replay',[sys.executable,'-B',str(STAGE/'replay.py')],environment,
            owner,budget=134217728,timeout=600)
    m.verify_producers(inputs,refs)
    print('Retained correctness finalizer exited cleanly within its declared quota.',flush=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('mode',choices=['prepare','run'])
    for name in ['bundle','partial-archive','full-archive','node-distribution','bootstrap-receipt','stress-archive','completed-archive','current-archive']:
        parser.add_argument('--'+name,type=Path)
    args=parser.parse_args()
    if args.mode=='prepare':prepare(args.bundle,args.partial_archive,args.full_archive,args.node_distribution,
        args.bootstrap_receipt,args.stress_archive,args.completed_archive,args.current_archive)
    else:run()
