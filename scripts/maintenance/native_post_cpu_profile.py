"""Collect OS CPU samples for the unchanged warmed POST workload; scores excluded."""
from pathlib import Path
import argparse
import json
import os
import platform
import re
import subprocess
import sys
import native_blog_measurement as measurement

blog=measurement.blog
shared=measurement.shared
m=shared.m
ROOT=m.ROOT
STAGE=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-post-cpu-profile-20261026T2'
BUDGET=268435456
DEADLINE=2400
ROUNDS=3
PERF_DATA_LIMIT=100663296
TEXT_LIMIT=16777216
PACKAGES={'program':'e0e574fd98f0bbfcba8cb13a6459069239b89486c144c99b3ef87a447e846bc9',
          'aot':'8900e561f5eb1fe4e902a1f3ff3d71632ace237f646a8c40e7021bbac1d667ee'}


def environment():
    return {'PATH':str(m.NODE_ROOT/'bin')+':'+str(m.PYTHON/'bin')+':/usr/local/bin:/usr/bin:/bin',
        'HOME':str(STAGE/'home'),'TMPDIR':str(STAGE/'tmp'),'LANG':'C.UTF-8','PYTHONDONTWRITEBYTECODE':'1',
        'VJ_BINARY':str(m.B),'VJ_ARTIFACT_ROOT':str(m.B.parent.parent),
        'BENCHMARK_MODE':'performance','BENCHMARK_WORKLOAD_PROFILE':'post-edit','BENCHMARK_REQUESTS':'8192',
        'BENCHMARK_ROUNDS':str(ROUNDS),'BENCHMARK_CONCURRENCIES':'16','BENCHMARK_PROMOTION_PRELOAD_MS':'2000',
        'BENCHMARK_OUTPUT':str(STAGE/'post-warmup/results.json'),
        'BENCHMARK_RUN_ROOT_PARENT':str(STAGE/'products/post-edit'),
        'BENCHMARK_FIXTURE_MANIFEST':str(STAGE/'fixtures/post-edit.json')}


def record_command(perf,output,workload):
    # Command mode inherits sampling into future descendants and their threads.
    return [str(perf),'record','--no-buildid-cache','-e','cpu-clock:u','-F','199',
        '-o',str(output),'--',*workload]


def script_command(perf,data):
    return [str(perf),'script','--ns','-i',str(data),'-F','pid,tid,time,period,ip,sym,dso']


def validate_preflight(samples):
    lines=[line.strip()for line in samples.splitlines()if line.strip()and not line.lstrip().startswith('#')]
    pattern=re.compile(r'(\d+)\s*/\s*(\d+)\s+(\d+\.\d+):\s+(\d+)\s+([0-9a-fA-F]+)\s+.+\s+\(.+\)')
    m.require(lines,'OS CPU sampling preflight produced no samples')
    for line in lines:
        match=pattern.fullmatch(line)
        m.require(match is not None,'Invalid OS CPU sample fields')
        pid,tid,stamp,period,ip=match.groups()
        m.require(int(pid)>0 and int(tid)>0 and float(stamp)>=0 and int(period)>0 and int(ip,16)>0,
            'Invalid OS CPU sample values')


def perf_identity(perf):
    path=perf.resolve(strict=True)
    m.require(path.is_file()and not path.is_symlink()and os.access(path,os.X_OK), 'Executable perf required')
    m.require(os.getuid()!=0 and os.geteuid()==os.getuid(),'Profiler and applications require ordinary runner UID')
    return {'path':str(path),'sha256':m.sha(path),'uid':os.getuid()}



def required_input_roots(gate):
    # One declaration drives both freeze operations and run-time admission.
    return [m.PYTHON,m.MODULES,m.NODE_ROOT,blog.blog_fixtures.FROZEN,
        STAGE/'fixtures',measurement.OWNER,Path(gate['path']).parent]


def require_read_only_roots(gate):
    records=[line.split()for line in Path('/proc/self/mountinfo').read_text().splitlines()]
    for root in required_input_roots(gate):
        m.require(any(row[4]==str(root)and'ro'in row[5].split(',')for row in records),
            'Required diagnostic input must be a read-only mount: '+str(root))


def freeze_inputs():
    shared.native_platform()
    m.require(os.getuid()!=0 and os.geteuid()==os.getuid(),'Input freeze requires ordinary runner UID')
    gate=shared.current_gate_reference()
    for root in required_input_roots(gate):
        m.require(root.resolve(strict=True)==root and root.is_dir()and not root.is_symlink(),
            'Diagnostic read-only root must be canonical')
        subprocess.run(['sudo','mount','--bind',str(root),str(root)],check=True,timeout=20)
        subprocess.run(['sudo','mount','-o','remount,bind,ro',str(root)],check=True,timeout=20)
    require_read_only_roots(gate)


def prepare(bundle,partial,full,node,bootstrap,fixture_archive,perf):
    shared.native_platform();identity=perf_identity(perf)
    restored=shared.restore_frozen_environment(bundle,partial,full,node,bootstrap,stage=STAGE,sources=blog.SOURCES)
    overlays=measurement.renewal.overlay_current_verifiers(restored['control'])
    overlays.update(measurement.overlay_acquisition_sources(restored['control']))
    measurement.qualify_owner();blog.blog_fixtures.restore(fixture_archive)
    fixtures=blog.blog_fixtures.create_manifests(STAGE)
    for p in blog.PROFILES:m.require(m.sha(fixtures[p])==m.sha(measurement.OWNER/'fixtures'/(p+'.json')),'Qualified fixture changed')
    for name in ['home','tmp','products','post-warmup']:(STAGE/name).mkdir()
    env=environment();m.node_probe(env);gate=shared.qualify();m.share_retired_prerequisite(env)
    command=record_command(identity['path'],STAGE/'perf.data',[str(m.NODE),str(blog.COLLECTOR)])
    m.write(STAGE/'command.json',{'command':command,'environment':env})
    m.write(STAGE/'plan.json',{'producerSha256':m.PRODUCER,'fullGate':gate,'perf':identity,
        'rounds':ROUNDS,'concurrencies':[16],'requests':8192,'preloadMs':2000,'serverInstances':12,
        'validatedResponses':98304,'budgetBytes':BUDGET,'deadlineSeconds':DEADLINE,
        'rawPerfLimitBytes':PERF_DATA_LIMIT,'textLimitBytes':TEXT_LIMIT,'performanceScoresExcluded':True,
        'nodeRatios':'unknown; profiled diagnostic scores excluded','kernelCpu':'not sampled',
        'phaseScope':'inclusive startup, preload, load and shutdown; no load-only CPU attribution'})
    m.write(STAGE/'environment.json',{'kernel':platform.uname()._asdict(),'clockTicksPerSecond':os.sysconf('SC_CLK_TCK'),
        'sourceInventorySha256':m.sha(m.T1/'program-inputs.json'),'targetTriple':m.TARGET,'uid':os.getuid()})
    paths=[Path(__file__).resolve(),Path(__file__).resolve().parents[2]/'tests/unit/test_native_post_cpu_profile.py',
        STAGE/'plan.json',STAGE/'command.json',STAGE/'environment.json',Path(gate['path']),Path(identity['path']),*fixtures.values(),
        ROOT/'scripts/lib/maintenance/bounded_acquisition.py',ROOT/'scripts/lib/maintenance/dependency_archive.py',
        ROOT/'scripts/lib/maintenance/repository_lock.py']
    for name in ['native_blog_measurement.py','native_blog.py','native_performance.py','native_parity.py',
                 'native_parity_continue.py','native_parity_bootstrap.py','native_correctness_renewal.py',
                 'blog_fixtures.py','paired_statistics.py']:
        paths.append(Path(__file__).with_name(name))
    paths += [ROOT/'scripts'/name for name in blog.SOURCES]
    paths += [ROOT/'scripts/benchmarks'/name for name in ['process_metrics.mjs','node_execution_contract.mjs',
        'node_execution_contract.py','vjblog_response_contract.mjs','vjblog_mutation_contract.mjs',
        'vjblog_admin_read_contract.mjs','sqlite_profile_contract.mjs']]
    paths += [measurement.OWNER/name for name in ['state.json','producer-inputs.json','producer-snapshot-references.json']]
    inputs={str(p):m.sha(p)for p in paths}
    for group in [restored['overlays'],overlays]:inputs.update({path:record['after']for path,record in group.items()})
    m.write(STAGE/'producer-inputs.json',inputs);m.snapshot_producers(inputs)


def run():
    shared.native_platform();m.S=STAGE;m.BUDGET=BUDGET
    shared.require_read_only_inputs();blog.blog_fixtures.require_read_only_inputs(STAGE);measurement.qualify_owner()
    gate=shared.qualify();plan=json.loads((STAGE/'plan.json').read_text());perf=Path(plan['perf']['path'])
    m.require(plan['perf']==perf_identity(perf)and plan['fullGate']==gate and plan['rounds']==ROUNDS
        and plan['budgetBytes']==BUDGET and plan['deadlineSeconds']==DEADLINE and plan['performanceScoresExcluded']is True,
        'Prepared CPU diagnostic plan changed')
    require_read_only_roots(gate)
    inputs=json.loads((STAGE/'producer-inputs.json').read_text());refs=json.loads((STAGE/'producer-snapshot-references.json').read_text())
    m.verify_producers(inputs,refs)
    dep=m.load('post_cpu_dependencies',ROOT/'scripts/lib/maintenance/dependency_archive.py');shared.retained_dependencies(dep)
    owner=m.load('post_cpu_owner',ROOT/'scripts/lib/maintenance/bounded_acquisition.py')
    env=environment();record=json.loads((STAGE/'command.json').read_text())
    expected=record_command(perf,STAGE/'perf.data',[str(m.NODE),str(blog.COLLECTOR)])
    m.require(record=={'command':expected,'environment':env},'CPU diagnostic command or environment changed')
    # Prove event access before any application, package build or seed effect.
    preflight=record_command(perf,STAGE/'preflight.data',[sys.executable,'-B','-c',
        'import time;end=time.process_time()+0.3\nwhile time.process_time()<end:pass'])
    m.owned('preflight',preflight,env,owner,budget=BUDGET,timeout=30)
    m.owned('preflight-samples',script_command(perf,STAGE/'preflight.data'),env,owner,budget=BUDGET,timeout=30)
    validate_preflight((STAGE/'preflight-samples.stdout').read_text())
    m.owned('post-cpu',expected,env,owner,budget=BUDGET,timeout=DEADLINE)
    data=STAGE/'perf.data';m.require(0<data.stat().st_size<=PERF_DATA_LIMIT,'Raw OS profile quota exceeded')
    report=json.loads((STAGE/'post-warmup/results.json').read_text())
    blog.validate_acquisition(report,'post-edit',stage=STAGE,mode='performance',rounds=ROUNDS,requests=8192,preload_ms=2000,concurrencies=[16])
    m.require({k:v['sha256']for k,v in report['artifactIdentities'].items()}==PACKAGES,'Profiled package identity differs')
    pids=[row['childPid']for row in report['results']]
    m.require(len(set(pids))==12 and all(type(pid)is int and pid>0 for pid in pids),'Diagnostic child PID population differs')
    m.owned('response-replay',[str(m.NODE),str(blog.COLLECTOR),'--replay',str(STAGE/'post-warmup/results.json')],env,owner,budget=BUDGET,timeout=180)
    replay=json.loads((STAGE/'response-replay.stdout').read_text());m.require(replay['serverRounds']==12 and replay['validatedResponses']==98304,'Diagnostic response replay population differs')
    m.owned('cpu-samples',script_command(perf,data),env,owner,budget=BUDGET,timeout=180)
    m.owned('task-events',[str(perf),'script','--show-task-events','--show-mmap-events','--ns','-i',str(data)],env,owner,budget=BUDGET,timeout=180)
    for name in ['cpu-samples','task-events']:
        m.require((STAGE/(name+'.stdout')).stat().st_size<=TEXT_LIMIT,'OS CPU text quota exceeded')
    shared.retained_dependencies(dep);m.require(shared.qualify()==gate,'Full correctness changed during CPU diagnostics');m.verify_producers(inputs,refs)
    m.write(STAGE/'summary.json',{'status':'diagnostic acquired; independent sample and raw replay pending',
        'producerSha256':m.PRODUCER,'fullGate':gate,'serverInstances':12,'validatedResponses':98304,
        'applications':[{'lane':r['lane'],'round':r['round'],'pid':r['childPid']}for r in report['results']],
        'perfData':{'sha256':m.sha(data),'bytes':data.stat().st_size},'performanceScoresExcluded':True,
        'nodeRatios':'unknown; excluded','subsystemCpuAttribution':'unknown; independent sample analysis pending',
        'overallCompletionPercentage':None,'gaReady':False})


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('mode',choices=['prepare','freeze-inputs','run'])
    for name in ['bundle','partial-archive','full-archive','node-distribution','bootstrap-receipt','fixture-archive','perf']:
        parser.add_argument('--'+name,type=Path)
    args=parser.parse_args()
    if args.mode=='prepare':prepare(args.bundle,args.partial_archive,args.full_archive,args.node_distribution,args.bootstrap_receipt,args.fixture_archive,args.perf)
    elif args.mode=='freeze-inputs':freeze_inputs()
    else:run()
