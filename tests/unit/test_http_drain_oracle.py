"""Pending-write validation must reject hidden commits and unrelated effects."""
import copy
import base64
import http.client
import json
from pathlib import Path
import sys
import socket
import tempfile
import unittest
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'scripts/checks/product'))
import check_vjblog_http_drain as drain

class DrainOracleTests(unittest.TestCase):
    def test_refusal_requires_a_refused_probe_after_inconclusive_outcomes(self):
        record={}
        with patch.object(drain.socket,'create_connection',side_effect=[TimeoutError(),ConnectionResetError(),ConnectionRefusedError()]):
            drain.wait_listener_refused(12345,record)
        self.assertEqual([p['outcome'] for p in record['listenerCloseProbes']],['timeout','reset','refused'])
        with patch.object(drain.socket,'create_connection',side_effect=TimeoutError()),patch.object(drain.time,'monotonic',side_effect=[0,0,0,6]):
            with self.assertRaises(RuntimeError):drain.wait_listener_refused(12345,{})

    def test_bad_status_and_incomplete_body_remain_raw_evidence(self):
        for raw,incomplete in ((b'HTTP/1.1 500 Error\r\nContent-Length: 2\r\nContent-Type: application/json\r\n\r\n{}',False),
                               (b'HTTP/1.1 201 Created\r\nContent-Length: 10\r\nContent-Type: application/json\r\n\r\n{}',True)):
            with tempfile.TemporaryDirectory() as temporary:
                directory=Path(temporary);reader,writer=socket.socketpair()
                try:
                    writer.sendall(raw);writer.shutdown(socket.SHUT_WR)
                    if incomplete:
                        with self.assertRaises(http.client.IncompleteRead):drain.receive_response(reader,directory)
                    else:
                        response=drain.receive_response(reader,directory)
                        with self.assertRaises(RuntimeError):drain.validate_response(response,201,lambda value:True)
                    record=json.loads((directory/'response.json').read_text())
                    self.assertFalse(record['validated']);self.assertEqual(base64.b64decode(record['bodyBase64']),b'{}')
                    self.assertEqual('transportError' in record,incomplete)
                finally:reader.close();writer.close()

    def fixture(self):
        before={'tables':{'posts':[],'post_revisions':[],'users':[{'id':1}]},'files':{}}
        after=copy.deepcopy(before)
        after['tables']['posts'].append({'id':3,'slug':'drain-post','title':'Drain post','status':'draft','body_source':'# Drain','body_html':'<h1 id="drain">Drain</h1>','created_at':'@current-time','updated_at':'@current-time'})
        after['tables']['post_revisions'].append({'id':1,'post_id':3,'slug':'drain-post','body_html':'<h1 id="drain">Drain</h1>'})
        raw_before={'schema':[['table','posts','posts','SQL']],'rows':{'sqlite_sequence':[['posts',2]]}}
        raw_after=copy.deepcopy(raw_before);raw_after['rows']['sqlite_sequence']=[['posts',3],['post_revisions',1]]
        return before,after,raw_before,raw_after

    def test_completed_write_requires_revision_and_untouched_other_state(self):
        args=self.fixture();drain.validate_effects(*args,True)
        for change in (lambda state:state['tables']['post_revisions'].clear(),
                       lambda state:state['tables']['users'].append({'id':2}),
                       lambda state:state['files'].__setitem__('unexpected',{'bytes':1}),
                       lambda state:state['tables']['posts'][0].__setitem__('updated_at','unvalidated')):
            before,after,raw_before,raw_after=self.fixture();change(after)
            with self.subTest(change=change),self.assertRaises(RuntimeError):drain.validate_effects(before,after,raw_before,raw_after,True)

    def test_cancellation_requires_exact_database_and_file_rollback(self):
        before,after,raw_before,raw_after=self.fixture()
        drain.validate_effects(before,copy.deepcopy(before),raw_before,copy.deepcopy(raw_before),False)
        with self.assertRaises(RuntimeError):drain.validate_effects(before,after,raw_before,raw_after,False)
        changed=copy.deepcopy(raw_before);changed['rows']['sqlite_sequence'][0][1]=3
        with self.assertRaises(RuntimeError):drain.validate_effects(before,copy.deepcopy(before),raw_before,changed,False)

    def test_completed_write_rejects_unrelated_schema_and_sequence_changes(self):
        before,after,raw_before,raw_after=self.fixture();raw_after['schema'].append(['table','extra','extra','SQL'])
        with self.assertRaises(RuntimeError):drain.validate_effects(before,after,raw_before,raw_after,True)
        before,after,raw_before,raw_after=self.fixture();raw_after['rows']['sqlite_sequence'].append(['users',99])
        with self.assertRaises(RuntimeError):drain.validate_effects(before,after,raw_before,raw_after,True)

    def test_unqualified_gate_never_launches_or_creates_evidence(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);gate=root/'gate.json';gate.write_text('{}');out=root/'output'
            argv = ['checker', str(root/'binary'), '--gate', str(gate), '--seed', str(root/'seed'),
                    '--evidence', str(out), '--lane', 'source', '--case', 'clientCancel']
            with patch.object(sys, 'argv', argv), patch.object(drain, 'Flow') as flow, patch.object(drain, 'Process') as process:
                with self.assertRaises(ValueError):drain.main()
                flow.assert_not_called();process.assert_not_called()
            self.assertFalse(out.exists())

if __name__=='__main__':unittest.main()
