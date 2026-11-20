"""Target-independent lossless Blog correctness packet validation."""
from __future__ import annotations

from dataclasses import dataclass, field
import gzip
import hashlib
import json
from pathlib import Path
import sqlite3
from typing import Callable

from correctness_evidence import digest, require

PROFILES = ('public-read', 'admin-read', 'category-edit', 'post-edit')
LANES = ('node-equivalent', 'source', 'program', 'aot')
REQUESTS = 8192
CONCURRENCIES = [1, 16]
MAX_RESPONSE_BYTES = 64 * 1024 * 1024


@dataclass(frozen=True)
class PacketContext:
    root: Path
    stage: Path
    binary: Path
    node: Path
    node_version: str
    validate_execution: Callable
    process_generations: set[tuple[int, str]] = field(default_factory=set, compare=False)
    package_root: Path | None = None


def bind_process(context: PacketContext, command: str, arguments: list[str], observations: list[dict], pid: int) -> None:
    require(type(pid) is int and pid > 0 and bool(observations), 'Actual process PID is required')
    for observed in observations:
        context.validate_execution(command, arguments, observed)
        require(type(observed.get('pid')) is int and observed['pid'] == pid,
                'Kernel process observation belongs to another child PID')
    births = {observed['startTicksBefore'] for observed in observations}
    require(len(births) == 1, 'Process generation changed between kernel observations')
    generation = (pid, observations[0]['startTicksBefore'])
    require(generation not in context.process_generations, 'Kernel process generation reused for another round')
    context.process_generations.add(generation)


def clean_shutdown(value: dict) -> bool:
    return (set(value) == {'forced', 'exitCode', 'signal'} and value['forced'] is False
            and type(value['exitCode']) is int and value['exitCode'] == 0 and value['signal'] is None)


def owned_path(value: str, parent: Path) -> Path:
    path = Path(value)
    require(path.is_absolute() and not path.is_symlink() and path.resolve(strict=True) == path
            and path.is_relative_to(parent) and path.is_file(), 'Blog evidence path differs')
    return path


def validate_database_bytes(data: bytes, expected_state: dict) -> dict:
    require(0 < len(data) <= 67108864, 'Blog database expansion quota exceeded')
    connection = sqlite3.connect(':memory:')
    connection.row_factory = sqlite3.Row
    try:
        connection.deserialize(data)
        require(tuple(connection.execute('PRAGMA quick_check').fetchone()) == ('ok',),
                'Archived database is invalid')
        observed = {'expected': None, 'counts': {
            table: connection.execute('SELECT COUNT(*) FROM ' + table).fetchone()[0]
            for table in ('posts', 'categories', 'post_revisions', 'refresh_tokens')}}
        expected = expected_state['expected']
        if expected is not None:
            schema = expected['schema']
            require(schema in ('committed-category-state/v1', 'committed-post-state/v1'),
                    'Unknown committed database contract')
            columns = ('CAST(id AS TEXT) AS id,name,slug,description'
                       if schema == 'committed-category-state/v1' else
                       "CAST(id AS TEXT) AS id,title,slug,excerpt,body_source,status,COALESCE(published_at,'') AS published_at,CAST(COALESCE(cover_media_id,0) AS TEXT) AS cover_media_id,seo_title,seo_description")
            table = 'categories' if schema == 'committed-category-state/v1' else 'posts'
            items = []
            for item in expected['items']:
                row = connection.execute('SELECT ' + columns + ' FROM ' + table + ' WHERE id=?',
                                         (int(item['id']),)).fetchone()
                require(row is not None, 'Committed item is missing from archive')
                items.append(dict(row))
            observed['expected'] = {'schema': schema, 'items': items}
        if 'renderedPosts' in expected_state:
            rendered = []
            for item in expected_state['renderedPosts']:
                row = connection.execute('SELECT CAST(id AS TEXT) AS id,body_source,body_html FROM posts WHERE id=?',
                                         (int(item['id']),)).fetchone()
                require(row is not None, 'Rendered post is missing from archive')
                rendered.append(dict(row))
            observed['renderedPosts'] = rendered
            revisions = [dict(row) for row in connection.execute(
                'SELECT post_id,title,slug,excerpt,body_source,body_html,status,cover_media_id,seo_title,seo_description,published_at,category_ids_csv,tag_ids_csv,editor_user_id,editor_username,editor_display_name FROM post_revisions WHERE post_id>=30000 AND post_id<95536 ORDER BY post_id,title,slug,body_source')]
            observed['revisionCount'] = len(revisions)
            observed['revisionSemanticSha256'] = hashlib.sha256(json.dumps(
                revisions, ensure_ascii=False, separators=(',', ':')).encode()).hexdigest()
        require(observed == expected_state, 'Archived committed business state differs')
        return observed
    finally:
        connection.close()


def database_archive(record: dict, parent: Path, expected_state: dict) -> dict:
    path = owned_path(record['path'], parent)
    require(record['readbackVerified'] is True and record['codec'] == 'gzip'
            and path.stat().st_size == record['bytes'] and digest(path) == record['sha256'],
            'Blog database archive differs')
    with gzip.open(path, 'rb') as stream:
        data = stream.read(67108865)
    require(0 < len(data) <= 67108864 and len(data) == record['plainBytes']
            and hashlib.sha256(data).hexdigest() == record['plainSha256'],
            'Blog database readback differs')
    return validate_database_bytes(data, expected_state)


def validate_port_plan(plan: dict, count: int) -> None:
    require(plan['schema'] == 'vj.acquisition-server-ports/v1'
            and plan['policy'] in {'unique unprivileged ports outside actual Linux ephemeral range',
                                   'unique unprivileged ports outside declared ephemeral range'},
            'Server-port policy differs')
    bounds, minimum, ports = plan['ephemeralRange'], plan['unprivilegedMinimum'], plan['ports']
    require(len(bounds) == 2 and all(type(p) is int for p in bounds)
            and 1 <= bounds[0] <= bounds[1] <= 65535 and type(minimum) is int
            and 1024 <= minimum <= 65535, 'Server-port kernel range differs')
    require(len(ports) == count and len(set(ports)) == count
            and all(type(p) is int and minimum <= p <= 65535
                    and (p < bounds[0] or p > bounds[1]) for p in ports),
            'Server ports overlap or enter the kernel ephemeral range')


def validate_acquisition(runtime: PacketContext, report: dict, profile: str, commitments: list[dict]) -> int:
    require(profile in PROFILES and report.get('schema') == 'vjblog-api-baseline/v2'
            and report.get('vjBinary') == str(runtime.binary)
            and report.get('nodeVersion') == runtime.node_version
            and report.get('repoRoot') == str(runtime.root)
            and report.get('performance') == 'not acquired', 'Blog correctness report identity differs')
    config = report['configuration']
    package = runtime.package_root or runtime.root / 'vjblog'
    require(config.get('packageRoot', str(runtime.root / 'vjblog')) == str(package),
            'Blog package root differs')
    require(config['mode'] == 'correctness' and config['profile'] == profile
            and type(config['rounds']) is int and config['rounds'] == 1
            and type(config['requests']) is int and config['requests'] == REQUESTS
            and config['concurrencies'] == CONCURRENCIES
            and all(type(c) is int for c in config['concurrencies'])
            and config['preloadMs'] == 0 and config['phase'] == 'initial-load',
            'Blog correctness acquisition configuration differs')
    work = Path(report['workRoot'])
    require(work.resolve(strict=True) == work and work.is_relative_to(runtime.stage / 'products' / profile),
            'Blog working root differs')
    ports = report['networkPortPlan']
    validate_port_plan(ports, 8)
    port_record = report['networkPortPlanEvidence']
    port_path = owned_path(port_record['path'], work)
    port_bytes = port_path.read_bytes()
    require(hashlib.sha256(port_bytes).hexdigest() == port_record['sha256']
            and json.loads(port_bytes) == ports, 'Retained server-port plan differs')
    collector = runtime.root / 'scripts/benchmarks/run_vjblog_api_baseline.mjs'
    bind_process(runtime, str(runtime.node), [str(collector)], [report['collectorExecution']], report['collectorPid'])
    artifacts = report['artifactIdentities']
    require(set(artifacts) == {'program', 'aot'}, 'Blog package population differs')
    for lane, record in artifacts.items():
        path = owned_path(record['path'], work)
        data = path.read_bytes()
        require(len(data) >= 12 and len(data) == record['sizeBytes']
                and hashlib.sha256(data).hexdigest() == record['sha256'] and data[:4] == b'VJCP'
                and int.from_bytes(data[4:8], 'little') == 23
                and bool(int.from_bytes(data[8:12], 'little') & 1) == (lane == 'aot'),
                'Blog checked package bytes differ')
    manifest = runtime.stage / 'fixtures' / (profile + '.json')
    fixture_bytes = manifest.read_bytes()
    fixture = json.loads(fixture_bytes)
    require(config['fixtureManifest'] == str(manifest) and fixture['profile'] == profile,
            'Fixed Blog fixture manifest differs')
    rows = report['results']
    require(len(rows) == 8 and len(commitments) == 8, 'Blog complete correctness row matrix required')
    keys, seeds, effects = set(), {}, {}
    for index, row in enumerate(rows):
        lane, concurrency = row['lane'], row['concurrency']
        key = lane, row['round'], concurrency
        require(row['port'] == ports['ports'][index], 'Server-port plan mapping differs')
        require(lane in LANES and type(concurrency) is int and concurrency in CONCURRENCIES
                and type(row['round']) is int and row['round'] == 1 and key not in keys,
                'Blog row identity differs')
        keys.add(key)
        command = str(runtime.node) if lane == 'node-equivalent' else str(runtime.binary)
        arguments = ([str(runtime.root / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')]
                     if lane == 'node-equivalent' else ['run', str(package / 'api.vj')
                     if lane == 'source' else artifacts[lane]['path']])
        expected_runtime = 'node-vjblog-equivalent' if lane == 'node-equivalent' else 'vjblog-api-' + lane
        require(row['schema'] == 'vj-blog-server-round/v2' and row['runtime'] == expected_runtime
                and row['phase'] == 'initial-load' and row['invocation'] == {'command': command, 'arguments': arguments}
                and row['profile'] == profile and row['mode'] == 'correctness' and row['metrics'] is None
                and row['warmupRequests'] == 0 and row['promotionPreloadMs'] == 0,
                'Blog lane command or correctness-only boundary differs')
        require(clean_shutdown(row['shutdown'])
                and row['equivalenceValidated'] is True
                and row['requests'] == row['validatedResponseBodies'] == row['validatedResponseHeaders'] == REQUESTS,
                'Blog validation or retirement differs')
        if lane == 'node-equivalent':
            require(row['nodeDatabaseImplementation'] == 'native-async-pool', 'Node database implementation differs')
            bind_process(runtime, command, arguments, [row['nodeExecution'][point] for point in ('before', 'after')], row['childPid'])
        raw = row['responseEvidence']
        path = owned_path(raw['path'], work)
        require(raw['records'] == REQUESTS and raw['codec'] == 'gzip-json' and digest(path) == raw['sha256'],
                'Blog lossless response archive differs')
        require(json.loads((path.parent / 'result.json').read_bytes()) == row, 'Blog retained row differs')
        with gzip.open(path, 'rb') as stream:
            data = stream.read(MAX_RESPONSE_BYTES + 1)
        require(len(data) <= MAX_RESPONSE_BYTES, 'Blog response expansion quota exceeded')
        payload = json.loads(data)
        require(payload['schema'] == 'vj-blog-response-evidence/v1'
                and all(payload[k] == row[k] for k in ('mode', 'profile', 'lane', 'round', 'concurrency', 'requests')),
                'Blog raw population identity differs')
        samples = payload['samples']
        require(len(samples) == REQUESTS and {x['index'] for x in samples} == set(range(REQUESTS)),
                'Blog per-response population differs')
        for sample in samples:
            require(set(sample) == {'index', 'client', 'version', 'path', 'method', 'requestBody', 'statusCode', 'body', 'rawHeaders'}
                    and sample['statusCode'] == 200, 'Blog correctness response or timing boundary differs')
        state = row['fixture']
        commitment = commitments[index]
        require(set(commitment) == {'profile', 'lane', 'round', 'concurrency', 'expected'}
                and all(commitment[key] == row[key] for key in ('profile', 'lane', 'round', 'concurrency'))
                and commitment['expected'] == state['afterShutdown']['expected'],
                'Committed database state is not bound to validated requests')
        require(state['manifestSha256'] == hashlib.sha256(fixture_bytes).hexdigest()
                and state['sourceSeedSha256'] == fixture['seed']['sha256'], 'Fixed Blog input identity differs')
        require(state['beforeShutdown'] == state['afterShutdown'], 'Blog committed state changed on close')
        database_archive(state['databaseArchive'], work, state['afterShutdown'])
        seeds.setdefault(concurrency, set()).add(state['seedSha256'])
        effects.setdefault(concurrency, set()).add(json.dumps(state['afterShutdown'], sort_keys=True, ensure_ascii=False))
    require(keys == {(lane, 1, c) for lane in LANES for c in CONCURRENCIES}
            and all(len(values) == 1 for values in seeds.values())
            and all(len(values) == 1 for values in effects.values()),
            'Blog inputs,effects or row matrix differ between runtimes')
    return len(rows)
