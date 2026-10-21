#!/usr/bin/env python3
"""Seal startup attribution evidence after authenticating its input archive."""
from __future__ import annotations
import argparse, hashlib, json, time
from pathlib import Path

def digest(path: Path) -> str:
    h=hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024*1024), b''): h.update(block)
    return h.hexdigest()

def main() -> int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cohort',type=Path)
    args=parser.parse_args()
    repo=Path(__file__).resolve().parents[2]
    cohort=args.cohort.resolve()
    if cohort.parent != repo/'docs/plan/evidence' or not cohort.name.startswith('telemetry-sustained-'):
        raise ValueError('not a repository-owned telemetry cohort')
    if (cohort/'closeout.json').exists(): raise ValueError('closeout already exists')
    result=json.loads((cohort/'result.json').read_text())
    acq=json.loads((cohort/'acquisition.json').read_text())
    if result.get('schema') not in {'vj.startup-cost-attribution.v1', 'vj.startup-metrics.v1', 'vj.startup-metrics.v2', 'vj.portable-template-package.v1', 'vj.portable-dependency-callable.v1', 'vj.combined-provider-invalidation.v1', 'vj.host-effects.v1', 'vj.host-effects-failure.v1', 'vjblog-host-effects/v2', 'vj.http-computation-cancellation.v2', 'vj.reexport-definition-binding.v1', 'vj.shared-environment-file.v1', 'vj.manifest-provider-diamond.v1'}:
        raise ValueError('unexpected result schema')
    if result.get('nodeComparisons') != 'not run' or (result.get('performanceAcceptance', result.get('performance')) != 'unknown'):
        raise ValueError('startup attribution must remain VJ-only diagnostic evidence')
    if digest(cohort/'result.json') != acq.get('resultSha256'): raise ValueError('result changed after acquisition')
    for name, expected in acq.get('rawReports', {}).items():
        path = cohort / name
        if not path.is_file() or digest(path) != expected:
            raise ValueError(f'raw report changed after acquisition: {name}')
    for name, expected in acq.get('caseEvidence', {}).items():
        path = cohort / name / 'acceptance.json'
        if not path.is_file() or digest(path) != expected:
            raise ValueError(f'case evidence changed after acquisition: {name}')
    archive_root=Path('/Users/linkworld01/.local/share/vj/evidence-archive')
    for name, expected in acq.get('inputArchives',{}).items():
        path=archive_root/name
        if not path.is_file() or digest(path) != expected: raise ValueError(f'input archive changed: {name}')
    entries=[]
    for path in sorted(cohort.rglob('*')):
        if path.is_file(): entries.append({'path':str(path.relative_to(cohort)),'bytes':path.stat().st_size,'sha256':digest(path)})
    closeout={'schema':'vj-startup-attribution-closeout/v1','closedAtUnixNs':time.time_ns(),'status':'acquisition sealed; cryptographic integrity verified','verifiedReplay':False,'verifiedSeal':True,'replayStatus':'not claimed; VJ-only diagnostic attribution','retainedEvidenceBytes':sum(e['bytes'] for e in entries),'entries':entries,'sharedCachesDeleted':False}
    (cohort/'closeout.json').write_text(json.dumps(closeout,indent=2)+'\n')
    print(json.dumps({k:v for k,v in closeout.items() if k!='entries'},indent=2))
    return 0
if __name__=='__main__': raise SystemExit(main())
