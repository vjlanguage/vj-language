#!/usr/bin/env python3
"""Replay one isolated native ARM64 Blog/Node measurement module."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
from correctness_evidence import verifier_input_identities
from check_vj_service_correctness import program_inputs, product_source_inventory
from acquire_correctness_receipt import verify_receipt
from paired_statistics import paired_cpu, summarize


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    if not __debug__:
        raise RuntimeError('response replay requires assertions enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stage', type=Path, required=True)
    parser.add_argument('--lane', choices=('source', 'program', 'aot'), required=True)
    parser.add_argument('--current-gate', type=Path)
    args = parser.parse_args()
    stage = args.stage.resolve(strict=True)
    base = ROOT / 'docs/plan/evidence/ga-modules/optimization-p2'
    assert stage.is_relative_to(base.resolve())
    plan_path = stage / 'acquisition-plan.json'
    plan = json.loads(plan_path.read_text())
    assert plan['status'] in {'replayed', 'verified-diagnostic'} and plan['replayExitCode'] == 0
    report_path = stage / 'report.json'
    report = json.loads(report_path.read_text())
    env = json.loads((stage / 'environment.json').read_text())
    gate_path = base / 'p2-atomic-full-correctness-v6-arm64-20261118-local/payload/gate.json'
    gate = json.loads(gate_path.read_text())
    current_gate_path = args.current_gate.resolve(strict=True) if args.current_gate else gate_path
    current_gate = json.loads(current_gate_path.read_text())
    manifest = json.loads(Path(gate['evidenceManifest']).read_text())
    sources = json.loads(Path(manifest['sourceInventory']['path']).read_text())
    binary = Path(env['VJ_BINARY'])
    verify_receipt(current_gate_path.parent.parent / 'receipt/receipt.json', binary)
    collector = ROOT / 'scripts/benchmarks/run_vjblog_api_promotion_lanes_vj_only_current.mjs'
    assert digest(binary) == plan['producerSha256'] and digest(gate_path) == plan['gateSha256']
    if digest(collector) != plan['collectorSha256']:
        collector = base / 'p2-historical-app-artifact-arm64-20261118-local/tools' / plan['collectorSha256']
    assert collector.is_file() and digest(collector) == plan['collectorSha256']
    assert digest(Path(env['BENCHMARK_PROCESS_METRICS_OBSERVER'])) == plan['observerSha256']
    assert digest(Path(env['BENCHMARK_FIXTURE_MANIFEST'])) == plan['fixtureSha256']
    workspace = Path(env['BENCHMARK_SOURCE_ROOT'])
    workspace_manifest = workspace.parent / 'workspace-manifest.json'
    assert digest(workspace_manifest) == plan['workspaceManifestSha256']
    for item in json.loads(workspace_manifest.read_text())['files']:
        assert digest(workspace / item['path']) == item['sha256'] == digest(ROOT / item['path'])
    assert program_inputs(binary) == product_source_inventory(sources)
    assert current_gate['status'] == 'passed-full-replacement-correctness' and current_gate['fullReplacementGate'] is True
    assert current_gate['producerSha256'] == gate['producerSha256'] == plan['producerSha256']
    assert current_gate['targetTriple'] == gate['targetTriple'] == plan['target']
    assert current_gate['verifierInputs'] == verifier_input_identities(ROOT / 'scripts/checks/product/check_vj_full_replacement_correctness_gate.py')
    config = report['configuration']
    assert config['profile'] == 'public-read' and config['rounds'] == 10 and config['requests'] == 8192
    assert config['concurrencies'] == [16] and config['lanes'] == [args.lane, 'node-equivalent']
    if args.lane != 'source':
        identity = report['artifactIdentities'][args.lane]
        artifact = Path(identity['path'])
        assert artifact.is_relative_to(stage) and digest(artifact) == identity['sha256']
        header = artifact.read_bytes()[:12]
        assert header[:4] == b'VJCP' and int.from_bytes(header[4:8], 'little') == 23
        assert bool(int.from_bytes(header[8:12], 'little') & 1) == (args.lane == 'aot')
    rows, seeds, external = {}, set(), []
    for row in report['results']:
        key = (row['lane'], row['round'])
        assert key not in rows and row['validatedResponseBodies'] == 8192 and row['validatedResponseHeaders'] == 8192
        assert row['equivalenceValidated'] and not row['shutdown']['forced'] and row['shutdown']['exitCode'] == 0
        if row['lane'] == 'node-equivalent':
            assert digest(Path(row['nodeExecution']['before']['executable'])) == plan['nodeSha256']
        evidence = row['responseEvidence']
        path = Path(evidence['path'])
        assert path.is_relative_to(stage) and digest(path) == evidence['sha256']
        assert row['fixture']['databaseArchive']['readbackVerified']
        seeds.add(row['fixture']['sourceSeedSha256'])
        rows[key] = row
        telemetry = row['metrics']['hostTelemetry']['processCpuDelta']
        required = set(telemetry['requiredPids'])
        external.extend({'lane': row['lane'], 'round': row['round'], 'command': item['command'],
                         'cpuSeconds': item['cpuTimeDeltaSeconds']} for item in telemetry['topCpuTimeDeltas']
                        if item['pid'] not in required and item['cpuTimeDeltaSeconds'] > 0)
    assert len(seeds) == 1 and set(rows) == {(lane, n) for lane in (args.lane, 'node-equivalent') for n in range(1, 11)}
    metrics = {'p95_ms': lambda x: x['metrics']['latencyMs']['p95'], 'p99_ms': lambda x: x['metrics']['latencyMs']['p99'],
               'throughput_per_second': lambda x: x['metrics']['throughputRequestsPerSecond'],
               'cpu_ms_per_request': lambda x: x['metrics']['cpuMsPerValidatedResponse'],
               'peak_rss_bytes': lambda x: x['metrics']['peakRssBytesThroughLoad'],
               'startup_ms': lambda x: x['metrics']['timeToFirstValidResponseMs']}
    results = {}
    for name, getter in metrics.items():
        node = [getter(rows['node-equivalent', n]) for n in range(1, 11)]
        vj = [getter(rows[args.lane, n]) for n in range(1, 11)]
        assert all(isinstance(value, (float, int)) and math.isfinite(value) and value > 0 for value in node + vj)
        results[name] = {'node': summarize(node), 'vj': summarize(vj),
                         'vj_over_node': summarize([a / b for a, b in zip(vj, node)])}
        if name == 'cpu_ms_per_request':
            adjusted = paired_cpu(vj, node, clock_ticks=100, requests=8192)
            results[name]['vj_over_node']['quantizationAdjustedCi95'] = adjusted.get('decisionConfidence95IncludingQuantization')
            results[name]['vj_over_node']['quantizationNote'] = 'Two 10 ms endpoint ticks per CPU delta; no acceptance decision.'
    result = {'status': 'passed-diagnostic-replay', 'scope': f'Native ARM64 Blog public-read {args.lane} versus Node; no release threshold or P2 closure.',
              'reportSha256': digest(report_path), 'correctnessGateSha256': digest(gate_path),
              'currentGateSha256': digest(current_gate_path), 'results': results,
              'largestExternalCpuDeltas': sorted(external, key=lambda x: x['cpuSeconds'], reverse=True)[:10], 'scoreIncrement': 0}
    (stage / 'analysis.json').write_text(json.dumps(result, indent=2) + '\n')
    plan.update(status='verified-diagnostic', analysis='analysis.json', reportSha256=result['reportSha256'])
    plan_path.write_text(json.dumps(plan, indent=2) + '\n')
    print('Blog ' + args.lane + '/Node paired response replay verified')
    for name in ('p95_ms', 'p99_ms', 'throughput_per_second', 'cpu_ms_per_request', 'peak_rss_bytes'):
        value = results[name]['vj_over_node']
        print(name, round(value['median'], 3), [round(x, 3) for x in value['medianConfidence95']])


if __name__ == '__main__':
    main()
