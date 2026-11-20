#!/usr/bin/env python3
"""Replay isolated native ARM64 Express response and paired measurements."""
import argparse
import gzip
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
    parser.add_argument('--current-gate', type=Path)
    args = parser.parse_args()
    base = ROOT / 'docs/plan/evidence/ga-modules/optimization-p2'
    stage = base / 'p2-shape-source-node-arm64-20261118-isolated'
    plan_path = stage / 'acquisition-plan.json'
    plan = json.loads(plan_path.read_text())
    report_path = stage / 'report.json'
    report = json.loads(report_path.read_text())
    gate_path = base / 'p2-atomic-full-correctness-v6-arm64-20261118-local/payload/gate.json'
    gate = json.loads(gate_path.read_text())
    current_gate_path = args.current_gate.resolve(strict=True) if args.current_gate else gate_path
    current_gate = json.loads(current_gate_path.read_text())
    manifest = json.loads(Path(gate['evidenceManifest']).read_text())
    sources = json.loads(Path(manifest['sourceInventory']['path']).read_text())
    binary = ROOT / 'zig-out/targets/vj-release-p2-lazy-callsite-service/targets/aarch64-macos.27.2.1...27.2.1-none/ReleaseFast-llvm-static-none-macos-compiler-9ed78112344009d0/bin/vj'
    verify_receipt(current_gate_path.parent.parent / 'receipt/receipt.json', binary)
    assert digest(gate_path) == plan['gateSha256'] and digest(binary) == plan['producerSha256']
    assert digest(Path(plan['nodePath'])) == plan['nodeSha256'] and digest(Path(plan['collector'])) == plan['collectorSha256']
    assert program_inputs(binary) == product_source_inventory(sources)
    assert current_gate['status'] == 'passed-full-replacement-correctness' and current_gate['fullReplacementGate'] is True
    assert current_gate['producerSha256'] == gate['producerSha256'] == plan['producerSha256']
    assert current_gate['targetTriple'] == gate['targetTriple'] == plan['target']
    assert current_gate['verifierInputs'] == verifier_input_identities(ROOT / 'scripts/checks/product/check_vj_full_replacement_correctness_gate.py')
    assert report['schema'] == 'vj-node-http-benchmark/v3' and report['benchmarkWorkload'] == 'shape'
    rows = {}
    for row in report['results']:
        key = (row['lane'], row['concurrency'], row['round'])
        assert key not in rows and row['requests'] == 400 and row['equivalenceValidated'] is True
        assert row['requiredHeadersValidated'] == 400 and row['validatedResponseHeaders'] == 400
        assert row['validatedResponseBodies'] == 400
        assert row['shutdownForced'] is False and row['childExitCode'] == 0
        path = Path(row['responseEvidence']['path'])
        assert path.is_relative_to(stage) and digest(path) == row['responseEvidence']['sha256']
        data = json.loads(gzip.decompress(path.read_bytes()))
        assert len(data['samples']) == 400 and {x['index'] for x in data['samples']} == set(range(400))
        for sample in data['samples']:
            index = sample['index'] % 3
            assert sample['path'] == ['/health', '/api/items/42', '/api/echo'][index]
            assert sample['method'] == ('POST' if index == 2 else 'GET') and sample['statusCode'] == 200
            assert sample['body'] == ['{"status":"ok"}', '{"id":"42","status":"ok"}', '{"echo":"vj","status":"ok"}'][index]
            assert sample['contentType'].lower().split(';', 1)[0] == 'application/json'
        rows[key] = row
    assert set(rows) == {(lane, concurrency, n) for lane in ('node-equivalent', 'source')
                         for concurrency in (1, 16) for n in range(1, 11)}
    results = {}
    for concurrency in (1, 16):
        results[str(concurrency)] = {}
        metrics = [('p95_ms', lambda x: x['latencyMs']['p95']), ('p99_ms', lambda x: x['latencyMs']['p99']),
                   ('throughput_per_second', lambda x: x['throughputRequestsPerSecond']),
                   ('startup_ms', lambda x: x['timeToFirstValidResponseMs']),
                   ('cpu_ms_per_request', lambda x: x['cpuMsPerValidatedRequest'])]
        for name, getter in metrics:
            node = [getter(rows['node-equivalent', concurrency, n]) for n in range(1, 11)]
            vj = [getter(rows['source', concurrency, n]) for n in range(1, 11)]
            assert all(isinstance(x, (int, float)) and math.isfinite(x) and x > 0 for x in node + vj)
            results[str(concurrency)][name] = {'node': summarize(node), 'vj': summarize(vj),
                                               'vj_over_node': summarize([a / b for a, b in zip(vj, node)])}
            if name == 'cpu_ms_per_request':
                adjusted = paired_cpu(vj, node, clock_ticks=100, requests=400)
                results[str(concurrency)][name]['vj_over_node']['quantizationAdjustedCi95'] = adjusted.get('decisionConfidence95IncludingQuantization')
                results[str(concurrency)][name]['vj_over_node']['quantizationNote'] = 'Two 10 ms endpoint ticks per CPU delta; no acceptance decision.'
    analysis = {'status': 'passed-diagnostic-replay', 'scope': 'ARM64 source versus Node Express shape; no release threshold or P2 closure',
                'reportSha256': digest(report_path), 'correctnessGateSha256': digest(gate_path),
                'currentGateSha256': digest(current_gate_path), 'results': results}
    (stage / 'analysis.json').write_text(json.dumps(analysis, indent=2) + '\n')
    plan.update(status='verified-diagnostic', analysis='analysis.json', reportSha256=analysis['reportSha256'])
    plan_path.write_text(json.dumps(plan, indent=2) + '\n')
    print('independent response replay and paired statistics passed')
    for concurrency, metrics in results.items():
        print('concurrency', concurrency, 'p95 VJ/Node median', round(metrics['p95_ms']['vj_over_node']['median'], 3),
              'throughput VJ/Node median', round(metrics['throughput_per_second']['vj_over_node']['median'], 3))


if __name__ == '__main__':
    main()
