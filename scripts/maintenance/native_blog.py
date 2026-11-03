#!/usr/bin/env python3
"""Verify the replacement Blog acquisition owner with correctness-only native runs."""
from pathlib import Path
import argparse
import gzip
import hashlib
import json
import math
import sqlite3
import sys
import native_performance as shared
import blog_fixtures

m = shared.m
ROOT = m.ROOT
STAGE = ROOT / 'docs/plan/evidence/current-native-linux-x86-d73-blog-correctness-20261026T3'
COLLECTOR = ROOT / 'scripts/benchmarks/run_vjblog_api_baseline.mjs'
PROFILES = ['public-read', 'admin-read', 'category-edit', 'post-edit']
SOURCES = ['benchmarks/run_vjblog_api_baseline.mjs', 'maintenance/archive_owned_database.py', 'benchmarks/vjblog_ordinary_acquisition.test.mjs',
    'benchmarks/server_port_plan.mjs','benchmarks/server_port_plan.test.mjs']
REQUESTS=8192


def environment():
    return {'PATH': str(m.NODE_ROOT/'bin')+':'+str(m.PYTHON/'bin')+':/usr/local/bin:/usr/bin:/bin',
            'HOME': str(STAGE/'home'), 'TMPDIR': str(STAGE/'tmp'), 'LANG': 'C.UTF-8',
            'PYTHONDONTWRITEBYTECODE': '1', 'VJ_BINARY': str(m.B), 'VJ_ARTIFACT_ROOT': str(m.B.parent.parent),
            'BENCHMARK_MODE': 'correctness', 'BENCHMARK_REQUESTS': str(REQUESTS), 'BENCHMARK_ROUNDS': '1',
            'BENCHMARK_CONCURRENCIES': '1,16', 'BENCHMARK_PROMOTION_PRELOAD_MS': '0'}


def require_correctness_command(profile, record):
    expected = {**environment(), 'BENCHMARK_WORKLOAD_PROFILE':profile,
        'BENCHMARK_OUTPUT':str(STAGE/profile/'results.json'), 'BENCHMARK_RUN_ROOT_PARENT':str(STAGE/'products'/profile),
        'BENCHMARK_FIXTURE_MANIFEST':str(STAGE/'fixtures'/(profile+'.json'))}
    m.require(profile in PROFILES and record == {'command':[str(m.NODE),str(COLLECTOR)],'environment':expected},
        'Only the fixed correctness command is authorized by this stage')


def prepare(bundle, partial, full, node, bootstrap, fixture_archive=None):
    restored = shared.restore_frozen_environment(bundle, partial, full, node, bootstrap, stage=STAGE, sources=SOURCES)
    blog_fixtures.restore(fixture_archive)
    fixtures=blog_fixtures.create_manifests(STAGE)
    for name in ['home', 'tmp', 'products', *PROFILES]:
        (STAGE/name).mkdir()
    env = environment()
    m.node_probe(env); qualify_runtime(); m.share_retired_prerequisite(env)
    baseline={**restored['control']['coreMembers'],**restored['control']['extraMembers']};node_overlays={}
    for name in ['nodeVjblogDatabase.mjs','nodeVjblogDatabase.test.mjs']:
        target=ROOT/'benchmarks/http'/name;source=m.CONTROL.parent/'benchmarks/http'/name
        before=m.sha(target)if target.exists()else None
        m.require(not target.is_symlink()and before==baseline.get(str(target)),'Node database reference baseline differs')
        m.require(source.resolve(strict=True)==source and source.is_file()and source.stat().st_size<=1048576,'Node database reference source is noncanonical or unbounded')
        target.write_bytes(source.read_bytes());node_overlays[str(target)]={'before':before,'after':m.sha(target)}
    m.write(STAGE/'preparation.json', {'status': 'frozen-runtime-restored-current-comparator-correctness-pending',
        'producerSha256': m.PRODUCER, 'fullGateSha256': shared.FULL_GATE_SHA, 'collectorOverlay': restored['overlays'],
        'bootstrap': restored['bootstrap'], 'recoveredInputCopies': restored['recovered'], 'performance': 'not acquired',
        'nodeReferenceOverlay':node_overlays,'fullReplacementGateCurrent':False,
        'fullGateScope':'historical prerequisite only; current comparator correctness being established'})
    commands = {profile: {'command': [str(m.NODE), str(COLLECTOR)], 'environment': {**env,
        'BENCHMARK_WORKLOAD_PROFILE': profile, 'BENCHMARK_OUTPUT': str(STAGE/profile/'results.json'),
        'BENCHMARK_RUN_ROOT_PARENT': str(STAGE/'products'/profile),'BENCHMARK_FIXTURE_MANIFEST':str(fixtures[profile])}} for profile in PROFILES}
    m.write(STAGE/'commands.json', commands)
    m.write(STAGE/'budget.json', {'status': 'active-correctness-only-Blog-acquisition', 'retainedBudgetBytes': shared.BUDGET,
        'retirementReserveBytes': 33554432, 'profileDeadlineSeconds': 900, 'activeWritableRoot': str(STAGE),
        'immutableDependencyRoots': [str(p) for p in restored['allowed']], 'dependencyReadOnlyMountsRequired': True,
        'databaseArchiveMaxExpandedBytes': 67108864, 'plannedServerRounds': 32, 'plannedValidatedLoadResponses': 32*REQUESTS,
        'performanceRunsOrRatiosAuthorizedByThisStage': False})
    paths = [Path(__file__).resolve(), Path(shared.__file__).resolve(), Path(__file__).with_name('native_parity.py'),
        Path(__file__).with_name('native_parity_continue.py'), Path(__file__).with_name('native_parity_bootstrap.py'),
        ROOT/'scripts/lib/maintenance/bounded_acquisition.py', ROOT/'scripts/lib/maintenance/dependency_archive.py',
        ROOT/'scripts/lib/maintenance/repository_lock.py', STAGE/'preparation.json', STAGE/'commands.json', STAGE/'budget.json']
    paths += [ROOT/'scripts'/name for name in SOURCES]
    paths += [ROOT/'scripts/benchmarks'/name for name in ['process_metrics.mjs', 'node_execution_contract.mjs', 'node_execution_contract.py',
        'vjblog_response_contract.mjs', 'vjblog_mutation_contract.mjs', 'vjblog_admin_read_contract.mjs', 'sqlite_profile_contract.mjs']]
    paths += [Path(__file__).resolve().parents[2]/'tests/unit'/name for name in ['test_archive_owned_database.py','test_native_blog.py','test_native_performance.py','test_blog_fixtures.py']]
    paths += [Path(blog_fixtures.__file__).resolve(),*fixtures.values()]
    paths += [ROOT/'benchmarks/http'/name for name in ['nodeVjblogDatabase.mjs','nodeVjblogDatabase.test.mjs']]
    inputs = {str(p): m.sha(p) for p in paths}
    m.write(STAGE/'producer-inputs.json', inputs); m.snapshot_producers(inputs)
    m.write(STAGE/'prepared.json', {'status': 'ready-for-correctness-only; freeze dependency roots before run', 'fullGateSha256': shared.FULL_GATE_SHA})
    print('Blog correctness environment prepared; no performance acquisition.', flush=True)


def owned_path(value, parent=STAGE):
    path = Path(value)
    m.require(path.resolve(strict=True) == path and path.is_relative_to(parent) and path.is_file(), 'Blog evidence path differs')
    return path


def database_archive(record, parent, expected_state):
    path = owned_path(record['path'], parent)
    m.require(record['readbackVerified'] is True and record['codec'] == 'gzip' and path.stat().st_size == record['bytes'] and m.sha(path) == record['sha256'], 'Blog database archive differs')
    with gzip.open(path, 'rb') as stream:
        data = stream.read(67108865)
    m.require(0 < len(data) <= 67108864 and len(data) == record['plainBytes'] and hashlib.sha256(data).hexdigest() == record['plainSha256'], 'Blog database readback differs')
    return validate_database_bytes(data,expected_state)


def validate_database_bytes(data,expected_state):
    m.require(0<len(data)<=67108864,'Blog database expansion quota exceeded')
    connection = sqlite3.connect(':memory:')
    connection.row_factory = sqlite3.Row
    try:
        connection.deserialize(data)
        m.require(tuple(connection.execute('PRAGMA quick_check').fetchone()) == ('ok',), 'Archived database is invalid')
        observed = {'expected':None,'counts':{table:connection.execute('SELECT COUNT(*) FROM '+table).fetchone()[0]
                for table in ['posts','categories','post_revisions','refresh_tokens']}}
        expected = expected_state['expected']
        if expected is not None:
            schema = expected['schema']
            m.require(schema in ['committed-category-state/v1','committed-post-state/v1'], 'Unknown committed database contract')
            columns = "CAST(id AS TEXT) AS id,name,slug,description" if schema == 'committed-category-state/v1' else "CAST(id AS TEXT) AS id,title,slug,excerpt,body_source,status,COALESCE(published_at,'') AS published_at,CAST(COALESCE(cover_media_id,0) AS TEXT) AS cover_media_id,seo_title,seo_description"
            table = 'categories' if schema == 'committed-category-state/v1' else 'posts'
            items = []
            for item in expected['items']:
                value = connection.execute('SELECT '+columns+' FROM '+table+' WHERE id=?',(int(item['id']),)).fetchone()
                m.require(value is not None, 'Committed item is missing from archive'); items.append(dict(value))
            observed['expected'] = {'schema':schema,'items':items}
        if 'renderedPosts' in expected_state:
            observed['renderedPosts'] = [dict(connection.execute('SELECT CAST(id AS TEXT) AS id,body_source,body_html FROM posts WHERE id=?',(int(item['id']),)).fetchone()) for item in expected_state['renderedPosts']]
            revisions = [dict(row) for row in connection.execute('SELECT post_id,title,slug,excerpt,body_source,body_html,status,cover_media_id,seo_title,seo_description,published_at,category_ids_csv,tag_ids_csv,editor_user_id,editor_username,editor_display_name FROM post_revisions WHERE post_id>=30000 AND post_id<95536 ORDER BY post_id,title,slug,body_source')]
            observed['revisionCount'] = len(revisions)
            observed['revisionSemanticSha256'] = hashlib.sha256(json.dumps(revisions,ensure_ascii=False,separators=(',',':')).encode()).hexdigest()
        m.require(observed == expected_state,'Archived committed business state differs')
        return observed
    finally:
        connection.close()


def acquisition_concurrencies(mode,concurrencies=None):
    values=[1,16]if concurrencies is None else concurrencies
    m.require(mode in ['correctness','performance']and type(values)is list and all(type(c)is int for c in values)
        and values in [[1],[16],[1,16]]and(mode=='performance'or values==[1,16]),
        'Invalid Blog acquisition concurrency contract')
    return values


def validate_acquisition(report,profile,*,stage,mode,rounds,requests,preload_ms,concurrencies=None):
    concurrencies=acquisition_concurrencies(mode,concurrencies)
    count=4*len(concurrencies)*rounds
    m.require(mode in ['correctness','performance']and type(rounds)is int and rounds>0 and type(requests)is int and requests>=16 and preload_ms in [0,2000],'Invalid Blog acquisition contract')
    phase='initial-load'if preload_ms==0 else'post-warmup'
    expected_performance='not acquired'if mode=='correctness'else'raw acquisition only; independent response replay and statistics required'
    m.require(profile in PROFILES and report.get('schema') == 'vjblog-api-baseline/v2' and report.get('vjBinary') == str(m.B)
        and report.get('nodeVersion') == 'v24.22.1' and report.get('repoRoot') == str(ROOT)
        and report.get('performance') == expected_performance, 'Blog correctness report identity differs')
    config = report['configuration']
    m.require(config['mode'] == mode and config['profile'] == profile and config['rounds'] == rounds and config['requests'] == requests
        and type(config['concurrencies'])is list and config['concurrencies'] == concurrencies and all(type(c)is int for c in config['concurrencies'])and config['preloadMs'] == preload_ms and config['phase'] == phase, 'Blog correctness acquisition configuration differs')
    work = Path(report['workRoot']); m.require(work.resolve(strict=True) == work and work.is_relative_to(stage/'products'/profile), 'Blog working root differs')
    ports=report['networkPortPlan'];validate_port_plan(ports,count)
    port_record=report['networkPortPlanEvidence'];port_path=owned_path(port_record['path'],work)
    m.require(m.sha(port_path)==port_record['sha256']and json.loads(port_path.read_text())==ports,'Retained server-port plan differs')
    guard = m.load('blog_correctness_node_guard', ROOT/'scripts/benchmarks/node_execution_contract.py')
    guard.validate_execution(str(m.NODE), [str(COLLECTOR)], report['collectorExecution'])
    artifacts = report['artifactIdentities']; m.require(set(artifacts) == {'program','aot'}, 'Blog package population differs')
    for lane, record in artifacts.items():
        path = owned_path(record['path'], work); data = path.read_bytes()
        m.require(len(data) >= 12 and len(data) == record['sizeBytes'] and m.sha(path) == record['sha256'] and data[:4] == b'VJCP'
            and int.from_bytes(data[4:8], 'little') == 23 and bool(int.from_bytes(data[8:12], 'little') & 1) == (lane == 'aot'), 'Blog checked package bytes differ')
    manifest=stage/'fixtures'/(profile+'.json');fixture=json.loads(manifest.read_text())
    m.require(config['fixtureManifest']==str(manifest)and fixture['profile']==profile,'Fixed Blog fixture manifest differs')
    rows = report['results']; m.require(len(rows) == count, 'Blog complete correctness row matrix required'); keys = set(); seeds = {}; effects = {}
    for index,row in enumerate(rows):
        lane, concurrency = row['lane'], row['concurrency']; key = lane,row['round'],concurrency
        m.require(row['port']==ports['ports'][index],'Server-port plan mapping differs')
        m.require(lane in ['node-equivalent','source','program','aot'] and type(concurrency)is int and concurrency in concurrencies and key not in keys and type(row['round'])is int and row['round']in range(1,rounds+1), 'Blog row identity differs'); keys.add(key)
        command = str(m.NODE) if lane == 'node-equivalent' else str(m.B)
        arguments = [str(ROOT/'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')] if lane == 'node-equivalent' else ['run', str(ROOT/'vjblog/api.vj') if lane == 'source' else artifacts[lane]['path']]
        runtime='node-vjblog-equivalent'if lane=='node-equivalent'else'vjblog-api-'+lane
        m.require(row['schema']=='vj-blog-server-round/v2'and row['runtime']==runtime and row['phase']==phase and row['invocation'] == {'command':command,'arguments':arguments} and row['profile'] == profile and row['mode'] == mode
            and (row['metrics']is None if mode=='correctness'else isinstance(row['metrics'],dict))and row['warmupRequests']==(0 if preload_ms==0 else 48)and row['promotionPreloadMs']==preload_ms, 'Blog lane command or correctness-only boundary differs')
        m.require(row['shutdown'] == {'forced':False,'exitCode':0,'signal':None} and row['equivalenceValidated'] is True
            and row['requests'] == row['validatedResponseBodies'] == row['validatedResponseHeaders'] == requests, 'Blog validation or retirement differs')
        if lane == 'node-equivalent':
            m.require(row['nodeDatabaseImplementation'] == 'native-async-pool', 'Node database implementation label differs')
            for point in ['before','after']: guard.validate_execution(command, arguments, row['nodeExecution'][point])
            m.require(row['nodeExecution']['before']['startTicksBefore'] == row['nodeExecution']['after']['startTicksBefore'], 'Node process generation changed')
        raw = row['responseEvidence']; path = owned_path(raw['path'], work)
        m.require(raw['records'] == requests and raw['codec'] == 'gzip-json' and m.sha(path) == raw['sha256'], 'Blog lossless response archive differs')
        m.require(json.loads((path.parent/'result.json').read_text()) == row, 'Blog retained row differs')
        with gzip.open(path, 'rb') as stream: data = stream.read(16777217)
        m.require(len(data) <= 16777216, 'Blog response expansion quota exceeded')
        payload = json.loads(data)
        m.require(payload['schema'] == 'vj-blog-response-evidence/v1' and all(payload[k] == row[k] for k in ['mode','profile','lane','round','concurrency','requests']), 'Blog raw population identity differs')
        samples = payload['samples']; m.require(len(samples) == requests and {x['index'] for x in samples} == set(range(requests)), 'Blog per-response population differs')
        for sample in samples:
            m.require(set(sample) == ({'index','client','version','path','method','requestBody','statusCode','body','rawHeaders'}|({'latencyMs','requestStartedFromLoadMs'}if mode=='performance'else set())) and sample['statusCode'] == 200, 'Blog correctness response or timing boundary differs')
        if mode=='performance':validate_metrics(row,samples)
        state = row['fixture'];m.require(state['manifestSha256']==m.sha(manifest)and state['sourceSeedSha256']==fixture['seed']['sha256'],'Fixed Blog input identity differs'); m.require(state['beforeShutdown'] == state['afterShutdown'], 'Blog committed state changed on close')
        database_archive(state['databaseArchive'],work,state['afterShutdown'])
        seeds.setdefault(concurrency, set()).add(state['seedSha256'])
        effects.setdefault(concurrency,set()).add(json.dumps(state['afterShutdown'],sort_keys=True,ensure_ascii=False))
    m.require(keys == {(lane,r,c) for lane in ['node-equivalent','source','program','aot'] for r in range(1,rounds+1)for c in concurrencies} and all(len(values) == 1 for values in seeds.values()) and all(len(values)==1 for values in effects.values()), 'Blog inputs,effects or row matrix differ between runtimes')
    return len(rows)


def validate_report(report,profile):
    return validate_acquisition(report,profile,stage=STAGE,mode='correctness',rounds=1,requests=REQUESTS,preload_ms=0)


def validate_port_plan(plan,count):
    m.require(plan['schema']=='vj.acquisition-server-ports/v1'and plan['policy']=='unique unprivileged ports outside actual Linux ephemeral range','Server-port policy differs')
    bounds=plan['ephemeralRange'];minimum=plan['unprivilegedMinimum'];ports=plan['ports']
    m.require(len(bounds)==2 and all(type(p)is int for p in bounds)and 1<=bounds[0]<=bounds[1]<=65535
        and type(minimum)is int and 1024<=minimum<=65535,'Server-port kernel range differs')
    m.require(len(ports)==count and len(set(ports))==count and all(type(p)is int and minimum<=p<=65535
        and(p<bounds[0]or p>bounds[1])for p in ports),'Server ports overlap or enter the kernel ephemeral range')


def qualify_runtime():
    # This VJ-only prerequisite does not admit a changed Node comparator.
    sys.path.insert(0,str(ROOT/'scripts/checks/product'))
    from check_vj_complete_correctness_gate import authenticate_prerequisite
    path=m.T2/'vj-prerequisite.json';m.require(m.sha(path)==m.GATE_SHA,'Current VJ-only prerequisite differs')
    authenticate_prerequisite(path,m.B,m.TARGET)


def validate_metrics(row,samples):
    metrics=row['metrics']
    numeric=lambda value:type(value)in [int,float]and math.isfinite(value)and value>=0
    def equal(actual,expected):m.require(numeric(actual)and math.isclose(actual,expected,rel_tol=1e-9,abs_tol=1e-8),'Blog raw metric arithmetic differs')
    duration=metrics['loadDurationMs'];m.require(numeric(duration)and duration>0,'Blog load duration is invalid')
    latencies=[];last=0
    for sample in samples:
        latency=sample['latencyMs'];start=sample['requestStartedFromLoadMs'];m.require(numeric(latency)and numeric(start),'Blog raw timing is invalid')
        latencies.append(latency);last=max(last,start+latency)
    m.require(last<=duration+1,'Blog response completion exceeds load window')
    equal(metrics['throughputRequestsPerSecond'],len(samples)*1000/duration)
    latencies.sort()
    for name,p in [('p50',.5),('p95',.95),('p99',.99),('max',1)]:equal(metrics['latencyMs'][name],latencies[min(len(samples)-1,math.floor(len(samples)*p))])
    cpu=metrics['cpuObservations'];start=cpu['startProcessMs'];end=cpu['endProcessMs']
    if numeric(start)and numeric(end)and end>=start:
        equal(metrics['cpuProcessTimeMs'],end-start);equal(metrics['cpuMsPerValidatedResponse'],(end-start)/len(samples))
    else:m.require(metrics['cpuProcessTimeMs']is None and metrics['cpuMsPerValidatedResponse']is None,'Unknown CPU must remain unknown')
    equal(metrics['clientCpuUtilizationPercent'],metrics['clientCpuMs']/duration*100)
    for field in ['timeToApplicationReadyMs','timeToFirstValidResponseMs','timeToAllPathsReadyMs','timeToFirstLoadResponseMs']:
        m.require(numeric(metrics[field]),'Blog startup boundary is invalid')
    m.require(metrics['timeToFirstValidResponseMs']<=metrics['timeToApplicationReadyMs']<=metrics['timeToAllPathsReadyMs']<=metrics['timeToFirstLoadResponseMs'],'Blog startup boundaries are mislabeled')
    for field in ['readinessRssBytes','loadStartRssBytes','rssEndBytes','peakRssBytesThroughLoad','peakRssBytesBeforeShutdown']:
        m.require(metrics[field]is None or type(metrics[field])is int and metrics[field]>0 and metrics[field]%1024==0,'Blog memory must have positive KiB-aligned byte units or remain unknown')
    if metrics['peakRssBytesThroughLoad']is not None and metrics['rssEndBytes']is not None:m.require(metrics['peakRssBytesThroughLoad']>=metrics['rssEndBytes'],'Blog peak RSS is inconsistent')
    # Linux task_mem() permits inconsistent asynchronous RSS snapshots across reads.
    # Preserve both reported HWM checkpoints; neither proves an exact lifetime peak.
    load_peak=metrics['peakRssBytesThroughLoad'];shutdown_peak=metrics['peakRssBytesBeforeShutdown']
    return {'source':'linux-proc-status','precision':'approximate kernel checkpoint observations',
        'loadEndReportedHwmBytes':load_peak,'preShutdownReportedHwmBytes':shutdown_peak,
        'reportedHwmDecreased':None if load_peak is None or shutdown_peak is None else shutdown_peak<load_peak,
        'exactLifetimePeakRssBytes':None}


def run():
    shared.native_platform(); m.S = STAGE; m.BUDGET = shared.BUDGET
    m.require((STAGE/'prepared.json').is_file(), 'Blog correctness preparation required')
    shared.require_read_only_inputs()
    blog_fixtures.require_read_only_inputs(STAGE)
    dep = m.load('blog_dependencies', ROOT/'scripts/lib/maintenance/dependency_archive.py')
    shared.retained_dependencies(dep); qualify_runtime()
    inputs = json.loads((STAGE/'producer-inputs.json').read_text()); refs = json.loads((STAGE/'producer-snapshot-references.json').read_text()); m.verify_producers(inputs, refs)
    owner = m.load('blog_bounded_owner', ROOT/'scripts/lib/maintenance/bounded_acquisition.py')
    counts = {}
    for profile, record in json.loads((STAGE/'commands.json').read_text()).items():
        require_correctness_command(profile,record)
        env = record['environment']
        print('Starting correctness-only Blog '+profile, flush=True)
        m.owned(profile, record['command'], env, owner, budget=shared.BUDGET, timeout=900)
        counts[profile] = validate_report(json.loads((STAGE/profile/'results.json').read_text()), profile)
        m.owned(profile+'-raw-replay',[str(m.NODE),str(COLLECTOR),'--replay',str(STAGE/profile/'results.json')],env,owner,budget=shared.BUDGET,timeout=60)
        replay=json.loads((STAGE/(profile+'-raw-replay.stdout')).read_text())
        m.require(replay['serverRounds']==8 and replay['validatedResponses']==8*REQUESTS,'Blog raw business response replay differs')
    shared.retained_dependencies(dep); qualify_runtime(); m.verify_producers(inputs, refs)
    m.write(STAGE/'state.json', {'status':'Blog-ordinary-owner-correctness-complete; independent replay pending', 'producerSha256':m.PRODUCER,
        'fullGateSha256':shared.FULL_GATE_SHA,'fullReplacementGateCurrent':False,
        'fullGateScope':'historical; changed comparator full gate still requires requalification',
        'serverRounds':counts,'validatedLoadResponses':sum(counts.values())*REQUESTS,
        'performance':'not acquired','nodePerformanceRatios':'not acquired','gaReady':False})
    print('Blog ordinary acquisition owner correctness complete; no performance comparison.', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__); parser.add_argument('mode', choices=['prepare','run'])
    for name in ['bundle','partial-archive','full-archive','node-distribution','bootstrap-receipt','fixture-archive']:parser.add_argument('--'+name,type=Path)
    args = parser.parse_args()
    if args.mode == 'prepare':prepare(args.bundle,args.partial_archive,args.full_archive,args.node_distribution,args.bootstrap_receipt,args.fixture_archive)
    else:run()
