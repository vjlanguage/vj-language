"""Independently validate diagnostic records and fail-closed paths."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError("Timeline qualification requires Python assertions enabled")

binary = Path(sys.argv[1]).resolve()


def extensions(worker, resumed=False, request_id=1):
    """Exact current identity, classification, and attempt extension contract."""
    result = {key: 0 for key in (
        'classificationSubmitAttemptNs', 'classificationStartNs',
        'classificationEndNs', 'classificationCpuNs', 'poolEpoch', 'poolJobId',
        'transactionEpoch', 'transactionJobId', 'leaseSlot', 'leaseGeneration',
        'classificationLeaseSlot', 'classificationLeaseGeneration',
        'statementId', 'parameterCount', 'workerErrorPhase')}
    result.update(requestOriginSchema=1, requestOwner=17, requestId=request_id, identitySchema=1, nativeErrorPhaseSchema=1, workerAttemptsSchema=1,
                  nativeAttemptCount=3 if resumed else int(worker),
                  nativeActiveWallNs=40 if resumed else 30 if worker else 0,
                  nativeActiveCpuNs=19 if resumed else 7 if worker else 0,
                  parkedNs=20 if resumed else 0)
    return result


def validate_auxiliary(records):
    retirement = [r for r in records if r['event'] == 'owner_retirement_complete']
    registry = [r for r in records if r['event'] == 'statement_registry_complete']
    assert len(retirement) == len(registry) == 1
    assert retirement[0]['admitted'] == retirement[0]['retired'] == 0
    assert retirement[0]['complete']
    assert registry[0]['statements'] == registry[0]['sqlBytes'] == 0
    assert registry[0]['complete']


with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    for mode in ('disabled', 'worker', 'resumed', 'shutdown', 'queue-rejected', 'drop',
                 'settlement-failed', 'backward', 'missing', 'directory', 'unavailable'):
        target = root / (mode + '.jsonl')
        env = dict(os.environ)
        env.pop('VJ_CPP_DATABASE_TASK_TIMELINE_FILE', None)
        env.pop('VJ_CPP_DATABASE_TASK_TIMELINE_MODE', None)
        if mode != 'disabled':
            env['VJ_CPP_DATABASE_TASK_TIMELINE_FILE'] = str(
                root if mode == 'directory' else root / 'absent' / 'out' if mode == 'unavailable' else target)
        result = subprocess.run([str(binary), mode], env=env, capture_output=True, text=True, timeout=10)
        if mode in ('backward', 'missing', 'directory', 'unavailable'):
            assert result.returncode != 0 and 'timeline invalid:' in result.stderr, (mode, result)
        else:
            assert result.returncode == 0, (mode, result.stderr)
            if mode == 'disabled':
                assert not target.exists()
            else:
                records = [json.loads(line) for line in target.read_text().splitlines()]
                opening, closing = records[0], records[-1]
                jobs = [r for r in records if r['event'] == 'job']
                assert opening['event'] == 'service_open' and closing['event'] == 'service_complete'
                assert all(r['schema'] == 5 and r['epoch'] == opening['epoch'] for r in records)
                assert {r['event'] for r in records} == {
                    'service_open', 'owner_retirement_complete', 'statement_registry_complete',
                    'job', 'service_complete'}
                validate_auxiliary(records)
                assert closing['admitted'] == closing['retired'] == (2 if mode == 'drop' else 1)
                assert closing['recorded'] == len(jobs) == 1
                assert closing['dropped'] == (1 if mode == 'drop' else 0)
                assert closing['complete'] == (mode not in ('drop', 'settlement-failed'))
                job = jobs[0]
                for key, value in extensions(mode not in ('shutdown', 'queue-rejected'), mode == 'resumed').items():
                    assert job[key] == value, (mode, key, job[key], value)
                assert job['id'] == 1 and job['operation'] == 42
                if mode == 'shutdown':
                    assert job['phaseMask'] == 33 and job['outcome'] == 4
                    assert not job['queueAccepted'] and not job['published']
                elif mode == 'queue-rejected':
                    assert job['phaseMask'] == 35 and job['outcome'] == 6
                    assert not job['queueAccepted'] and not job['workerStartNs']
                else:
                    times = [job[k] for k in ('admittedNs', 'submitAttemptNs', 'workerStartNs',
                                             'workerEndNs', 'resultTakenNs', 'settlementEndNs')]
                    deltas = [b - a for a, b in zip(times, times[1:])]
                    assert deltas == ([40, 10, 30, 10, 20] if mode == 'resumed' else [10, 10, 30, 30, 30])
                    assert sum(deltas) == times[-1] - times[0] == 110
                    assert job['phaseMask'] == 63 and job['workerCpuNs'] == 7 and job['queueAccepted']
        print(mode + ': passed')


with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    for mode in ('worker', 'resumed', 'shutdown', 'queue-rejected', 'settlement-failed',
                 'window-large', 'window-overflow', 'invalid-mode', 'disabled'):
        target = root / (mode + '.jsonl')
        env = dict(os.environ)
        env.pop('VJ_CPP_DATABASE_TASK_TIMELINE_FILE', None)
        env['VJ_CPP_DATABASE_TASK_TIMELINE_MODE'] = 'invalid' if mode == 'invalid-mode' else 'windows'
        if mode != 'disabled':
            env['VJ_CPP_DATABASE_TASK_TIMELINE_FILE'] = str(target)
        result = subprocess.run([str(binary), mode], env=env, capture_output=True, text=True, timeout=10)
        if mode == 'invalid-mode':
            assert result.returncode != 0 and 'invalid observation mode' in result.stderr
            continue
        assert result.returncode == 0, (mode, result.stderr)
        if mode == 'disabled':
            assert not target.exists()
            continue
        records = [json.loads(line) for line in target.read_text().splitlines()]
        opening, closing = records[0], records[-1]
        windows = [r for r in records if r['event'] == 'window']
        assert all(r['schema'] == 6 and r['epoch'] == opening['epoch'] for r in records)
        assert {r['event'] for r in records} == {
            'service_open', 'owner_retirement_complete', 'statement_registry_complete',
            'service_complete', *(['window'] if windows else [])}
        validate_auxiliary(records)
        assert opening['event'] == 'service_open' and closing['event'] == 'service_complete'
        assert opening['bucketBy'] == 'settlementEndNs' and not opening['fullJobLedger']
        assert opening['workerCpuScope'] == 'finalNativeAttempt'
        assert opening['windowWidthNs'] == 1_000_000_000 and opening['windowCount'] == 4096
        expected = 300_000 if mode == 'window-large' else 1
        assert closing['jobs'] == closing['admitted'] == closing['retired'] == expected
        outcome = 4 if mode == 'shutdown' else 6 if mode == 'queue-rejected' else 1
        distribution = [0] * 10
        distribution[outcome - 1] = expected
        worker = mode not in ('shutdown', 'queue-rejected')
        assert closing['outcomes'] == distribution
        assert closing['workerJobs'] == (expected if worker else 0)
        assert closing['published'] == (expected if worker else 0)
        assert closing['settlementFailures'] == int(mode == 'settlement-failed')
        assert closing['workerErrors'] == 0
        assert closing['allJobsCounted'] and not closing['fullJobLedger']
        overflow = mode == 'window-overflow'
        assert closing['overflowJobs'] == int(overflow)
        assert closing['allWindowsRetained'] == (not overflow)
        assert closing['complete'] == (not overflow and mode != 'settlement-failed')
        assert sum(w['jobs'] for w in windows) == expected - int(overflow)
        assert len({w['index'] for w in windows}) == len(windows)
        for window in windows:
            assert window['event'] == 'window' and 0 <= window['index'] < 4096
            distribution = [0] * 10
            distribution[outcome - 1] = window['jobs']
            assert window['outcomes'] == distribution
            assert window['published'] == (window['jobs'] if worker else 0)
            assert window['settlementFailures'] == int(mode == 'settlement-failed')
            assert window['workerErrors'] == 0
            worker = mode not in ('shutdown', 'queue-rejected')
            assert window['workerJobs'] == (window['jobs'] if worker else 0)
            assert len(window['statistics']) == 7
            for phase, stats in enumerate(window['statistics']):
                samples = window['jobs'] if phase == 0 or worker else 0
                assert stats['samples'] == samples
                if not samples:
                    assert stats == {'samples': 0, 'sumNs': 0, 'minimumNs': 0,
                                     'maximumNs': 0, 'slowSamples': 0, 'maximumJob': None}
                    continue
                value = ((110, 40, 10, 30, 10, 20, 7) if mode == 'resumed' else
                         (110, 10, 10, 30, 30, 30, 7))[phase]
                assert stats['sumNs'] == value * samples
                assert stats['minimumNs'] == stats['maximumNs'] == value
                assert stats['slowSamples'] == 0
                row = stats['maximumJob']
                start = row['admittedNs']
                exemplar_id = window['statistics'][0]['maximumJob']['id']
                assert 1 <= exemplar_id <= expected and row['id'] == exemplar_id
                assert row == {
                    'id': exemplar_id, 'operation': 42, 'admittedNs': start,
                    'submitAttemptNs': start + (40 if mode == 'resumed' else 10) if worker or mode == 'queue-rejected' else 0,
                    'workerStartNs': start + (50 if mode == 'resumed' else 20) if worker else 0,
                    'workerEndNs': start + (80 if mode == 'resumed' else 50) if worker else 0,
                    'workerCpuNs': 7 if worker else 0,
                    'resultTakenNs': start + (90 if mode == 'resumed' else 80) if worker else 0,
                    'settlementEndNs': start + 110, 'workerError': 0,
                    'outcome': outcome, 'queueAccepted': worker, 'published': worker,
                    'settlementOk': mode != 'settlement-failed',
                    **extensions(worker, mode == 'resumed', request_id=exemplar_id),
                }
                endpoints = [row[k] for k in ('admittedNs', 'submitAttemptNs',
                             'workerStartNs', 'workerEndNs', 'resultTakenNs', 'settlementEndNs')]
                durations = [endpoints[-1] - endpoints[0]]
                durations.extend(b - a for a, b in zip(endpoints, endpoints[1:]))
                durations.append(row['workerCpuNs'])
                assert durations[phase] == stats['maximumNs']
                assert (row['settlementEndNs'] - opening['clockNs']) // opening['windowWidthNs'] == window['index']
        if not overflow:
            for key in ('jobs', 'workerJobs', 'published', 'settlementFailures', 'workerErrors'):
                assert sum(w[key] for w in windows) == closing[key]
        assert target.stat().st_size < 20_000_000
        print('windows/' + mode + ': passed')
