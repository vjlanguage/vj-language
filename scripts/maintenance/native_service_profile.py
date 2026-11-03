"""Acquire native ordinary-configuration diagnostic tiers without performance comparisons."""
from pathlib import Path
import argparse
import importlib
import json
import os
import platform
import sys
import time
import native_blog as blog
import native_correctness_renewal as renewal

shared=blog.shared
m=shared.m
ROOT=m.ROOT
STAGE=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-ordinary-tier-profile-20261026T2'
BUDGET=268435456
DEADLINE=900
CASES=[lane+'/'+name for lane in ['source','program','aot']for name in ['express','blog/migration','blog/api','blog/worker']]


def environment():
    return {'PATH':str(m.NODE_ROOT/'bin')+':'+str(m.PYTHON/'bin')+':/usr/local/bin:/usr/bin:/bin',
        'HOME':str(STAGE/'home'),'TMPDIR':str(STAGE/'tmp'),'LANG':'C.UTF-8','PYTHONDONTWRITEBYTECODE':'1',
        'VJ_STARTUP_TRACE_MAX_BYTES':'4194304','VJ_STARTUP_TRACE_MAX_EVENTS':'32768',
        'VJBLOG_WORKER_FEEDBACK_WAIT_SECONDS':'20.2'}


def command():
    return [sys.executable,'-B',str(ROOT/'scripts/checks/product/check_vj_service_correctness.py'),str(m.B),
        '--evidence',str(STAGE/'service'),'--diagnostic-tiers','--no-gc-stress']


def prepare(bundle,partial,full,node,bootstrap,fixture_archive):
    shared.native_platform()
    restored=shared.restore_frozen_environment(bundle,partial,full,node,bootstrap,stage=STAGE,sources=renewal.SOURCES)
    overlays=renewal.overlay_current_verifiers(restored['control']);blog.blog_fixtures.restore(fixture_archive)
    for name in ['home','tmp']:(STAGE/name).mkdir()
    env=environment();m.node_probe(env);gate=shared.qualify();m.share_retired_prerequisite(env)
    m.write(STAGE/'command.json',{'command':command(),'environment':env})
    m.write(STAGE/'plan.json',{'status':'prepared; diagnostic only','producerSha256':m.PRODUCER,
        'fullGate':gate,'performanceScoresExcluded':True,'nodeComparisons':'not run',
        'cases':CASES,'budgetBytes':BUDGET,'retirementReserveBytes':33554432,'deadlineSeconds':DEADLINE,
        'gcStress':False,'coordinatedTierOverride':False,'samplingPeriod':4096,
        'allowedRoots':list(map(str,restored['allowed'])),'bootstrap':restored['bootstrap']})
    m.write(STAGE/'environment.json',{'kernel':platform.uname()._asdict(),'cpuCount':os.cpu_count(),
        'recordedAtUnixSeconds':time.time(),'sourceInventorySha256':m.sha(m.T1/'program-inputs.json'),
        'producerSha256':m.PRODUCER,'targetTriple':m.TARGET})
    paths=[Path(__file__).resolve(),Path(__file__).resolve().parents[2]/'tests/unit/test_native_service_profile.py',
        STAGE/'command.json',STAGE/'plan.json',STAGE/'environment.json',Path(gate['path']),
        ROOT/'scripts/checks/product/check_vj_service_correctness.py',
        ROOT/'scripts/lib/maintenance/bounded_acquisition.py',ROOT/'scripts/lib/maintenance/dependency_archive.py',
        ROOT/'scripts/lib/maintenance/repository_lock.py']
    inputs={str(path):m.sha(path)for path in paths}
    for group in [restored['overlays'],overlays]:inputs.update({path:record['after']for path,record in group.items()})
    # Controllers execute from the independently reviewed control checkout.
    for name in ['native_blog.py','native_performance.py','native_parity.py','native_parity_continue.py',
                 'native_parity_bootstrap.py','native_correctness_renewal.py','blog_fixtures.py']:
        path=Path(__file__).with_name(name);inputs[str(path)]=m.sha(path)
    m.write(STAGE/'producer-inputs.json',inputs);m.snapshot_producers(inputs)


def load_checker():
    # Use normal import semantics: the checker owns dataclass module registration
    # and resolves its relative maintenance helpers from the restored source root.
    path=ROOT/'scripts/checks/product';sys.path.insert(0,str(path))
    checker=importlib.import_module('check_vj_service_correctness')
    m.require(Path(checker.__file__).resolve()==path/'check_vj_service_correctness.py',
        'Canonical diagnostic checker owner differs')
    return checker


def ordinary_case(profile,record,cost_path,verify):
    env=record['environment']
    forbidden=['VJ_COMPONENT_GC_STRESS','VJ_VM_BASELINE_TIER','VJ_VM_MID_TIER',
        'VJ_VM_BASELINE_TIER_TRACE_FILE','VJ_COMPONENT_TIER_COUNTER_ONLY']
    m.require(not any(key in env for key in forbidden),'Diagnostic used a nonordinary tier or GC control')
    m.require(record['command'][:2]==[str(m.B),'run']and
        env.get('VJ_COMPONENT_COST_PROFILE_FILE')==str(cost_path)and env.get('VJ_COMPONENT_COST_SAMPLE_PERIOD')=='4096',
        'Ordinary diagnostic command or cost owner differs')
    m.require(profile['schema'] in {'vj-component-cost/v15','vj-component-cost/v16','vj-component-cost/v17',
        'vj-component-cost/v18','vj-component-cost/v19','vj-component-cost/v20',
        'vj-component-cost/v21'}
        and profile['measurementMode']=='sampled-inclusive-phases'
        and profile['samplingPeriod']==4096 and profile['performanceScoresExcluded']is True,
        'Diagnostic sampling identity differs')
    observed=verify(profile,record['pid']);tiers=observed['tiers'];execution=profile['execution']
    rooted=sum(tiers[name]['instructions']for name in ['baseline','jit','optimized'])
    native=execution['nativeInstructions'];checked=execution['checkedInstructions']
    # Checked dispatch excludes terminators, while native budget consumption
    # includes branches. Equality of native totals cannot establish a shared
    # checked/native partition or a meaningful checked share.
    return {'processId':record['pid'],'tiers':tiers,'checkedDispatchedInstructions':checked,
        'checkedCfgBudgetSteps':None,'nativeCfgBudgetSteps':native,
        'rootedCatalogBudgetSteps':rooted,'rootedCatalogMatchesNativeBudget':rooted==native,
        'budgetPartitionVerified':False,'checkedBudgetShare':None,
        'traceAndBorrowedOverlapNative':True,'sampledInclusivePhases':profile['phases'],
        'phaseTimesOverlap':profile['phaseTimesOverlap'],'samplingPeriod':profile['samplingPeriod'],
        'performanceScoresExcluded':True}


def run():
    shared.native_platform();m.S=STAGE;m.BUDGET=BUDGET
    shared.require_read_only_inputs();plan=json.loads((STAGE/'plan.json').read_text());gate=shared.qualify()
    m.require(plan['fullGate']==gate and plan['cases']==CASES and plan['budgetBytes']==BUDGET
        and plan['deadlineSeconds']==DEADLINE and plan['gcStress']is False and plan['coordinatedTierOverride']is False,
        'Prepared diagnostic scope differs')
    mounts=[line.split()for line in Path('/proc/self/mountinfo').read_text().splitlines()]
    m.require(any(row[4]==str(Path(gate['path']).parent)and'ro'in row[5].split(',')for row in mounts),
        'Current correctness evidence must be read-only')
    inputs=json.loads((STAGE/'producer-inputs.json').read_text());refs=json.loads((STAGE/'producer-snapshot-references.json').read_text())
    m.verify_producers(inputs,refs)
    dep=m.load('ordinary_profile_dependencies',ROOT/'scripts/lib/maintenance/dependency_archive.py')
    shared.retained_dependencies(dep)
    record=json.loads((STAGE/'command.json').read_text());m.require(record=={'command':command(),'environment':environment()},'Ordinary diagnostic command changed')
    checker=load_checker()
    owner=m.load('ordinary_profile_owner',ROOT/'scripts/lib/maintenance/bounded_acquisition.py')
    m.owned('ordinary-service',record['command'],record['environment'],owner,budget=BUDGET,timeout=DEADLINE)
    acceptance=json.loads((STAGE/'service/acceptance.json').read_text())
    m.require(acceptance['status']=='passed-scoped'and acceptance['inputStability']=='verified'
        and acceptance['diagnosticTiers']is True and all(acceptance[key]is False for key in
            ['coordinatedTiers','baselineTierOnly','midTierOnly','gcStress','functionTiming']),
        'Ordinary service correctness or diagnostic scope differs')
    observed={}
    found={str(p.parent.relative_to(STAGE/'service'))for p in (STAGE/'service').rglob('cost.json')}
    m.require(found==set(CASES),'Twelve complete diagnostic profiles required')
    for case in CASES:
        path=STAGE/'service'/case/'cost.json';metadata=json.loads(path.with_name('command.json').read_text())
        observed[case]={'costSha256':m.sha(path),'commandSha256':m.sha(path.with_name('command.json')),
            **ordinary_case(json.loads(path.read_text()),metadata,path,checker.verify_tier_profile)}
    shared.retained_dependencies(dep);m.require(shared.qualify()==gate,'Current correctness changed during diagnostics');m.verify_producers(inputs,refs)
    m.write(STAGE/'summary.json',{'status':'ordinary-configuration diagnostics acquired; independent replay pending',
        'producerSha256':m.PRODUCER,'fullGate':gate,'profiles':observed,'acceptance':acceptance,
        'performanceScoresExcluded':True,'nodeRatios':'unknown; not acquired',
        'beforeAfterImprovement':'unknown','overallCompletionPercentage':None,'gaReady':False})


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('mode',choices=['prepare','run'])
    for name in ['bundle','partial-archive','full-archive','node-distribution','bootstrap-receipt','fixture-archive']:
        parser.add_argument('--'+name,type=Path)
    args=parser.parse_args()
    if args.mode=='prepare':prepare(args.bundle,args.partial_archive,args.full_archive,args.node_distribution,args.bootstrap_receipt,args.fixture_archive)
    else:run()
