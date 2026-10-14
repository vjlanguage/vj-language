"""Independently replay fixed-work metrics and every individual Node floor."""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import statistics

from bench_vjblog_d14k import cpu_delta
from check_vjblog_d14k_products import REQUIRED_HEADERS, digest, validate_headers


METRICS = ['readyAndFirstValidResponseMs', 'throughputPerSecond', 'p95Milliseconds',
           'cpuNanosecondsPerResponse', 'peakResidentSetBytes']


def ratios(subject, baseline):
    assert all(math.isfinite(baseline[key]) and baseline[key] > 0 for key in METRICS)
    assert all(math.isfinite(subject[key]) and subject[key] >= 0 for key in METRICS)
    values = {key: subject[key] / baseline[key] for key in METRICS}
    gates = {key: value >= .5 if key == 'throughputPerSecond' else value <= 2
             for key, value in values.items()}
    return values, gates


def replay(root):
    final = json.loads((root / 'final-result.json').read_text())
    assert final['passed'] and final['inputsUnchanged']
    config = json.loads((root / 'configuration.json').read_text())
    pins = json.loads((root / 'input-identities.json').read_text())
    assert all(digest(Path(path)) == sha for path, sha in pins.items()), 'Acquisition inputs drifted'
    oracle_path = Path(config['dataset']) / 'oracle.json'
    assert str(oracle_path) in pins
    oracle = json.loads(oracle_path.read_text())['cases']
    assert len(oracle) == 31
    records = json.loads((root / 'results.json').read_text())
    assert len(records) == config['rounds'] * 4
    expected_order = ['old-vj-source', 'new-vj-source', 'node-sync', 'node-workers']
    grouped = {}
    absolutes = {name: {key: [] for key in METRICS} for name in expected_order}
    for offset, record in enumerate(records):
        round_index = offset // 4
        order = expected_order if round_index % 2 == 0 else list(reversed(expected_order))
        name = order[offset % 4]
        assert record['round'] == round_index and record['variant'] == name
        assert record['passed'] and record['databaseUnchanged']
        assert len(record['processes']) == 2
        owners = {item['name']: item for item in record['processes']}
        assert set(owners) == {'client', 'server'} and owners['client']['pid'] != owners['server']['pid']
        assert all(item['passed'] and item['processGroupExited'] and not item.get('forcedCleanup', False)
                   and item['finalExitCode'] == 0 for item in record['processes'])
        lane = root / f'r{round_index:02d}-{name}'
        local = json.loads((lane / 'result.json').read_text())
        assert local == {key: value for key, value in record.items() if key not in ('round', 'variant')}
        client = json.loads((lane / 'client/result.json').read_text())
        client_config = json.loads((lane / 'client-config.json').read_text())
        assert client_config['cases'] == oracle
        assert client_config['repetitions'] == config['repetitions']
        assert client_config['concurrency'] == config['concurrency']
        assert client_config['requiredHeaders'] == REQUIRED_HEADERS
        count = 31 * config['repetitions']
        assert client['passed'] and client['total'] == client['validatedResponses'] == count
        assert len(client_config['cases']) == 31
        requests = [json.loads(line) for line in (lane / 'client/requests.jsonl').read_text().splitlines()]
        assert len(requests) == count and {r['sequence'] for r in requests} == set(range(count))
        assert all(r['validated'] and r['index'] == r['sequence'] % 31 for r in requests)
        counts = Counter(r['index'] for r in requests)
        assert [counts[index] for index in range(31)] == client['counts'] == [config['repetitions']] * 31
        assert all(r['status'] == client_config['cases'][r['index']]['status'] for r in requests)
        durations = []
        for item in requests:
            duration = int(item['completedMonotonicNanoseconds']) - int(item['startedMonotonicNanoseconds'])
            assert duration == item['latencyNanoseconds'] and duration >= 0
            durations.append(duration / 1000000)
        for index, case in enumerate(client_config['cases']):
            raw = (lane / f'client/case-{index}.bytes').read_bytes()
            assert json.loads(raw) == case['body']
            headers = json.loads((lane / f'client/case-{index}.headers.json').read_text())
            validate_headers({'headerPairs': list(zip(headers[::2], headers[1::2]))})
        before = json.loads((lane / 'resources-before.json').read_text())
        after = json.loads((lane / 'resources-after.json').read_text())
        for snapshot in [before, after]:
            assert snapshot['schema'] == 'darwin-task-info/v1' and snapshot['pid'] == owners['server']['pid']
            assert int(snapshot['timebaseNumer']) > 0 and int(snapshot['timebaseDenom']) > 0
            assert int(snapshot['snapshotEndTicks']) >= int(snapshot['snapshotBeginTicks']) >= int(snapshot['processStartTicks'])
            assert int(snapshot['peakResidentSetBytes']) >= int(snapshot['residentSetBytes']) > 0
        assert int(after['snapshotBeginTicks']) >= int(before['snapshotEndTicks'])
        durations.sort()
        elapsed = client['phaseElapsedNanoseconds'] / 1000000
        assert elapsed > 0
        request_span = max(int(r['completedMonotonicNanoseconds']) for r in requests) - min(int(r['startedMonotonicNanoseconds']) for r in requests)
        assert client['phaseElapsedNanoseconds'] >= request_span
        metrics = {'throughputPerSecond': count * 1000 / elapsed,
            'p95Milliseconds': durations[math.ceil(count * .95) - 1],
            'cpuNanosecondsPerResponse': cpu_delta(before, after) / count,
            'peakResidentSetBytes': int(after['peakResidentSetBytes'])}
        assert record['metrics']['validatedResponses'] == count
        for key, value in metrics.items():
            assert math.isclose(value, record['metrics'][key], rel_tol=1e-12, abs_tol=1e-6)
        metrics['readyAndFirstValidResponseMs'] = record['readyAndFirstValidResponseMs']
        assert metrics['readyAndFirstValidResponseMs'] > 0
        grouped[round_index, name] = metrics
        for key, value in metrics.items():
            absolutes[name][key].append(value)
    comparisons = []
    for index in range(config['rounds']):
        for control in ['old-vj-source', 'node-sync', 'node-workers']:
            values, gates = ratios(grouped[index, 'new-vj-source'], grouped[index, control])
            comparisons.append({'round': index, 'baseline': control, 'ratios': values,
                                'gates': gates if control != 'old-vj-source' else None})
    summary = {name: {key: {'median': statistics.median(values), 'minimum': min(values), 'maximum': max(values)}
                      for key, values in metrics.items()} for name, metrics in absolutes.items()}
    failures = [{'round': item['round'], 'baseline': item['baseline'], 'metric': key, 'ratio': item['ratios'][key]}
                for item in comparisons if item['gates'] is not None for key, passed in item['gates'].items() if not passed]
    result = {'replayPassed': True, 'selectedMetricFloorsPassed': not failures, 'rounds': config['rounds'],
        'validatedResponses': config['rounds'] * 4 * 31 * config['repetitions'],
        'absoluteSummary': summary, 'comparisons': comparisons, 'failures': failures,
        'scope': 'D14K selected source reads at recorded concurrency; first-valid-health startup proxy; full goal incomplete',
        'startupRawTimingIndependentlyReconstructed': False,
        'fullClientPhaseDurationIndependentlyReconstructed': False,
        'phaseDurationEvidence': 'Pinned client monotonic elapsed scalar; complete request span is bounded within it, but phase endpoints were not serialized'}
    (root / 'replay.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    result = replay(parser.parse_args().root.resolve())
    print(json.dumps({key: result[key] for key in ['replayPassed', 'selectedMetricFloorsPassed', 'validatedResponses', 'failures']}))
