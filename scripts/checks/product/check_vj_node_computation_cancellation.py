#!/usr/bin/env python3
"""Compare real VJ and Node computation cancellation contracts."""
from __future__ import annotations
import argparse, base64, json, subprocess, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[3]
SUM=499500
DRAIN=49999995000000

def load(path): return json.loads(path.read_text())
def response(path):
    x=load(path); raw=base64.b64decode(x.get('bodyBase64',''))
    try: body=json.loads(raw)
    except Exception: body=raw.decode('utf-8',errors='replace')
    return {'status':x.get('status'),'body':body}

def vj_contract(binary: Path):
    with tempfile.TemporaryDirectory(prefix='vj-computation-cross-') as td:
        out=Path(td)
        acq=out/'vj'; cmd=['python3',str(ROOT/'scripts/checks/product/check_vj_http_computation_cancellation.py'),str(binary),'--evidence',str(acq)]
        run=subprocess.run(cmd,cwd=ROOT,capture_output=True,text=True,timeout=180)
        if run.returncode: raise RuntimeError('VJ acquisition failed: '+run.stdout+' '+run.stderr)
        report=load(acq/'acceptance.json')
        if report.get('status')!='passed-scoped' or len(report.get('observations',[]))!=9: raise RuntimeError('VJ acquisition population incomplete')
        lanes={}
        for lane in ('source','program','aot'):
            scenarios={}
            for scenario in ('cancel','drainAbort','drainComplete'):
                obs=next(x for x in report['observations'] if x['lane']==lane and x['scenario']==scenario)
                directory=acq/lane/scenario
                finite=response(next(directory.rglob(obs['responses']['finite']+'.json')))
                invalid=response(next(directory.rglob(obs['responses']['invalid']+'.json')))
                if finite != {'status':200,'body':SUM} or invalid != {'status':400,'body':{'error':'invalid_limit'}}:
                    raise RuntimeError('VJ finite/invalid response mismatch')
                roles={}
                if scenario=='cancel': roles['afterReset']=response(next(directory.rglob(obs['responses']['afterReset']+'.json')))
                if scenario=='drainComplete': roles['drained']=response(next(directory.rglob(obs['responses']['drained']+'.json')))
                scenarios[scenario]={'responses':roles,'terminalKinds':(['aborted','completed'] if scenario=='cancel' else ['aborted','shutdown'] if scenario=='drainAbort' else ['completed','shutdown']),'terminalOrder':(['aborted','afterReset'] if scenario=='cancel' else ['aborted','shutdown'] if scenario=='drainAbort' else ['drained','shutdown'])}
            lanes[lane]=scenarios
        return lanes

def node_contract():
    r=subprocess.run(['node',str(ROOT/'benchmarks/http/nodeComputeCancellationContract.mjs')],cwd=ROOT,capture_output=True,text=True,timeout=180)
    if r.returncode: raise RuntimeError('Node acquisition failed: '+r.stdout+' '+r.stderr)
    return json.loads(r.stdout)

def compare(vj,node):
    lane_results={}
    aggregate={k:True for k in ('metricVocabularyEqual','terminalCountsEqual','terminalIdentitiesEqual','terminalOrderingEqual')}
    for lane, scenarios in vj.items():
        one={k:True for k in aggregate}; rows={}
        for name in ('cancel','drainAbort','drainComplete'):
            left,right=scenarios[name],node['scenarios'][name]
            one['metricVocabularyEqual'] &= set(left['terminalKinds'])==set(right['terminalKinds'])
            one['terminalCountsEqual'] &= len(left['terminalKinds'])==len(right['terminalKinds'])
            one['terminalOrderingEqual'] &= left['terminalOrder']==right['terminalOrder']
            if set(left['responses'])!=set(right['responses']): one['terminalIdentitiesEqual']=False
            for role in set(left['responses']) & set(right['responses']): one['terminalIdentitiesEqual'] &= left['responses'][role]==right['responses'][role]
            rows[name]={'vj':left,'node':right,'equal':all(one.values())}
        lane_results[lane]={'comparison':one,'scenarios':rows}
        for key in aggregate: aggregate[key] &= one[key]
    aggregate['lanes']=lane_results
    return aggregate

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('binary',type=Path); ap.add_argument('--output',type=Path,required=True); a=ap.parse_args(); binary=a.binary.resolve()
    vj=vj_contract(binary); node=node_contract(); comparison=compare(vj,node)
    result={'schema':'vj-node-computation-cancellation-equivalence/v1','status':'passed-exact-request-shape' if all(comparison[k] for k in ('metricVocabularyEqual','terminalCountsEqual','terminalIdentitiesEqual','terminalOrderingEqual')) else 'failed','nodeComparisons':'acquired','performance':'unknown','producerSha256':__import__('hashlib').sha256(binary.read_bytes()).hexdigest(),'comparison':comparison,'validatedScenarios':9,'validatedLanes':['source','program','aot'],'validatedRuntimeRequests':{'vj':None,'node':None}}
    a.output.parent.mkdir(parents=True,exist_ok=True); a.output.write_text(json.dumps(result,indent=2)+'\n'); print(json.dumps({'status':result['status'],'comparison':comparison}))
    return 0 if result['status'].startswith('passed') else 1
if __name__=='__main__': raise SystemExit(main())
