#!/usr/bin/env python3
"""Acquire ordinary native workload metrics from one authenticated runtime package."""
from pathlib import Path
import argparse,gzip,json,os,platform,sys,time
import native_parity_continue as c

m=c.m
ROOT=m.ROOT
STAGE=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-performance-20261026T1'
FULL=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-parity-20261026T4'
FULL_ARCHIVE_SHA='0ca8321a28892b33006186bfdcf02188c1ea6cf847c1dc4d8bfe1cf5f88452df'
FULL_GATE_SHA='88b9c32dd54ab8ec6b2ac8bb8dcdb1c3e57b78fb36c44ac800b43381d8c0e1a5'
BUDGET=536870912
COLLECTOR=ROOT/'scripts/benchmarks/run_node_vj_http_benchmark.mjs'
BENCHMARK_SOURCES=['run_node_vj_http_benchmark.mjs','express_response_contract.mjs','process_metrics.mjs','node_execution_contract.mjs','node_execution_contract.py','server_port_plan.mjs']


def native_platform():
    m.require(sys.platform=='linux'and platform.machine()=='x86_64','native Linux x86 measurement required')
    m.require(Path(sys.executable).resolve()==m.PYTHON/'bin/python3.11'and m.sha(Path(sys.executable).resolve())=='9e23d00f8ab84fc52db8753635799aaa5fc94b8260601d65cc6100d2ec896cea','frozen verifier interpreter required')


def environment():
    return {'PATH':str(m.NODE_ROOT/'bin')+':'+str(m.PYTHON/'bin')+':/usr/local/bin:/usr/bin:/bin','HOME':str(STAGE/'home'),'TMPDIR':str(STAGE/'tmp'),'LANG':'C.UTF-8','PYTHONDONTWRITEBYTECODE':'1','VJ_BINARY':str(m.B),'VJ_ARTIFACT_ROOT':str(m.B.parent.parent),'BENCHMARK_CAPTURE_STARTUP_TRACE':'0','BENCHMARK_KEEP_ARTIFACT':'1','BENCHMARK_WORKLOAD':'shape','BENCHMARK_ONLY':'node,source,program,aot','BENCHMARK_REQUESTS':'8192','BENCHMARK_ROUNDS':'10','BENCHMARK_CONCURRENCIES':'1,16','VJ_STARTUP_TRACE_MAX_BYTES':'4194304','VJ_STARTUP_TRACE_MAX_EVENTS':'32768'}


def require_read_only_inputs():
    records=[]
    for line in Path('/proc/self/mountinfo').read_text().splitlines():
        fields=line.split();records.append((fields[4],fields[5].split(',')))
    for root in (m.PYTHON,m.MODULES,m.NODE_ROOT):
        m.require(any(path==str(root)and'ro'in options for path,options in records),'measured dependency root must be a read-only mount: '+str(root))


def retained_dependencies(dep):
    packages=c.PARTIAL/'dependencies';frozen=json.loads((FULL/'dependency-package-inputs.json').read_text())
    manifests=[(packages/(name+'.tar.gz'),json.loads((packages/(name+'.tar.gz.json')).read_text()))for name in ['python-runtime','node-modules']]
    m.verify_retained_dependencies(dep,manifests,frozen)
    allowed=dep.roots([m.PYTHON,m.MODULES,m.NODE_ROOT])
    for root,(_,manifest)in zip((m.PYTHON,m.MODULES),manifests):m.require(dep.inventory(root,allowed)==manifest['files'],'frozen measurement dependency changed')
    return manifests,frozen


def current_gate_reference():
    """Resolve admission data without embedding a gate's digest in its verifier."""
    policy=ROOT/'docs/plan/metrics/active-correctness-admission.json'
    record=json.loads(policy.read_text())
    m.require(record.get('schema')==1 and record.get('state')=='admitted'and record.get('producerSha256')==m.PRODUCER,
              'measurement policy differs')
    gate=Path(record.get('gate',''))
    m.require(gate.is_absolute()and gate.resolve(strict=True)==gate and gate.is_file()and
        m.sha(gate)==record.get('gateSha256'),'current native full gate differs')
    return {'path':str(gate),'sha256':record['gateSha256']}


def qualify():
    sys.path.insert(0,str(ROOT/'scripts/checks/product'))
    from correctness_admission import qualify_gate
    reference=current_gate_reference();gate=Path(reference['path'])
    result=qualify_gate(gate,m.B)
    m.require(result['fullReplacementGate']is True and result['producerSha256']==m.PRODUCER,'full native measurement admission differs')
    m.require(current_gate_reference()==reference,'current native gate changed during admission')
    return reference


def restore_frozen_environment(bundle,partial_archive,full_archive,node_archive,bootstrap_receipt,*,stage,sources):
    native_platform();m.S=stage;m.BUDGET=BUDGET
    c.restore_partial(partial_archive)
    c.restore_partial(full_archive,destination=FULL,expected_bytes=4534483,expected_sha=FULL_ARCHIVE_SHA,expanded_budget=134217728)
    c.authenticate_retained_producers(c.PARTIAL);c.authenticate_retained_producers(FULL)
    control=m.unpack(bundle)
    dep=m.load('performance_dependencies',ROOT/'scripts/lib/maintenance/dependency_archive.py')
    manifests=[(c.PARTIAL/'dependencies'/(name+'.tar.gz'),json.loads((c.PARTIAL/'dependencies'/(name+'.tar.gz.json')).read_text()))for name in ['python-runtime','node-modules']]
    frozen=json.loads((FULL/'dependency-package-inputs.json').read_text());m.verify_retained_dependencies(dep,manifests,frozen)
    bootstrap=json.loads(bootstrap_receipt.read_text())
    m.require(bootstrap.get('status')=='frozen-verifier-restored-to-empty-isolated-prefix'and bootstrap.get('overwrittenFiles')==0 and bootstrap.get('bootstrapSourceSha256')==m.sha(Path(__file__).with_name('native_parity_bootstrap.py'))and bootstrap.get('dependencyArchiveSha256')==manifests[0][1]['archiveSha256'],'measurement verifier bootstrap differs')
    allowed=[m.PYTHON,m.MODULES,m.NODE_ROOT];m.MODULES.mkdir(parents=True,exist_ok=True)
    for archive,manifest in manifests:dep.restore(archive,manifest,allowed_roots=allowed,max_expanded=536870912)
    recovered=c.recover_omitted_input_copies(c.PARTIAL,c.PARTIAL/'manifest-paired-worker.json',manifests[1][1])
    runtime=m.official_node_inventory(node_archive)
    m.require(runtime==json.loads((c.PARTIAL/'dependencies/official-node-runtime.json').read_text())['files'],'official measured Node generation differs')
    overlays=copy_acquisition_sources(control,sources)
    return {'control':control,'overlays':overlays,'bootstrap':bootstrap,'recovered':recovered,'allowed':allowed}


def restore_environment(bundle,partial_archive,full_archive,node_archive,bootstrap_receipt,*,stage,sources):
    # Performance admission is separate from byte-authenticated SDK restoration.
    # Correctness acquisition must be able to establish a new comparator owner.
    restored=restore_frozen_environment(bundle,partial_archive,full_archive,node_archive,bootstrap_receipt,stage=stage,sources=sources)
    policy_source=m.CONTROL.parent/'docs/plan/metrics/active-correctness-admission.json'
    policy=ROOT/'docs/plan/metrics/active-correctness-admission.json';policy.parent.mkdir(parents=True,exist_ok=True);policy.write_bytes(policy_source.read_bytes())
    reference=current_gate_reference()
    return {**restored,'policy':policy,'gate':reference}


def copy_acquisition_sources(control,sources):
    baseline={**control['coreMembers'],**control['extraMembers']};overlays={}
    for name in sources:
        relative=Path(name)
        m.require(not relative.is_absolute()and '..'not in relative.parts and len(relative.parts)==2 and relative.parts[0]in ['benchmarks','maintenance']and relative.suffix in ['.py','.mjs'],'acquisition source must stay in its owning tooling directory')
        source=m.CONTROL/relative;target=ROOT/'scripts'/relative
        m.require(source.is_file()and source.resolve(strict=True)==source and source.stat().st_size<=1048576,'acquisition source is not a bounded regular file')
        before=m.sha(target)if target.exists()else None
        m.require(not target.is_symlink()and before==baseline.get(str(target)),'acquisition source baseline differs')
        target.parent.mkdir(parents=True,exist_ok=True)
        m.require(target.parent.resolve(strict=True)==target.parent,'acquisition target parent is noncanonical')
        target.write_bytes(source.read_bytes());overlays[str(target)]={'before':before,'after':m.sha(target)}
    return overlays


def prepare(bundle,partial_archive,full_archive,node_archive,bootstrap_receipt):
    restored=restore_environment(bundle,partial_archive,full_archive,node_archive,bootstrap_receipt,stage=STAGE,sources=['benchmarks/'+name for name in BENCHMARK_SOURCES])
    overlays=restored['overlays'];bootstrap=restored['bootstrap'];recovered=restored['recovered'];allowed=restored['allowed'];policy=restored['policy']
    for name in ['home','tmp','initial-load','post-warmup','products']:(STAGE/name).mkdir()
    env=environment();m.node_probe(env);gate=qualify();m.share_retired_prerequisite(env)
    commands={}
    for phase,delay in [('initial-load',0),('post-warmup',2000)]:
        commands[phase]={'command':[str(m.NODE),str(COLLECTOR)],'environment':{**env,'BENCHMARK_OUTPUT':str(STAGE/phase/'results.json'),'BENCHMARK_ARTIFACT_PARENT':str(STAGE/'products'/phase),'BENCHMARK_PROMOTION_PRELOAD_MS':str(delay)}}
    m.write(STAGE/'commands.json',commands)
    m.write(STAGE/'budget.json',{'status':'active-performance-acquisition','retainedBudgetBytes':BUDGET,'retirementReserveBytes':33554432,'phaseDeadlineSeconds':1800,'activeWritableRoot':str(STAGE),'immutableDependencyRoots':[str(p)for p in allowed],'dependencyReadOnlyMountsRequiredBeforeRun':True,'profile':'Express shape first; full goal and Blog measurements remain required'})
    m.write(STAGE/'preparation.json',{'status':'exact-full-correctness-environment-restored','gateSha256':gate['sha256'],'producerSha256':m.PRODUCER,'nodeSha256':m.sha(m.NODE),'nodePackageSha256':m.PACKAGE_SHA,'nodeLockSha256':m.LOCK_SHA,'verifiersChanged':False,'collectorOverlay':overlays,'recoveredInputCopies':recovered,'bootstrap':bootstrap,'performance':'not run'})
    m.write(STAGE/'environment.json',{'kernel':platform.uname()._asdict(),'cpuCount':os.cpu_count(),'cpuInfo':Path('/proc/cpuinfo').read_text(),'memoryBefore':Path('/proc/meminfo').read_text(),'clockTicksPerSecond':os.sysconf('SC_CLK_TCK'),'pageSize':os.sysconf('SC_PAGE_SIZE'),'recordedAtUnixSeconds':time.time(),'targetTriple':m.TARGET,'producerSha256':m.PRODUCER,'nodeVersion':'v24.22.1','sourceInventorySha256':m.sha(m.T1/'program-inputs.json'),'phaseOrder':['initial-load','post-warmup'],'runtimeOrder':'alternating forward/reverse by round; concurrency1 then16','linuxPeakRss':'unknown; readiness and end RSS are separately sampled','isolatedPromotionAndSteadyState':'unknown'})
    paths=[Path(__file__).resolve(),Path(__file__).with_name('native_parity.py'),Path(__file__).with_name('native_parity_continue.py'),Path(__file__).with_name('native_parity_bootstrap.py'),ROOT/'scripts/lib/maintenance/bounded_acquisition.py',ROOT/'scripts/lib/maintenance/dependency_archive.py',ROOT/'scripts/lib/maintenance/repository_lock.py',policy,STAGE/'commands.json',STAGE/'budget.json',STAGE/'preparation.json',STAGE/'environment.json',Path(gate['path'])]+[ROOT/'scripts/benchmarks'/name for name in BENCHMARK_SOURCES]
    inputs={str(path):m.sha(path)for path in paths};m.write(STAGE/'producer-inputs.json',inputs);m.snapshot_producers(inputs)
    m.write(STAGE/'prepared.json',{'status':'ready; freeze dependency mounts before measured launch','gateSha256':gate['sha256']})
    print('Exact admitted environment prepared; no measurement yet.',flush=True)


def validate_samples(payload,row):
    m.require(payload.get('schema')=='vj-express-response-evidence/v1'and all(payload.get(key)==row[key]for key in ['runtime','lane','round','concurrency','requests']),'lossless response identity differs')
    samples=payload['samples'];m.require(len(samples)==8192,'lossless response population differs');seen=set()
    paths=['/health','/api/items/42','/api/echo'];bodies=['{"status":"ok"}','{"id":"42","status":"ok"}','{"echo":"vj","status":"ok"}']
    for sample in samples:
        index=sample.get('index');m.require(type(index)is int and 0<=index<8192 and index not in seen,'lossless request index differs');seen.add(index);case=index%3
        m.require(sample.get('path')==paths[case]and sample.get('method')==('POST'if case==2 else'GET')and sample.get('statusCode')==200 and sample.get('body')==bodies[case]and str(sample.get('contentType','')).lower().split(';',1)[0]=='application/json','lossless response status,body,header or workload differs')


def validate_report(report,phase):
    m.require(phase in ['initial-load','post-warmup'],'measurement phase differs')
    m.require(report.get('schema')=='vj-node-http-benchmark/v3'and report.get('benchmarkWorkload')=='shape'and report.get('repoRoot')==str(ROOT)and report.get('vjBinary')==str(m.B)and report.get('nodeVersion')=='v24.22.1'and report.get('concurrencies')==[1,16],'measurement runtime or workload identity differs')
    rows=report.get('results',[]);m.require(len(rows)==80,'complete measured row population required')
    artifacts=report.get('artifactIdentities',{});m.require(set(artifacts)=={'program','aot'},'measured artifact population differs')
    products=STAGE/'products'/phase;artifact_paths={}
    for lane,record in artifacts.items():
        path=Path(record['path'])
        m.require(path.resolve(strict=True)==path and path.is_relative_to(products)and path.is_file(),'measured artifact path differs')
        data=path.read_bytes()
        m.require(len(data)>=12 and len(data)==record['sizeBytes']and m.sha(path)==record['sha256']and data[:4]==b'VJCP'and int.from_bytes(data[4:8],'little')==23 and bool(int.from_bytes(data[8:12],'little')&1)==(lane=='aot'),'measured artifact bytes or header differ')
        artifact_paths[lane]=str(path)
    guard=m.load('performance_node_guard',ROOT/'scripts/benchmarks/node_execution_contract.py')
    guard.validate_execution(str(m.NODE),[str(COLLECTOR)],report['collectorExecution'])
    node_server=ROOT/'benchmarks/http/nodeExpressBenchmarkServer.mjs'
    source=ROOT/'benchmarks/http/vjExpressBenchmarkServer.vj'
    keys=set()
    for row in rows:
        identity=(row['lane'],row['round'],row['concurrency']);m.require(identity not in keys,'duplicate measurement row');keys.add(identity)
        lane=row['lane'];m.require(lane in ['node-equivalent','source','program','aot'],'measurement lane differs')
        runtime='node-express'if lane=='node-equivalent'else'vj-express-'+lane
        command=str(m.NODE)if lane=='node-equivalent'else str(m.B)
        arguments=[str(node_server)]if lane=='node-equivalent'else['run',str(source)if lane=='source'else artifact_paths[lane]]
        m.require(row.get('runtime')==runtime and row.get('invocation')=={'command':command,'arguments':arguments},'measured lane invocation differs')
        m.require(row.get('promotionPreloadMs')==(0 if phase=='initial-load'else 2000),'measured warmup phase differs')
        m.require(row['requests']==8192 and row.get('equivalenceValidated')is True and row.get('validatedResponseBodies')==8192 and row.get('validatedResponseHeaders')==8192,'validated measurement population differs')
        m.require(row.get('shutdownForced')is False and row.get('childExitCode')==0 and row.get('childSignalCode')is None,'measurement did not shut down cleanly')
        raw=row['responseEvidence'];path=Path(raw['path']);m.require(path.is_relative_to(STAGE)and m.sha(path)==raw['sha256'],'lossless response record differs')
        with gzip.open(path,'rt')as stream:payload=json.load(stream)
        validate_samples(payload,row);m.require(raw['records']==8192,'lossless response record population differs')
        if lane=='node-equivalent':
            for point in ['before','after']:guard.validate_execution(command,arguments,row['nodeExecution'][point])
            m.require(row['nodeExecution']['before']['startTicksBefore']==row['nodeExecution']['after']['startTicksBefore'],'measured Node process identity changed')
    m.require(keys=={(lane,round,concurrency)for lane in ['node-equivalent','source','program','aot']for round in range(1,11)for concurrency in [1,16]},'measurement matrix differs')
    return len(rows)


def run():
    native_platform();m.S=STAGE;m.BUDGET=BUDGET
    m.require((STAGE/'prepared.json').is_file(),'native performance preparation required')
    require_read_only_inputs()
    dep=m.load('performance_dependencies',ROOT/'scripts/lib/maintenance/dependency_archive.py')
    retained_dependencies(dep);gate=qualify()
    inputs=json.loads((STAGE/'producer-inputs.json').read_text());refs=json.loads((STAGE/'producer-snapshot-references.json').read_text());m.verify_producers(inputs,refs)
    owner=m.load('performance_owner',ROOT/'scripts/lib/maintenance/bounded_acquisition.py')
    commands=json.loads((STAGE/'commands.json').read_text());counts={}
    for phase,record in commands.items():
        print('Starting '+phase+' ordinary native measurement.',flush=True)
        m.owned(phase,record['command'],record['environment'],owner,budget=BUDGET,timeout=1800)
        report=json.loads((STAGE/phase/'results.json').read_text());counts[phase]=validate_report(report,phase)
        print('Completed '+phase+': '+str(counts[phase])+' validated server rounds.',flush=True)
    retained_dependencies(dep);m.verify_producers(inputs,refs);qualify()
    m.write(STAGE/'state.json',{'status':'native-performance-acquisition-complete; independent raw replay and statistics pending','producerSha256':m.PRODUCER,'gateSha256':gate['sha256'],'serverRounds':counts,'validatedLoadResponses':sum(counts.values())*8192,'phaseNames':['initial-load','post-warmup'],'isolatedBaselinePromotionSteadyStateAcceptance':'unknown','metricAcceptance':'unknown; independent paired statistics pending','gaReady':False})
    print('Native workload acquisition complete; acceptance requires independent raw/statistical replay.',flush=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('mode',choices=['prepare','run']);parser.add_argument('--bundle',type=Path);parser.add_argument('--partial-archive',type=Path);parser.add_argument('--full-archive',type=Path);parser.add_argument('--node-distribution',type=Path);parser.add_argument('--bootstrap-receipt',type=Path);args=parser.parse_args()
    if args.mode=='prepare':prepare(args.bundle,args.partial_archive,args.full_archive,args.node_distribution,args.bootstrap_receipt)
    else:run()
