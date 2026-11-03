#!/usr/bin/env python3
"""Prepare and run the fixed ordinary Blog matrix after owner correctness admission."""
from pathlib import Path
import argparse
import json
import os
import platform
import time
import native_blog as blog
import paired_statistics as statistics
import native_correctness_renewal as renewal

shared=blog.shared
m=shared.m
ROOT=m.ROOT
BASE=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-blog-performance-20261026T4'
OWNER=blog.STAGE
OWNER_RUN=40256629090
# Exact roots from native correctness and independent retained-byte replay.
OWNER_STATE_SHA='220c3514875ce7d260037de7c213b391de438194049e5334b3597452eedc4e8d'
OWNER_INPUTS_SHA='3c21b05ff8e36d92eceea65c53d4ab0cc77510076052b088ebe553c33a137b71'
OWNER_REFERENCES_SHA='f5fa92697b926eb9249264440318ab8af2f75bd720269995211a8ed8d9d499fa'
PHASES={'initial-load':0,'post-warmup':2000}
PHASE_DEADLINE_SECONDS=3600
POST_BATCHES={
    'initial-c16-tail':{'phase':'initial-load','concurrencies':[16],'rounds':2,'roundOffset':8,'budgetBytes':100663296,'deadlineSeconds':1800},
    'warm-c1':{'phase':'post-warmup','concurrencies':[1],'rounds':10,'roundOffset':0,'budgetBytes':201326592,'deadlineSeconds':3600},
    'warm-c16':{'phase':'post-warmup','concurrencies':[16],'rounds':10,'roundOffset':0,'budgetBytes':201326592,'deadlineSeconds':3600}}
POST_PARENT_PACKET_SHA='fd31b753360b2d6a291ac9bf4dcb73d85fc65d371877455b48f404f9d35ca615'
METRICS={
    'applicationReadyMs':('timeToApplicationReadyMs','ms'),
    'firstValidResponseMs':('timeToFirstValidResponseMs','ms'),
    'throughput':('throughputRequestsPerSecond','validated responses/s'),
    'p50LatencyMs':('latencyMs.p50','ms'),
    'p95LatencyMs':('latencyMs.p95','ms'),
    'p99LatencyMs':('latencyMs.p99','ms'),
    'cpuMsPerValidatedResponse':('cpuMsPerValidatedResponse','ms/validated response'),
    'readinessRssBytes':('readinessRssBytes','bytes'),
    'loadStartRssBytes':('loadStartRssBytes','bytes'),
    'endRssBytes':('rssEndBytes','bytes'),
    'peakRssBytesThroughLoad':('peakRssBytesThroughLoad','bytes'),
    'peakRssBytesBeforeShutdown':('peakRssBytesBeforeShutdown','bytes')}


def stage(profile,batch='full'):
    m.require(profile in blog.PROFILES,'Unknown full Blog profile')
    m.require(batch=='full'or batch in POST_BATCHES,'Unknown acquisition batch')
    return BASE/profile/batch


def selected_phases(phases=None):
    if phases is None:return list(PHASES)
    m.require(type(phases)is list and phases and all(type(p)is str and p in PHASES for p in phases)
        and phases==[p for p in PHASES if p in phases],'Fixed acquisition phase selection differs')
    return phases


def batch_plan(profile,phases=None,batch='full'):
    stage(profile,batch)
    if batch=='full':
        m.require(profile!='post-edit','Post-edit requires bounded complete paired batches')
        return {'batch':batch,'phases':selected_phases(phases),'concurrencies':[1,16],
            'rounds':10,'roundOffset':0,'budgetBytes':shared.BUDGET,'deadlineSeconds':PHASE_DEADLINE_SECONDS}
    m.require(profile=='post-edit','Post batches require the post-edit profile')
    record=POST_BATCHES[batch]
    wanted=[record['phase']]
    m.require(phases is None or phases==wanted,'Fixed post batch phase differs')
    return {'batch':batch,'phases':wanted,'concurrencies':list(record['concurrencies']),
        'rounds':record['rounds'],'roundOffset':record['roundOffset'],'budgetBytes':record['budgetBytes'],
        'deadlineSeconds':record['deadlineSeconds'],'parentNativeRun':40265248791,
        'parentPacketSha256':POST_PARENT_PACKET_SHA,
        'pairedRoundMapping':[{'localRound':r,'plannedRound':r+record['roundOffset']}for r in range(1,record['rounds']+1)]}


def commands(profile,phases=None,batch='full'):
    plan=batch_plan(profile,phases,batch);root=stage(profile,batch)
    common={'PATH':str(m.NODE_ROOT/'bin')+':'+str(m.PYTHON/'bin')+':/usr/local/bin:/usr/bin:/bin',
        'HOME':str(root/'home'),'TMPDIR':str(root/'tmp'),'LANG':'C.UTF-8','PYTHONDONTWRITEBYTECODE':'1',
        'VJ_BINARY':str(m.B),'VJ_ARTIFACT_ROOT':str(m.B.parent.parent),'BENCHMARK_MODE':'performance',
        'BENCHMARK_REQUESTS':'8192','BENCHMARK_ROUNDS':str(plan['rounds']),
        'BENCHMARK_CONCURRENCIES':','.join(map(str,plan['concurrencies'])),
        'BENCHMARK_WORKLOAD_PROFILE':profile,'BENCHMARK_FIXTURE_MANIFEST':str(root/'fixtures'/(profile+'.json'))}
    return {phase:{'command':[str(m.NODE),str(blog.COLLECTOR)],'environment':{**common,
        'BENCHMARK_PROMOTION_PRELOAD_MS':str(PHASES[phase]),'BENCHMARK_OUTPUT':str(root/phase/'results.json'),
        'BENCHMARK_RUN_ROOT_PARENT':str(root/'products'/profile/phase)}}for phase in plan['phases']}


def qualify_owner():
    roots={'state.json':OWNER_STATE_SHA,'producer-inputs.json':OWNER_INPUTS_SHA,
        'producer-snapshot-references.json':OWNER_REFERENCES_SHA}
    m.require(all(expected is not None for expected in roots.values()),'Reviewed fixed-fixture native correctness admission required')
    for name,expected in roots.items():
        m.require(m.sha(OWNER/name)==expected,'Reviewed fixed-fixture native correctness admission differs: '+name)
    state=json.loads((OWNER/'state.json').read_text())
    m.require(state['producerSha256']==m.PRODUCER
        and state['serverRounds']=={profile:8 for profile in blog.PROFILES}and state['validatedLoadResponses']==262144
        and state['performance']=='not acquired','Fixed-fixture correctness identity differs')
    shared.c.authenticate_retained_producers(OWNER)
    retained=json.loads((OWNER/'producer-inputs.json').read_text())
    for path in [blog.COLLECTOR,ROOT/'scripts/maintenance/archive_owned_database.py']:
        m.require(retained[str(path)]==m.sha(path),'Correctness-qualified acquisition source changed')
    return state


def prepare(profile,bundle,partial,full,node,bootstrap,fixture_archive,phases=None,batch='full'):
    plan=batch_plan(profile,phases,batch);phases=plan['phases']
    per_phase=4*len(plan['concurrencies'])*plan['rounds']
    root=stage(profile,batch)
    sources=blog.SOURCES
    restored=shared.restore_frozen_environment(bundle,partial,full,node,bootstrap,stage=root,sources=sources)
    current_overlay=renewal.overlay_current_verifiers(restored['control'])
    current_overlay.update(overlay_acquisition_sources(restored['control']))
    policy=ROOT/'docs/plan/metrics/active-correctness-admission.json'
    restored.update(policy=policy,currentSourceOverlay=current_overlay)
    qualify_owner();blog.blog_fixtures.restore(fixture_archive)
    fixtures=blog.blog_fixtures.create_manifests(root)
    for name in ['home','tmp','products',*PHASES]:(root/name).mkdir()
    for p in blog.PROFILES:
        m.require(m.sha(fixtures[p])==m.sha(OWNER/'fixtures'/(p+'.json')),'Qualified fixed fixture changed')
    records=commands(profile,phases,batch);m.write(root/'commands.json',records)
    env=records[phases[0]]['environment'];m.node_probe(env);gate=shared.qualify();m.share_retired_prerequisite(env)
    m.write(root/'preparation.json',{'status':'prepared; no performance launched','producerSha256':m.PRODUCER,
        'fullGate':gate,'fullGateSha256':gate['sha256'],'ownerCorrectnessRun':OWNER_RUN,'ownerStateSha256':OWNER_STATE_SHA,
        'bootstrap':restored['bootstrap'],'collectorOverlay':restored['overlays'],
        'currentSourceOverlay':current_overlay,'recoveredInputCopies':restored['recovered']})
    m.write(root/'budget.json',{'retainedBudgetBytes':plan['budgetBytes'],'retirementReserveBytes':33554432,
        'phaseDeadlineSeconds':plan['deadlineSeconds'],'activeWritableRoot':str(root),'profile':profile,'plannedServerRounds':per_phase*len(phases),
        'plannedValidatedResponses':8192*per_phase*len(phases),'selectedPhases':phases,'immutableOwnerEvidence':str(OWNER),'readOnlyInputsRequired':True})
    m.write(root/'environment.json',{'kernel':platform.uname()._asdict(),'cpuCount':os.cpu_count(),
        'cpuInfo':Path('/proc/cpuinfo').read_text(),'memoryBefore':Path('/proc/meminfo').read_text(),
        'clockTicksPerSecond':os.sysconf('SC_CLK_TCK'),'pageSize':os.sysconf('SC_PAGE_SIZE'),
        'recordedAtUnixSeconds':time.time(),'targetTriple':m.TARGET,'producerSha256':m.PRODUCER,
        'nodeSha256':m.sha(m.NODE),'nodePackageSha256':m.PACKAGE_SHA,'nodeLockSha256':m.LOCK_SHA,
        'sourceInventorySha256':m.sha(m.T1/'program-inputs.json'),'profile':profile,'phaseOrder':phases,
        'runtimeOrder':'alternating forward/reverse by local round; selected concurrencies in increasing order','batchPlan':plan})
    m.write(root/'prepared.json',{'status':'ready; explicit authorized performance run required','profile':profile,'selectedPhases':phases,'batchPlan':plan})
    paths=[Path(__file__).resolve(),Path(statistics.__file__).resolve(),Path(blog.__file__).resolve(),
        Path(blog.blog_fixtures.__file__).resolve(),Path(shared.__file__).resolve(),
        Path(__file__).with_name('native_parity.py'),Path(__file__).with_name('native_parity_continue.py'),
        Path(__file__).with_name('native_parity_bootstrap.py'),restored['policy'],OWNER/'state.json',
        OWNER/'producer-inputs.json',OWNER/'producer-snapshot-references.json',Path(gate['path']),
        Path(renewal.__file__).resolve(),
        root/'preparation.json',root/'prepared.json',root/'budget.json',root/'environment.json',root/'commands.json',*fixtures.values()]
    paths +=[ROOT/'scripts'/name for name in sources]
    paths +=[ROOT/'scripts/benchmarks'/name for name in ['process_metrics.mjs','node_execution_contract.mjs',
        'node_execution_contract.py','vjblog_response_contract.mjs','vjblog_mutation_contract.mjs',
        'vjblog_admin_read_contract.mjs','sqlite_profile_contract.mjs']]
    paths +=[ROOT/'scripts/lib/maintenance'/name for name in ['bounded_acquisition.py','dependency_archive.py','repository_lock.py']]
    paths +=[Path(__file__).resolve().parents[2]/'tests/unit'/name for name in ['test_archive_owned_database.py',
        'test_native_blog.py','test_native_performance.py','test_blog_fixtures.py','test_native_blog_measurement.py','test_paired_statistics.py']]
    inputs={str(path):m.sha(path)for path in paths}
    inputs.update({name:record['after']for name,record in current_overlay.items()})
    m.write(root/'producer-inputs.json',inputs);m.snapshot_producers(inputs)


def overlay_acquisition_sources(control):
    baseline={**control['coreMembers'],**control['extraMembers']};overlays={}
    for name in ['scripts/maintenance/native_blog_measurement.py','tests/unit/test_native_blog.py',
                 'tests/unit/test_native_blog_measurement.py']:
        source=m.CONTROL.parent/name;target=ROOT/name
        before=m.sha(target)if target.exists()else None
        m.require(not target.is_symlink()and before==baseline.get(str(target))
            and source.resolve(strict=True)==source and source.stat().st_size<=1048576,
            'acquisition overlay baseline differs')
        target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(source.read_bytes())
        overlays[str(target)]={'before':before,'after':m.sha(target)}
    return overlays


def nested(row,path):
    for part in path.split('.'):row=row[part]
    return row


def summarize(reports,clock_ticks,gate_reference=None):
    cells=[]
    for phase,report in reports.items():
        rows={(r['lane'],r['round'],r['concurrency']):r for r in report['results']}
        config=report.get('configuration',{});rounds=config.get('rounds',10)
        m.require(type(rounds)is int and rounds in [2,10],'Fixed statistical round count differs')
        concurrencies=blog.acquisition_concurrencies('performance',config.get('concurrencies'))
        expected={(lane,r,c)for lane in ['node-equivalent','source','program','aot']for r in range(1,rounds+1)for c in concurrencies}
        m.require(set(rows)==expected and len(rows)==len(report['results']),'Ten complete paired Blog rounds required, or an explicitly incomplete two-round tail')
        for concurrency in concurrencies:
            for lane in ['source','program','aot']:
                values={}
                for metric,(field,unit)in METRICS.items():
                    candidate=[nested(rows[lane,r,concurrency]['metrics'],field)for r in range(1,rounds+1)]
                    node=[nested(rows['node-equivalent',r,concurrency]['metrics'],field)for r in range(1,rounds+1)]
                    ratio=statistics.paired_cpu(candidate,node,clock_ticks,8192)if metric=='cpuMsPerValidatedResponse'else statistics.paired(candidate,node,metric=='throughput')
                    ceiling=[{'lane':l,'round':r,'clientCpuUtilizationPercent':rows[l,r,concurrency]['metrics']['clientCpuUtilizationPercent']}
                        for l in [lane,'node-equivalent']for r in range(1,rounds+1)
                        if rows[l,r,concurrency]['metrics']['clientCpuUtilizationPercent']>=85]
                    if ceiling and metric in ['throughput','p50LatencyMs','p95LatencyMs','p99LatencyMs']:
                        ratio['decision']='unknown';ratio['decisionReason']='Client CPU ceiling not excluded by this acquisition';ratio['clientCeilingObservations']=ceiling
                    values[metric]={'unit':unit,'vj':statistics.summarize(candidate),'node':statistics.summarize(node),'vjToNode':ratio}
                    if metric=='cpuMsPerValidatedResponse':
                        error=ratio.get('quantizationErrorMsPerValidatedResponse')
                        for runtime in ['vj','node']:
                            absolute=values[metric][runtime]
                            if error is not None and absolute['status']=='measured':
                                low,high=absolute['medianConfidence95'];absolute['medianConfidence95IncludingQuantization']=[max(0,low-error),high+error]
                cells.append({'phase':phase,'concurrency':concurrency,'lane':lane,'metrics':values})
    return {'schema':'vj-blog-paired-statistics/v1','status':'raw business/DB replay complete; independent reviewer replay pending',
        'producerSha256':m.PRODUCER,'fullGate':gate_reference,
        'fullGateSha256':gate_reference['sha256']if gate_reference else None,'cells':cells,
        'method':{'estimand':'median absolute and median paired round ratio','interval':'pointwise percentile bootstrap95',
        'replicates':statistics.BOOTSTRAPS,'seed':statistics.SEED,'minimumPairs':10,'multipleComparisonAdjustment':False},
        'limits':{'clientSaturation':'85% of one collector CPU core flags observed load-window client CPU; lower values do not prove maximum capacity',
        'isolatedBaselinePromotionSteadyState':'unknown','postShutdownPeakRss':'unknown',
        'sourceCold':'source loader with adjacent artifact disabled; OS/filesystem caches not cleared'},
        'gaReady':False,'overallCompletionPercentage':None}


def require_prepared_gate(root,gate,mounts):
    preparation=json.loads((root/'preparation.json').read_text())
    m.require(preparation['fullGate']==gate,'Prepared current correctness gate changed')
    m.require(any(row[4]==str(Path(gate['path']).parent)and'ro'in row[5].split(',')for row in mounts),
        'Current full correctness evidence must be read-only')


def run(profile,batch='full'):
    shared.native_platform();root=stage(profile,batch);m.S=root
    m.require((root/'prepared.json').is_file(),'Fixed Blog preparation required')
    shared.require_read_only_inputs();blog.blog_fixtures.require_read_only_inputs(root)
    mounts=[line.split()for line in Path('/proc/self/mountinfo').read_text().splitlines()]
    m.require(any(row[4]==str(OWNER)and'ro'in row[5].split(',')for row in mounts),'Qualified owner evidence must be read-only')
    qualify_owner();dep=m.load('blog_measurement_dependencies',ROOT/'scripts/lib/maintenance/dependency_archive.py')
    shared.retained_dependencies(dep);gate=shared.qualify()
    require_prepared_gate(root,gate,mounts)
    inputs=json.loads((root/'producer-inputs.json').read_text());refs=json.loads((root/'producer-snapshot-references.json').read_text());m.verify_producers(inputs,refs)
    owner=m.load('blog_measurement_owner',ROOT/'scripts/lib/maintenance/bounded_acquisition.py')
    prepared=json.loads((root/'prepared.json').read_text());phases=selected_phases(prepared['selectedPhases'])
    plan=batch_plan(profile,phases,batch);m.require(prepared['batchPlan']==plan,'Prepared batch plan changed')
    per_phase=4*len(plan['concurrencies'])*plan['rounds'];m.BUDGET=plan['budgetBytes']
    records=json.loads((root/'commands.json').read_text());m.require(records==commands(profile,phases,batch),'Fixed full Blog performance command differs')
    reports={}
    for phase,record in records.items():
        m.owned(phase,record['command'],record['environment'],owner,budget=plan['budgetBytes'],timeout=plan['deadlineSeconds'])
        report=json.loads((root/phase/'results.json').read_text())
        blog.validate_acquisition(report,profile,stage=root,mode='performance',rounds=plan['rounds'],requests=8192,preload_ms=PHASES[phase],concurrencies=plan['concurrencies'])
        m.owned(phase+'-raw-replay',[str(m.NODE),str(blog.COLLECTOR),'--replay',str(root/phase/'results.json')],record['environment'],owner,budget=plan['budgetBytes'],timeout=180)
        replay=json.loads((root/(phase+'-raw-replay.stdout')).read_text());m.require(replay['serverRounds']==per_phase and replay['validatedResponses']==8192*per_phase,'Full Blog response replay population differs')
        reports[phase]=report
    shared.retained_dependencies(dep);m.require(shared.qualify()==gate,'Current correctness gate changed during measurement');m.verify_producers(inputs,refs)
    m.write(root/'statistics.json',summarize(reports,json.loads((root/'environment.json').read_text())['clockTicksPerSecond'],gate))
    m.write(root/'state.json',{'status':'raw-performance-complete; independent reviewer replay pending','profile':profile,
        'producerSha256':m.PRODUCER,'fullGate':gate,'fullGateSha256':gate['sha256'],'serverRounds':per_phase*len(reports),'validatedLoadResponses':8192*per_phase*len(reports),'phases':list(reports),
        'completeProfile':batch=='full'and len(reports)==len(PHASES),'batchPlan':plan,'gaReady':False})


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('mode',choices=['prepare','run']);parser.add_argument('--profile',required=True,choices=blog.PROFILES)
    parser.add_argument('--batch',choices=['full',*POST_BATCHES],default='full')
    parser.add_argument('--phase',choices=list(PHASES),help='Fix one phase at preparation; named post batches retain their exact paired-cell scope')
    for name in ['bundle','partial-archive','full-archive','node-distribution','bootstrap-receipt','fixture-archive']:parser.add_argument('--'+name,type=Path)
    args=parser.parse_args()
    if args.mode=='prepare':prepare(args.profile,args.bundle,args.partial_archive,args.full_archive,args.node_distribution,args.bootstrap_receipt,args.fixture_archive,None if args.phase is None else [args.phase],args.batch)
    else:
        m.require(args.phase is None,'Phase is fixed at preparation, not at run time');run(args.profile,args.batch)
