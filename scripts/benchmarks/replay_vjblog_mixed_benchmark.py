"""Replay mixed lifecycle ledgers, resource metrics and every Node floor."""
import argparse
import base64
from collections import Counter
from datetime import datetime, timezone
import json
import math
from pathlib import Path
import statistics

from bench_vjblog_d14k import cpu_delta
from bench_vjblog_mixed import MIXED_READ_PATHS, MIXED_WORKLOAD_VERSION, validate_persistence
from check_vjblog_d14k_products import REQUIRED_HEADERS, digest, validate_headers


def read(path):
    return json.loads(path.read_text())


def json_matches(actual, expected):
    if isinstance(expected, dict):
        return isinstance(actual, dict) and actual.keys() == expected.keys() and all(
            json_matches(actual[key], value) for key, value in expected.items())
    if isinstance(expected, list):
        return isinstance(actual, list) and len(actual) == len(expected) and all(
            json_matches(a, b) for a, b in zip(actual, expected))
    if isinstance(expected, bool) or expected is None or isinstance(expected, str):
        return type(actual) is type(expected) and actual == expected
    return isinstance(actual, (int, float)) and not isinstance(actual, bool) and actual == expected


def public_body(form, identifier, actual, mutation, creation, previous):
    visible = form['status'] in ('scheduled', 'published') and form['published_at'] != '9999-01-01 00:00:00'
    if not visible:
        return 404, {'error': 'not_found', 'message': 'Post not found.'}, previous
    post = actual['post']
    for key, receipt in (('created_at', creation), ('updated_at', mutation)):
        timestamp = datetime.strptime(post[key], '%Y-%m-%d %H:%M:%S').replace(tzinfo=timezone.utc).timestamp() * 1000
        assert receipt['dispatchEpochMs'] - 1000 <= timestamp <= receipt['completedEpochMs'] + 1000
    if previous is not None:
        assert post['created_at'] == previous
    expected = {'id': identifier, 'title': form['title'], 'slug': form['slug'], 'excerpt': form['excerpt'],
        'published_at': form['published_at'], 'author_username': 'admin', 'author_display_name': 'User 001',
        'cover_media_id': '1', 'cover_storage_path': 'media/uploads/cover-0001.png',
        'cover_alt_text': 'Cover 0001', 'cover_mime_type': 'image/png', 'updated_at': post['updated_at'],
        'body_html': '<p>Lifecycle body.</p>', 'created_at': post['created_at'],
        'cover_original_name': 'cover-0001.png', 'cover_size_bytes': '68',
        'categories': [{'id': str(n), 'name': f'Category {n:03d}', 'slug': f'category-{n:03d}',
                        'description': f'Category description {n:03d}'} for n in (1, 2)],
        'tags': [{'id': str(n), 'name': f'Tag {n:03d}', 'slug': f'tag-{n:03d}', 'description': ''} for n in (3, 4)]}
    return 200, {'post': expected}, post['created_at']


def replay_lane(lane, record, config, cases):
    assert read(lane / 'result.json') == {k: v for k, v in record.items() if k not in ('round', 'variant')}
    assert record['passed'] and record['persistenceBeforeShutdown']['passed'] and record['persistenceAfterShutdown']['passed']
    owners = {item['name']: item for item in record['retirement']}
    assert set(owners) == {'client', 'server'} and len(record['retirement']) == 2
    assert owners['client']['pid'] != owners['server']['pid']
    assert all(item['passed'] and item['processGroupExited'] and not item.get('forcedCleanup')
               and item['finalExitCode'] == 0 for item in owners.values())
    client_config = read(lane / 'client-config.json')
    assert client_config['cases'] == cases and client_config['requiredHeaders'] == REQUIRED_HEADERS
    for child, parent in (('writers', 'writers'), ('cycles', 'cycles'), ('readers', 'readers'), ('readRepetitions', 'read_repetitions')):
        assert client_config[child] == config[parent]
    client = read(lane / 'client/result.json')
    assert client['passed'] and not client['failures']
    requests = [json.loads(line) for line in (lane / 'client/requests.jsonl').read_text().splitlines()]
    attempts = [json.loads(line) for line in (lane / 'client/attempts.jsonl').read_text().splitlines()]
    outcomes = [json.loads(line) for line in (lane / 'client/outcomes.jsonl').read_text().splitlines()]
    cycles = config['writers'] * config['cycles']
    count = cycles * 14 + config['readers'] * config['read_repetitions'] * len(cases)
    assert len(requests) == len(attempts) == len(outcomes) == count
    assert client['validatedResponses'] == count and client['completedLifecycles'] == cycles
    by_sequence = {r['sequence']: r for r in requests}
    assert set(by_sequence) == set(range(count))
    assert {r['sequence']: r for r in outcomes} == by_sequence and len({r['sequence'] for r in outcomes}) == count
    assert {r['sequence'] for r in attempts} == set(range(count))
    for attempt in attempts:
        assert not attempt['validated']
        for key, value in attempt.items():
            if key != 'validated':
                assert by_sequence[attempt['sequence']][key] == value
    phase_start = int(client['phaseStartedMonotonicNanoseconds'])
    phase_end = int(client['phaseEndedMonotonicNanoseconds'])
    assert phase_end > phase_start and client['phaseElapsedNanoseconds'] == phase_end - phase_start
    decoded = {}
    for r in requests:
        assert r['validated'] and not r.get('error')
        start, end = int(r['dispatchMonotonicNanoseconds']), int(r['completedMonotonicNanoseconds'])
        assert phase_start <= int(r['startedMonotonicNanoseconds']) <= start <= end <= phase_end
        assert r['latencyNanoseconds'] == end - start
        raw = base64.b64decode(r['responseBase64'], validate=True)
        assert raw.decode('utf8') == r['responseUtf8']
        decoded[r['sequence']] = json.loads(raw)
        headers = r['headers']
        assert len(headers) % 2 == 0
        validate_headers({'headerPairs': list(zip(headers[::2], headers[1::2]))})
    lifecycles = read(lane / 'client/lifecycles.json')
    assert {(x['worker'], x['cycle']) for x in lifecycles} == {
        (worker, cycle) for worker in range(config['writers']) for cycle in range(config['cycles'])}
    used = set()

    def claim(sequence, kind, method, path, body=None):
        assert sequence not in used
        used.add(sequence)
        receipt = by_sequence[sequence]
        assert (receipt['kind'], receipt['method'], receipt['path']) == (kind, method, path)
        assert receipt.get('requestBody') == body
        return receipt

    worker_completions = {}
    for life in sorted(lifecycles, key=lambda item: (item['worker'], item['cycle'])):
        assert life['completed'] and len(life['phases']) == 6
        slug, identifier = life['slug'], life['id']
        assert identifier.isdigit() and int(identifier) > 0
        creation = previous = None
        last_completion = worker_completions.get(life['worker'], phase_start)
        for index, ((status, published, title), phase) in enumerate(zip([
                ('draft', '', 'Created'), ('draft', '', 'Edited'), ('scheduled', '9999-01-01 00:00:00', 'Future'),
                ('scheduled', '2024-01-01 00:00:00', 'Due'), ('published', '2024-01-01 00:00:00', 'Published'),
                ('archived', '', 'Archived')], life['phases'])):
            form = {'title': title, 'slug': slug, 'excerpt': 'Lifecycle excerpt', 'body_source': 'Lifecycle body.',
                'status': status, 'published_at': published, 'cover_media_id': '1', 'category_ids': ['1', '2'],
                'tag_ids': ['3', '4'], 'seo_title': 'Lifecycle SEO', 'seo_description': 'Lifecycle description'}
            assert phase['form'] == form
            mutation = claim(phase['mutationSequence'], 'write', 'POST' if index == 0 else 'PATCH',
                             '/api/v1/admin/posts' + ('' if index == 0 else '/' + identifier), form)
            assert int(mutation['dispatchMonotonicNanoseconds']) >= last_completion
            assert mutation['status'] == (201 if index == 0 else 200)
            assert json_matches(decoded[mutation['sequence']], {'post': {'id': identifier, 'slug': slug, 'status': status}})
            creation = creation or mutation
            public = claim(phase['publicReadSequence'], 'lifecycle-read', 'GET', '/api/posts/' + slug)
            assert int(public['dispatchMonotonicNanoseconds']) >= int(mutation['completedMonotonicNanoseconds'])
            expected_status, expected_body, previous = public_body(form, identifier, decoded[public['sequence']], mutation, creation, previous)
            assert public['status'] == expected_status and json_matches(decoded[public['sequence']], expected_body)
            last_completion = int(public['completedMonotonicNanoseconds'])
        deletion = claim(life['deletionSequence'], 'write', 'DELETE', '/api/v1/admin/posts/' + identifier)
        assert int(deletion['dispatchMonotonicNanoseconds']) >= last_completion
        assert deletion['status'] == 200 and json_matches(decoded[deletion['sequence']], {'ok': True, 'id': identifier})
        deleted = claim(life['deletedReadSequence'], 'lifecycle-read', 'GET', '/api/posts/' + slug)
        assert int(deleted['dispatchMonotonicNanoseconds']) >= int(deletion['completedMonotonicNanoseconds'])
        assert deleted['status'] == 404 and json_matches(decoded[deleted['sequence']], {'error': 'not_found', 'message': 'Post not found.'})
        worker_completions[life['worker']] = int(deleted['completedMonotonicNanoseconds'])
    background_counts = Counter()
    oracle = {case['path']: case for case in cases}
    for r in requests:
        if r['sequence'] in used:
            continue
        claim(r['sequence'], 'background-read', 'GET', r['path'])
        case = oracle[r['path']]
        assert r['status'] == case['status'] and json_matches(decoded[r['sequence']], case['body'])
        background_counts[r['path']] += 1
    assert all(background_counts[case['path']] == config['readers'] * config['read_repetitions'] for case in cases)
    assert len(used) == count
    validate_persistence(lane / 'data/vjblog.db', lifecycles, read(lane / 'business-before.json'),
                         read(lane / 'revisions-before.json'), cycles)
    before, after = read(lane / 'resources-before.json'), read(lane / 'resources-after.json')
    for snapshot in (before, after):
        assert snapshot['schema'] == 'darwin-task-info/v1' and snapshot['pid'] == owners['server']['pid']
        assert int(snapshot['timebaseNumer']) > 0 and int(snapshot['timebaseDenom']) > 0
        assert int(snapshot['snapshotEndTicks']) >= int(snapshot['snapshotBeginTicks']) >= int(snapshot['processStartTicks'])
        assert int(snapshot['peakResidentSetBytes']) >= int(snapshot['residentSetBytes']) > 0
    assert int(after['snapshotBeginTicks']) >= int(before['snapshotEndTicks'])
    elapsed = (phase_end - phase_start) / 1e9
    metrics = {'throughputPerSecond': count / elapsed, 'lifecyclesPerSecond': cycles / elapsed,
        'cpuNanosecondsPerResponse': cpu_delta(before, after) / count,
        'cpuNanosecondsPerLifecycle': cpu_delta(before, after) / cycles,
        'peakResidentSetBytes': int(after['peakResidentSetBytes'])}
    for kind in ('all', 'write', 'lifecycle-read', 'background-read'):
        durations = sorted(r['latencyNanoseconds'] / 1e6 for r in requests if kind == 'all' or r['kind'] == kind)
        if durations:
            metrics[kind + 'P95Milliseconds'] = durations[math.ceil(len(durations) * .95) - 1]
    for key, value in metrics.items():
        assert math.isclose(value, record['metrics'][key], rel_tol=1e-12, abs_tol=1e-6)
    timing = record['startupTiming']
    startup = (int(timing['firstHealthCaptureCompletedMonotonicNanoseconds']) - int(timing['launchStartedMonotonicNanoseconds'])) / 1e6
    assert startup > 0 and math.isclose(startup, record['readyAndFirstValidResponseMs'], abs_tol=1e-6)
    metrics['readyAndFirstValidResponseMs'] = startup
    return metrics


def replay(root):
    final, config, pins = (read(root / name) for name in ('final-result.json', 'configuration.json', 'input-identities.json'))
    assert final['passed'] and final['inputsUnchanged']
    assert config['workloadVersion'] == MIXED_WORKLOAD_VERSION
    assert all(digest(Path(path)) == sha for path, sha in pins.items())
    oracle_path = Path(config['dataset']) / 'oracle.json'
    assert str(oracle_path) in pins
    cases = [case for case in read(oracle_path)['cases'] if case['path'] in MIXED_READ_PATHS]
    assert len(cases) == len(MIXED_READ_PATHS)
    variants = ['vj-source'] + (['vj-artifact'] if config['artifact'] else []) + ['node-sync', 'node-workers']
    records = read(root / 'results.json')
    assert len(records) == config['rounds'] * len(variants)
    grouped = {}
    for offset, record in enumerate(records):
        index = offset // len(variants)
        order = variants if index % 2 == 0 else list(reversed(variants))
        name = order[offset % len(variants)]
        assert record['round'] == index and record['variant'] == name
        grouped[index, name] = replay_lane(root / f'r{index:02d}-{name}', record, config, cases)
    comparisons, failures = [], []
    for index in range(config['rounds']):
        for subject in variants:
            if not subject.startswith('vj-'):
                continue
            for baseline in ('node-sync', 'node-workers'):
                ratios = {}
                for key, value in grouped[index, subject].items():
                    control = grouped[index, baseline][key]
                    assert math.isfinite(value) and value >= 0 and math.isfinite(control) and control > 0
                    ratio = value / control
                    ratios[key] = ratio
                    passed = ratio >= .5 if key in ('throughputPerSecond', 'lifecyclesPerSecond') else ratio <= 2
                    if not passed:
                        failures.append(dict(round=index, subject=subject, baseline=baseline, metric=key, ratio=ratio))
                comparisons.append(dict(round=index, subject=subject, baseline=baseline, ratios=ratios))
    absolutes = {}
    for name in variants:
        absolutes[name] = {}
        for key in grouped[0, name]:
            values = [grouped[index, name][key] for index in range(config['rounds'])]
            absolutes[name][key] = {'median': statistics.median(values), 'minimum': min(values), 'maximum': max(values)}
    minimum_phase_seconds = min(read(root / f'r{record["round"]:02d}-{record["variant"]}'
                                    / 'client/result.json')['phaseElapsedNanoseconds'] / 1e9 for record in records)
    result = {'replayPassed': True, 'rounds': config['rounds'], 'selectedMetricFloorsPassed': not failures,
              'minimumRequestPhaseSeconds': minimum_phase_seconds,
              'sustainedDurationQualified': minimum_phase_seconds >= 5,
              'repeatedRoundsQualified': config['rounds'] >= 10,
              'selectedSustainedPerformanceGatePassed': not failures and minimum_phase_seconds >= 5 and config['rounds'] >= 10,
              'absoluteSummary': absolutes, 'comparisons': comparisons, 'failures': failures,
              'scope': 'fixed D14K post lifecycle mix; listener readiness and full production goal remain unqualified'}
    (root / 'replay.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    result = replay(parser.parse_args().root.resolve())
    print(json.dumps({key: result[key] for key in ('replayPassed', 'rounds', 'selectedMetricFloorsPassed', 'failures')}))
