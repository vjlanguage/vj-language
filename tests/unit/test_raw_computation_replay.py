"""Raw computation equivalence must reject summaries and unrelated evidence."""
from __future__ import annotations

import base64
import copy
import json
import hashlib
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
import check_vj_node_computation_cancellation as replay


class Payload:
    root = Path('/synthetic-unit-fixture')

    def __init__(self):
        self.values = {}

    def read(self, name):
        return json.loads(self.bytes(name))

    def bytes(self, name):
        return self.values[name]

    def put(self, name, value):
        self.values[name] = json.dumps(value).encode()


class RawReplayTests(unittest.TestCase):
    def setUp(self):
        self.payload = Payload()
        self.prefix = 'source/cancel/node/'
        self.pid = 200
        self.record = {'lane':'source', 'scenario':'cancel', 'limit':1000000000,
                       'actionStartedUnixUs':100, 'responses':{
                           'ready':'readiness-0000', 'finite':'request-0000', 'invalid':'request-0001',
                           'independent':'request-0003', 'afterReset':'request-0004'},
                       'admitted':{'metric':'cpp.http.request.admitted','value':14,
                                   'trace_pid':self.pid,'observed_unix_us':50},
                       'aborted':{'metric':'cpp.http.request.aborted','value':14,
                                  'trace_pid':self.pid,'observed_unix_us':120}}
        self.rows = []
        for index,identity in enumerate((11,12,13)):
            self.event('admitted',identity,10+index*15);self.event('completed',identity,20+index*15)
        self.rows.append(self.record['admitted'])
        self.event('admitted',15,60);self.event('completed',15,70)
        self.event('abort-observed',14,110);self.rows.append(self.record['aborted'])
        self.event('admitted',16,130);self.event('completed',16,140)
        for role,label in self.record['responses'].items():
            finite,invalid=role=='finite',role=='invalid'
            body={'error':'invalid_limit'} if invalid else 499500 if finite else {'status':'ok'}
            raw=json.dumps(body).encode();request=b'-1' if invalid else b'1000' if finite else b''
            self.payload.put(self.prefix+label+'.json',{
                'method':'POST' if finite or invalid else 'GET',
                'path':'/work' if finite or invalid else '/health',
                'status':400 if invalid else 200,
                'headers':[['content-type','application/json; charset=utf-8'],['content-length',str(len(raw))]],
                'bodyBase64':base64.b64encode(raw).decode(),'inputBase64':base64.b64encode(request).decode()})
        self.payload.put(self.prefix+'observation.json',self.record)
        self.payload.put(self.prefix+'command.json',{'pid':self.pid,'command':['/node','/application.mjs']})
        self.payload.put(self.prefix+'exit.json',{'exit':0,'expectedExit':0,'forced':False,
             'childReaped':True,'processGroupExited':True,'interrupted':None,'retirementError':None})
        self.payload.values[self.prefix+'stderr']=b''
        self.sync()

    def event(self, metric, identity, stamp):
        self.rows.append({'metric':'cpp.http.request.'+metric,'value':identity,
                          'trace_pid':self.pid,'observed_unix_us':stamp})

    def sync(self):
        trace=''.join(json.dumps(row)+'\n'for row in self.rows).encode()
        self.payload.values[self.prefix+'trace.jsonl']=trace
        lines=[]
        for row in self.rows:
            lines.append(json.dumps(row).encode())
            if row['value']==12 and row['metric'].endswith('.admitted'):
                lines.extend([b'work-started:1000',b'work-finished:1000'])
            if row['value']==14 and row['metric'].endswith('.admitted'):
                lines.append(b'work-started:1000000000')
        self.payload.values[self.prefix+'stdout']=b'\n'.join(lines)+b'\n'

    def observe(self):
        return replay.observe(self.payload,self.prefix,'source','cancel','node',['/node','/application.mjs'])

    def test_actual_events_and_responses_are_normalized(self):
        value=self.observe()
        self.assertEqual(len(value['responses']),5)
        self.assertIn({'metric':'cpp.http.request.aborted','request':'pending'},value['events'])
        self.assertEqual(value['observedIds']['pending'],14)

    def test_isolated_work_replays_without_unrelated_requests(self):
        self.rows = [row for row in self.rows if row['value'] not in (12, 13)]
        self.record['responses'].pop('finite')
        self.record['responses'].pop('invalid')
        self.payload.put(self.prefix+'observation.json', self.record)
        self.sync()
        def observe():
            return replay.observe(self.payload, self.prefix, 'source', 'cancel', 'node',
                                  ['/node', '/application.mjs'], isolated_work=True)
        value = observe()
        self.assertEqual(set(value['responses']), {'ready', 'independent', 'afterReset'})
        self.assertEqual(value['observedIds']['pending'], 14)
        original = self.payload.read(self.prefix+'request-0003.json')
        self.payload.put(self.prefix+'request-0003.json', {**original, 'headers': []})
        with self.assertRaises(ValueError):
            observe()

    def test_status_only_input_is_rejected(self):
        self.payload.values={self.prefix+'observation.json':b'{"status":"passed-exact-request-shape"}'}
        with self.assertRaises((KeyError,ValueError)):
            self.observe()

    def test_malformed_duplicate_and_nonfinite_trace_json_are_rejected(self):
        for raw in (b'{bad}\n',b'{"metric":"x","metric":"y"}\n',b'{"value":NaN}\n'):
            with self.subTest(raw=raw):
                self.sync();self.payload.values[self.prefix+'trace.jsonl']+=raw
                with self.assertRaises(ValueError):self.observe()

    def test_foreign_process_boolean_identity_and_missing_terminal_are_rejected(self):
        original=copy.deepcopy(self.rows)
        for change in ('process','boolean','terminal','duplicate'):
            with self.subTest(change=change):
                self.rows=copy.deepcopy(original)
                if change=='process':self.rows[0]['trace_pid']=201
                elif change=='boolean':self.rows[0]['value']=True
                elif change=='terminal':self.rows.pop(1)
                else:self.rows.insert(1,self.rows[0].copy())
                self.sync()
                with self.assertRaises(ValueError):self.observe()

    def test_conflicting_terminal_and_abort_before_action_are_rejected(self):
        self.event('completed',14,150);self.sync()
        with self.assertRaises(ValueError):self.observe()
        self.rows.pop();self.record['aborted']['observed_unix_us']=90
        self.payload.put(self.prefix+'observation.json',self.record);self.sync()
        with self.assertRaises(ValueError):self.observe()

    def test_response_status_body_headers_and_input_are_revalidated(self):
        name=self.prefix+'request-0000.json';original=self.payload.read(name)
        for change in ({'status':500},{'bodyBase64':base64.b64encode(b'499501').decode()},
                       {'headers':[]},{'inputBase64':base64.b64encode(b'999').decode()}):
            with self.subTest(change=change):
                self.payload.put(name,{**original,**change})
                with self.assertRaises(ValueError):self.observe()

    def test_trace_must_match_the_actual_node_stdout_and_command(self):
        self.payload.values[self.prefix+'stdout']=b'work-started:1000\n'
        with self.assertRaises(ValueError):self.observe()
        self.sync()
        self.payload.put(self.prefix+'command.json',{'pid':self.pid,'command':['/unrelated','/application.mjs']})
        with self.assertRaises(ValueError):self.observe()

    def test_early_shutdown_or_forced_exit_are_rejected(self):
        name=self.prefix+'exit.json';raw=self.payload.read(name)
        for change in ({'forced':True},{'exit':False},{'childReaped':False},{'processGroupExited':False}):
            with self.subTest(change=change):
                self.payload.put(name,{**raw,**change})
                with self.assertRaises(ValueError):self.observe()

    def test_floating_witness_cannot_equal_an_integer_trace_event(self):
        self.record['admitted']['value']=14.0
        self.payload.put(self.prefix+'observation.json',self.record)
        # Leave the retained raw trace integer-valued.
        with self.assertRaises(ValueError):self.observe()

    def test_health_must_complete_before_action_and_pending_terminal(self):
        completion=self.rows.pop(8);completion['observed_unix_us']=125
        self.rows.insert(10,completion);self.sync()
        with self.assertRaises(ValueError):self.observe()

    def test_unknown_request_metric_cannot_be_filtered_out(self):
        self.rows.append({'metric':'cpp.http.request.unexpected-terminal','value':14,
                          'trace_pid':999,'observed_unix_us':150});self.sync()
        with self.assertRaises(ValueError):self.observe()

    def test_all_nine_pairs_derive_counts_from_raw_responses(self):
        original=copy.deepcopy(self.payload.values)
        payload=Payload()
        for lane in replay.LANES:
            for scenario in replay.SCENARIOS:
                for owner in ('vj','node'):
                    prefix=f'{lane}/{scenario}/{owner}/'
                    payload.values.update({prefix+name.removeprefix(self.prefix):value for name,value in original.items()})
                    record=copy.deepcopy(self.record);record.update(lane=lane,scenario=scenario,
                        program='/fixture/program.vjp',programSha256='a'*64)
                    rows=copy.deepcopy(self.rows)
                    if scenario!='cancel':
                        record['responses'].pop('afterReset')
                        rows=[row for row in rows if row['value']!=16]
                        record.update(signalStartedUnixUs=80,listenerClosedUnixUs=90,
                                      listenerCloseProbes=[{'outcome':'refused','observedUnixUs':90}])
                    if scenario=='drainComplete':
                        record.update(limit=10000000,actionStartedUnixUs=80)
                        record.pop('aborted')
                        rows=[row for row in rows if not(row['value']==14 and row['metric']!='cpp.http.request.admitted')]
                        rows.append({'metric':'cpp.http.request.completed','value':14,'trace_pid':200,'observed_unix_us':150})
                        label='request-0002';record['responses']['drained']=label
                        body=b'49999995000000'
                        payload.put(prefix+label+'.json',{'method':'POST','path':'/work','status':200,
                            'headers':[['content-type','application/json; charset=utf-8'],['content-length',str(len(body))]],
                            'bodyBase64':base64.b64encode(body).decode(),'inputBase64':base64.b64encode(b'10000000').decode()})
                    record['validatedResponses']=len(record['responses'])
                    payload.put(prefix+'observation.json',record)
                    cmd=['/vj','run','--env-file','/fixture/runtime.env',record['program']] if owner=='vj' else ['/node',str(replay.NODE_PROGRAM)]
                    payload.put(prefix+'command.json',{'pid':200,'command':cmd})
                    payload.values[prefix+'trace.jsonl']=''.join(json.dumps(row)+'\n'for row in rows).encode()
                    effects=[b'work-started:1000',b'work-finished:1000',b'work-started:'+str(record['limit']).encode()]
                    if scenario=='drainComplete':effects.append(b'work-finished:10000000')
                    if owner=='vj':output=effects
                    else:
                        output=[]
                        for row in rows:
                            if row['value']==14 and row['metric'].endswith('.completed'):output.append(effects[-1])
                            output.append(json.dumps(row).encode())
                            if row['value']==12 and row['metric'].endswith('.admitted'):output.extend(effects[:2])
                            if row['value']==14 and row['metric'].endswith('.admitted'):output.append(effects[2])
                    payload.values[prefix+'stdout']=b'\n'.join(output)+b'\n'
        payload.put('acceptance.json',{'schema':'vj.raw-computation-pairs/v1','status':'acquired-raw-pairs'})
        payload.put('inputs.json',{})
        owner=SimpleNamespace(binary=Path('/vj'),track=lambda *args: None)
        with patch.object(replay,'runtime_inputs',return_value={'node':Path('/node'),'nodeProgram':replay.NODE_PROGRAM}), \
                patch.object(replay,'verify_input_reference')as source_reference, \
                patch('check_vj_http_computation_cancellation.verify_observation',
                      side_effect=lambda directory,record,**kwargs:{'validatedResponses':len(record['responses'])}) as tier:
            result=replay.verify_computation(owner,payload)
            self.assertEqual(tier.call_count,9)
            source_reference.assert_called_once()
        self.assertEqual(result['validatedRuntimeRequests'],{'vj':42,'node':42})
        self.assertEqual(result['validatedScenarios'],9)
        self.assertTrue(all(result['comparison'].values()))
        payload.put('acceptance.json',{'status':'passed-exact-request-shape','comparison':result['comparison']})
        with self.assertRaisesRegex(ValueError,'raw computation'):
            replay.verify_computation(owner,payload)

    def test_runtime_inputs_reject_cross_isa_and_changed_hashes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary).resolve();paths={name:root/name for name in ('vj','node','nodeProgram')}
            header=b'\x7fELF\x02\x01'+bytes(12)+(62).to_bytes(2,'little')
            for name,path in paths.items():path.write_bytes(header if name!='nodeProgram' else b'// unit fixture')
            identities={str(path):hashlib.sha256(path.read_bytes()).hexdigest()for path in paths.values()}
            self.payload.put('identities.json',identities)
            self.payload.put('runtime-inputs.json',{name:{'path':str(path),'sha256':identities[str(path)]}for name,path in paths.items()})
            owner=SimpleNamespace(binary=paths['vj'],target='x86_64-linux.5.10...6.19-gnu.2.31',track=lambda *args:None)
            with patch.object(replay,'NODE_PROGRAM',paths['nodeProgram']):
                self.assertEqual(replay.runtime_inputs(owner,self.payload),paths)
                owner.target='aarch64-linux.5.10...6.19-gnu.2.31'
                with self.assertRaisesRegex(ValueError,'instruction set'):replay.runtime_inputs(owner,self.payload)
                owner.target='x86_64-linux.5.10...6.19-gnu.2.31';paths['node'].write_bytes(b'changed')
                with self.assertRaisesRegex(ValueError,'identity'):replay.runtime_inputs(owner,self.payload)


if __name__=='__main__':
    unittest.main()
