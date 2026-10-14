"""Summarize running CPU samples inside the validated request phase."""
import argparse
from collections import Counter
from datetime import datetime
import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET


def summarize(root):
    receipt = json.loads((root / 'result.json').read_text())
    assert receipt['passed']
    pid = receipt['serverPid']
    config = json.loads((root / 'client-config.json').read_text())
    client = json.loads((root / 'client/result.json').read_text())
    assert client['passed'] and client['validatedResponses'] == client['total']
    requests = [json.loads(line) for line in (root / 'client/requests.jsonl').read_text().splitlines()]
    assert len(requests) == client['total']
    assert {item['sequence'] for item in requests} == set(range(client['total']))
    assert all(item['validated'] for item in requests)
    assert all(item['index'] == item['sequence'] % len(config['cases']) for item in requests)
    assert all(item['startedEpochMs'] <= item['completedEpochMs'] for item in requests)
    counts = Counter(item['index'] for item in requests)
    assert [counts[index] for index in range(len(config['cases']))] == client['counts']
    assert client['counts'] == [config['repetitions']] * len(config['cases'])
    phase_start = min(item['startedEpochMs'] for item in requests)
    phase_end = max(item['completedEpochMs'] for item in requests)
    toc = ET.parse(root / 'trace-toc.xml').getroot()
    assert int(toc.find('.//run/info/target/process').get('pid')) == pid, 'Wrong trace target'
    start_date = toc.find('.//run/info/start-date')
    if start_date is None:
        start_date = toc.find('.//start-date')
    assert start_date is not None
    origin_ms = datetime.fromisoformat(start_date.text).timestamp() * 1000
    duration = float(toc.find('.//duration').text) * 1000
    trace_end = origin_ms + duration
    assert origin_ms <= phase_start and trace_end >= phase_end, 'Trace does not cover complete work'
    xml = ET.parse(root / 'time-profile.xml').getroot()
    ids = {element.get('id'): element for element in xml.iter() if element.get('id')}

    def resolve(element):
        visited = set()
        while element is not None and element.get('ref'):
            reference = element.get('ref')
            assert reference not in visited
            visited.add(reference)
            element = ids[reference]
        return element

    leaf, inclusive, threads, states = Counter(), Counter(), Counter(), Counter()
    total = 0
    samples = 0
    outside = 0
    unknown_leaf = 0
    unknown_stack = 0
    def unknown(name):
        return 'unknown' in name.lower() or 'unnamed' in name.lower() or \
            name == '[missing callstack sentinel]' or re.fullmatch(r'0x[0-9a-fA-F]+', name) is not None
    for row in xml.findall('.//row'):
        timestamp = origin_ms + int(resolve(row.find('sample-time')).text) / 1000000
        weight = int(resolve(row.find('weight')).text)
        state = resolve(row.find('thread-state')).text
        if timestamp < phase_start or timestamp > phase_end:
            outside += weight
            continue
        states[state] += weight
        if state != 'Running':
            continue
        process = resolve(row.find('process'))
        assert process is not None and process.get('fmt', '').endswith(f'({pid})'), 'Wrong sample process'
        samples += 1
        total += weight
        thread = resolve(row.find('thread'))
        threads[thread.get('fmt', 'unknown')] += weight
        trace = resolve(row.find('tagged-backtrace'))
        names = [resolve(frame).get('name', '[unknown symbol]')
                 for frame in trace if frame.tag == 'frame'] if trace is not None else []
        if not names:
            names = ['[missing callstack sentinel]']
        if unknown(names[0]):
            unknown_leaf += weight
        if any(unknown(name) for name in names):
            unknown_stack += weight
        leaf[names[0]] += weight
        for name in set(names):
            inclusive[name] += weight
    assert total > 0 and sum(leaf.values()) == total

    def ranking(counter, limit):
        return [{'function': name, 'nanoseconds': weight, 'fraction': weight / total}
                for name, weight in counter.most_common(limit)]

    result = {'schema': 'vj-d14k-cpu-attribution/v1', 'scoredPerformanceEvidence': False,
        'traceStartEpochMs': origin_ms, 'traceEndEpochMs': trace_end,
        'requestPhaseStartEpochMs': phase_start, 'requestPhaseEndEpochMs': phase_end,
        'requestTimestampResolutionMs': 1, 'validatedResponses': len(requests),
        'requestCounts': client['counts'], 'samples': samples,
        'sampledRunningCpuNanoseconds': total, 'excludedOutsidePhaseWeightNanoseconds': outside,
        'sampledCpuNanosecondsPerValidatedResponse': total / len(requests),
        'unknownLeafNanoseconds': unknown_leaf, 'unknownBacktraceNanoseconds': unknown_stack,
        'unknownLeafFraction': unknown_leaf / total, 'unknownBacktraceFraction': unknown_stack / total,
        'states': dict(states), 'threads': dict(threads),
        'topExclusive': ranking(leaf, 60), 'topInclusive': ranking(inclusive, 120),
        'note': 'Statistical running-CPU attribution with 1ms request boundaries, not exact CPU timers. '
                'Inclusive frames overlap. Missing or unsymbolized frames remain unknown. '
                'Profiler timing is not scored performance.'}
    (root / 'cpu-summary.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    result = summarize(parser.parse_args().root.resolve())
    print(json.dumps({key: result[key] for key in ['samples', 'validatedResponses',
        'sampledRunningCpuNanoseconds', 'sampledCpuNanosecondsPerValidatedResponse']}))
