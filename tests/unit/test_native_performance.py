"""Native measurement admission and lossless counts must fail closed."""
from pathlib import Path
import copy,gzip,importlib.util,json,sys,tempfile,unittest
from unittest.mock import patch
SOURCE=Path(__file__).resolve().parents[2]/'scripts/maintenance/native_performance.py'
sys.path.insert(0,str(SOURCE.parent))
spec=importlib.util.spec_from_file_location('native_performance',SOURCE);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)


class PerformanceTests(unittest.TestCase):
    def test_sdk_restoration_cannot_bypass_suspended_performance_policy(self):
        with tempfile.TemporaryDirectory()as temporary:
            directory=Path(temporary).resolve();root=directory/'repo';control=directory/'control/scripts'
            control.mkdir(parents=True);source=control.parent/'docs/plan/metrics/active-correctness-admission.json';source.parent.mkdir(parents=True)
            context={'control':{},'overlays':{},'bootstrap':{},'recovered':[],'allowed':[]}
            with patch.object(module,'ROOT',root),patch.object(module.m,'CONTROL',control),patch.object(module,'restore_frozen_environment',return_value=context):
                source.write_text(json.dumps({'state':'suspended'}))
                with self.assertRaisesRegex(ValueError,'measurement policy differs'):module.restore_environment(None,None,None,None,None,stage=directory,sources=[])
                gate=directory/'current-gate.json';gate.write_text('current verified gate fixture')
                source.write_text(json.dumps({'schema':1,'state':'admitted','gate':str(gate),'gateSha256':module.m.sha(gate),'producerSha256':module.m.PRODUCER}))
                restored=module.restore_environment(None,None,None,None,None,stage=directory,sources=[])
                self.assertEqual(restored['control'],context['control']);self.assertTrue(restored['policy'].is_file())

    def test_current_policy_gate_is_used_instead_of_historical_sdk_gate(self):
        with tempfile.TemporaryDirectory()as temporary:
            root=Path(temporary).resolve();policy=root/'docs/plan/metrics/active-correctness-admission.json'
            policy.parent.mkdir(parents=True);gate=root/'new-gate.json';gate.write_text('current')
            record={'schema':1,'state':'admitted','producerSha256':module.m.PRODUCER,'gate':str(gate),'gateSha256':module.m.sha(gate)}
            policy.write_text(json.dumps(record))
            sys.path.insert(0,str(SOURCE.parents[2]/'scripts/checks/product'))
            import correctness_admission
            with patch.object(module,'ROOT',root),patch.object(correctness_admission,'qualify_gate',return_value={'fullReplacementGate':True,'producerSha256':module.m.PRODUCER})as qualify:
                self.assertEqual(module.qualify(),{'path':str(gate),'sha256':record['gateSha256']})
                qualify.assert_called_once_with(gate,module.m.B)
                for mutate in [lambda r:r.update(state='suspended'),lambda r:r.update(gateSha256=module.FULL_GATE_SHA),lambda r:r.update(producerSha256='wrong')]:
                    wrong=copy.deepcopy(record);mutate(wrong);policy.write_text(json.dumps(wrong))
                    with self.assertRaises(ValueError):module.current_gate_reference()
                policy.write_text(json.dumps(record));gate.write_text('mutated')
                with self.assertRaisesRegex(ValueError,'full gate differs'):module.current_gate_reference()

    def test_shared_restore_overlay_stays_in_tooling_and_preserves_expected_baseline(self):
        with tempfile.TemporaryDirectory()as temporary:
            directory=Path(temporary).resolve();root=directory/'repo';control=directory/'control/scripts'
            (control/'maintenance').mkdir(parents=True);(root/'scripts/maintenance').mkdir(parents=True)
            name='maintenance/helper.py';source=control/name;target=root/'scripts'/name
            source.write_text('new helper');target.write_text('old helper')
            baseline={'coreMembers':{str(target):module.m.sha(target)},'extraMembers':{}}
            with patch.object(module,'ROOT',root),patch.object(module.m,'CONTROL',control):
                result=module.copy_acquisition_sources(baseline,[name])
                self.assertEqual(target.read_text(),'new helper');self.assertEqual(result[str(target)]['after'],module.m.sha(source))
                with self.assertRaisesRegex(ValueError,'baseline differs'):module.copy_acquisition_sources(baseline,[name])
                for unsafe in ['../../src/main.cpp','/absolute/tool.py','../benchmarks/http/server.mjs','core/application.vj']:
                    with self.assertRaisesRegex(ValueError,'owning tooling'):module.copy_acquisition_sources(baseline,[unsafe])

    def test_successful_express_prepare_uses_all_shared_restore_context(self):
        with tempfile.TemporaryDirectory()as temporary:
            stage=Path(temporary).resolve();policy=module.ROOT/'docs/plan/metrics/active-correctness-admission.json'
            restored={'overlays':{},'bootstrap':{'status':'verified'},'recovered':[],'allowed':[module.m.PYTHON,module.m.MODULES,module.m.NODE_ROOT],'policy':policy}
            with patch.object(module,'STAGE',stage),patch.object(module,'restore_environment',return_value=restored)as restore,patch.object(module.m,'node_probe'),patch.object(module,'qualify',return_value={'path':str(stage/'gate.json'),'sha256':'0'*64}),patch.object(module.m,'share_retired_prerequisite'),patch.object(module.m,'sha',return_value='0'*64),patch.object(module.m,'snapshot_producers'),patch.object(module.Path,'read_text',autospec=True,side_effect=lambda path: '{}'if str(path).startswith('/proc/')else path.read_bytes().decode()):
                module.prepare(None,None,None,None,None)
            self.assertTrue((stage/'prepared.json').is_file())
            self.assertEqual(json.loads((stage/'budget.json').read_text())['immutableDependencyRoots'],[str(p)for p in restored['allowed']])
            self.assertIn(str(policy),json.loads((stage/'producer-inputs.json').read_text()))
            self.assertIn(str(stage/'gate.json'),json.loads((stage/'producer-inputs.json').read_text()))
            self.assertEqual(restore.call_args.kwargs['stage'],stage)

    def test_wrong_platform_cannot_restore_or_measure(self):
        with patch.object(module.sys,'platform','darwin'),patch.object(module.c,'restore_partial')as restore:
            with self.assertRaisesRegex(ValueError,'native Linux x86'):module.prepare(None,None,None,None,None)
            restore.assert_not_called()

    def test_writable_dependency_mount_is_rejected(self):
        with patch.object(Path,'read_text',return_value='12 1 0:2 / /other rw - ext4 /dev/example rw\n'):
            with self.assertRaisesRegex(ValueError,'read-only mount'):module.require_read_only_inputs()

    def test_invalid_population_never_reaches_payload_read(self):
        with self.assertRaisesRegex(ValueError,'runtime or workload'):module.validate_report({'results':[]},'initial-load')

    def test_complete_matrix_binds_commands_packages_and_phase(self):
        with tempfile.TemporaryDirectory()as directory,patch.object(module,'STAGE',Path(directory).resolve()),patch.object(module.m,'load')as load,patch.object(module,'validate_samples')as samples:
            stage=Path(directory).resolve();products=stage/'products/initial-load/run-fixture';products.mkdir(parents=True)
            artifacts={}
            for lane in ['program','aot']:
                path=products/(lane+'.vjp');path.write_bytes(b'VJCP'+(23).to_bytes(4,'little')+(1 if lane=='aot'else 0).to_bytes(4,'little'))
                artifacts[lane]={'path':str(path),'sha256':module.m.sha(path),'sizeBytes':12}
            raw=stage/'responses.json.gz'
            with gzip.open(raw,'wt')as stream:json.dump({},stream)
            rows=[]
            for lane in ['node-equivalent','source','program','aot']:
                command=str(module.m.NODE)if lane=='node-equivalent'else str(module.m.B)
                arguments=[str(module.ROOT/'benchmarks/http/nodeExpressBenchmarkServer.mjs')]if lane=='node-equivalent'else['run',str(module.ROOT/'benchmarks/http/vjExpressBenchmarkServer.vj')if lane=='source'else artifacts[lane]['path']]
                for round in range(1,11):
                    for concurrency in [1,16]:
                        rows.append({'runtime':'node-express'if lane=='node-equivalent'else'vj-express-'+lane,'lane':lane,'round':round,'concurrency':concurrency,'requests':8192,'invocation':{'command':command,'arguments':arguments},'promotionPreloadMs':0,'equivalenceValidated':True,'validatedResponseBodies':8192,'validatedResponseHeaders':8192,'shutdownForced':False,'childExitCode':0,'childSignalCode':None,'responseEvidence':{'path':str(raw),'sha256':module.m.sha(raw),'records':8192},'nodeExecution':{'before':{'startTicksBefore':'12'},'after':{'startTicksBefore':'12'}}})
            report={'schema':'vj-node-http-benchmark/v3','benchmarkWorkload':'shape','repoRoot':str(module.ROOT),'vjBinary':str(module.m.B),'nodeVersion':'v24.22.1','concurrencies':[1,16],'collectorExecution':{},'artifactIdentities':artifacts,'results':rows}
            self.assertEqual(module.validate_report(report,'initial-load'),80)
            self.assertEqual(samples.call_count,80)
            for mutate in [
                lambda r:r['results'][20].update(invocation=copy.deepcopy(rows[0]['invocation'])),
                lambda r:r['results'][20].update(runtime='node-express'),
                lambda r:r['results'][20].update(promotionPreloadMs=2000),
                lambda r:r['artifactIdentities']['program'].update(sha256='0'*64),
                lambda r:r.update(vjBinary=str(module.m.NODE)),
            ]:
                invalid=copy.deepcopy(report);mutate(invalid)
                with self.assertRaises(ValueError):module.validate_report(invalid,'initial-load')
            artifacts['aot']['path']=artifacts['program']['path'];artifacts['aot']['sha256']=artifacts['program']['sha256']
            with self.assertRaisesRegex(ValueError,'artifact bytes or header'):module.validate_report(report,'initial-load')

    def test_every_response_requires_its_own_exact_identity_body_and_header(self):
        row={'runtime':'node-express','lane':'node-equivalent','round':1,'concurrency':16,'requests':8192}
        paths=['/health','/api/items/42','/api/echo'];bodies=['{"status":"ok"}','{"id":"42","status":"ok"}','{"echo":"vj","status":"ok"}']
        samples=[{'index':i,'path':paths[i%3],'method':'POST'if i%3==2 else'GET','statusCode':200,'body':bodies[i%3],'contentType':'application/json; charset=utf-8'}for i in range(8192)]
        payload={'schema':'vj-express-response-evidence/v1',**row,'samples':samples};module.validate_samples(payload,row)
        for key,value in [('index',0),('statusCode',500),('body','{}'),('contentType','text/html'),('method','DELETE')]:
            original=samples[1][key];samples[1][key]=value
            with self.assertRaises(ValueError):module.validate_samples(payload,row)
            samples[1][key]=original
        payload['round']=2
        with self.assertRaisesRegex(ValueError,'identity differs'):module.validate_samples(payload,row)


if __name__=='__main__':unittest.main()
