"""Fixed measurement commands and decisions fail closed without running an app."""
from pathlib import Path
import copy
import importlib.util
import json
import sys
import tempfile
from contextlib import ExitStack
import unittest
from unittest.mock import patch
SOURCE=Path(__file__).resolve().parents[2]/'scripts/maintenance/native_blog_measurement.py'
sys.path.insert(0,str(SOURCE.parent))
spec=importlib.util.spec_from_file_location('native_blog_measurement',SOURCE);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)

class MeasurementTests(unittest.TestCase):
    def test_full_workload_commands_have_no_selector_or_override(self):
        for profile in ['public-read','admin-read','category-edit']:
            records=module.commands(profile);self.assertEqual(set(records),set(module.PHASES))
            for phase,record in records.items():
                env=record['environment'];self.assertEqual(record['command'],[str(module.m.NODE),str(module.blog.COLLECTOR)])
                self.assertEqual(env['BENCHMARK_WORKLOAD_PROFILE'],profile);self.assertEqual(env['BENCHMARK_REQUESTS'],'8192')
                self.assertEqual(env['BENCHMARK_ROUNDS'],'10');self.assertEqual(env['BENCHMARK_CONCURRENCIES'],'1,16')
                self.assertEqual(env['BENCHMARK_PROMOTION_PRELOAD_MS'],str(module.PHASES[phase]))
                self.assertEqual([key for key in env if key.startswith('VJ_')],['VJ_BINARY','VJ_ARTIFACT_ROOT'])
        with self.assertRaisesRegex(ValueError,'full Blog profile'):module.commands('../escape')

    def test_one_phase_preserves_the_complete_business_matrix_and_explicit_scope(self):
        for phase in module.PHASES:
            records=module.commands('category-edit',[phase])
            self.assertEqual(list(records),[phase]);env=records[phase]['environment']
            self.assertEqual(env['BENCHMARK_REQUESTS'],'8192');self.assertEqual(env['BENCHMARK_ROUNDS'],'10')
            self.assertEqual(env['BENCHMARK_CONCURRENCIES'],'1,16')
            self.assertEqual(env['BENCHMARK_PROMOTION_PRELOAD_MS'],str(module.PHASES[phase]))
        for phases in [[],['unknown'],['post-warmup','initial-load'],['initial-load','initial-load'],
                       'post-warmup',[True]]:
            with self.assertRaisesRegex(ValueError,'phase selection'):module.commands('category-edit',phases)

    def assert_prepare_scope(self,profile,phases,batch,servers):
        with tempfile.TemporaryDirectory()as temporary,ExitStack()as stack:
            root=Path(temporary).resolve();base=root/'acquisition';stage=base/profile/batch;stage.mkdir(parents=True)
            restored={'control':{},'bootstrap':{},'overlays':{},'recovered':{}}
            fixtures={profile:root/'fixtures'/(profile+'.json')for profile in module.blog.PROFILES}
            for obj,name,value in [(module,'BASE',base),(module,'ROOT',root),(module,'OWNER',root/'owner')]:
                stack.enter_context(patch.object(obj,name,value))
            for obj,name,value in [(module.shared,'restore_frozen_environment',restored),
                (module.renewal,'overlay_current_verifiers',{}),(module,'overlay_acquisition_sources',
                    {str(root/'scripts/maintenance/native_blog_measurement.py'):{'before':None,'after':'a'*64}}),
                (module,'qualify_owner',{}),(module.blog.blog_fixtures,'restore',None),
                (module.blog.blog_fixtures,'create_manifests',fixtures),(module.shared,'qualify',{'path':str(root/'gate.json'),'sha256':'a'*64}),
                (module.m,'share_retired_prerequisite',None),(module.m,'sha','a'*64),(module.m,'snapshot_producers',None)]:
                stack.enter_context(patch.object(obj,name,return_value=value))
            probe=stack.enter_context(patch.object(module.m,'node_probe'))
            original=Path.read_text
            stack.enter_context(patch.object(Path,'read_text',lambda p,*a,**k:''if str(p).startswith('/proc/')else original(p,*a,**k)))
            module.prepare(profile,None,None,None,None,None,None,phases,batch)
            plan=module.batch_plan(profile,phases,batch)
            env=probe.call_args.args[0]
            self.assertEqual(env['BENCHMARK_PROMOTION_PRELOAD_MS'],str(module.PHASES[phases[0]]))
            self.assertEqual(env['BENCHMARK_ROUNDS'],str(plan['rounds']))
            self.assertEqual(env['BENCHMARK_CONCURRENCIES'],','.join(map(str,plan['concurrencies'])))
            self.assertEqual(env['BENCHMARK_REQUESTS'],'8192')
            self.assertEqual(list(json.loads((stage/'commands.json').read_text())),phases)
            budget=json.loads((stage/'budget.json').read_text());self.assertEqual(budget['plannedServerRounds'],servers)
            self.assertEqual(budget['retainedBudgetBytes'],plan['budgetBytes'])
            self.assertEqual(budget['phaseDeadlineSeconds'],plan['deadlineSeconds'])
            self.assertEqual(budget['plannedValidatedResponses'],servers*8192)
            self.assertEqual(json.loads((stage/'environment.json').read_text())['phaseOrder'],phases)
            self.assertEqual(json.loads((stage/'prepared.json').read_text())['selectedPhases'],phases)
            inputs=json.loads((stage/'producer-inputs.json').read_text())
            self.assertIn(str(stage/'prepared.json'),inputs)
            self.assertEqual(inputs[str(root/'scripts/maintenance/native_blog_measurement.py')],'a'*64)

    def test_post_only_prepare_uses_selected_environment_and_snapshots_scope(self):
        self.assert_prepare_scope('category-edit',['post-warmup'],'full',80)

    def test_every_post_partition_prepares_exact_complete_paired_cells(self):
        for batch,phase,servers in [('initial-c16-tail','initial-load',8),('warm-c1','post-warmup',40),
                ('warm-c16','post-warmup',40)]:
            with self.subTest(batch=batch):self.assert_prepare_scope('post-edit',[phase],batch,servers)

    def test_post_union_has_exact_missing_cells_without_reissuing_closed_cases(self):
        lanes=['node-equivalent','source','program','aot']
        old={('initial-load',lane,r,c)for c in [1,16]for r in range(1,11 if c==1 else 9)for lane in lanes}
        future=set();budgets=0
        for batch in module.POST_BATCHES:
            plan=module.batch_plan('post-edit',batch=batch);budgets+=plan['budgetBytes']
            for phase in plan['phases']:
                for c in plan['concurrencies']:
                    for mapping in plan['pairedRoundMapping']:
                        self.assertEqual(mapping['localRound']%2,mapping['plannedRound']%2)
                        for lane in lanes:
                            key=phase,lane,mapping['plannedRound'],c
                            self.assertNotIn(key,old|future);future.add(key)
        self.assertEqual(len(old),72);self.assertEqual(len(future),88)
        self.assertEqual(old|future,{(p,l,r,c)for p in module.PHASES for l in lanes for r in range(1,11)for c in [1,16]})
        self.assertEqual(budgets,503316480)
        for profile,phases,batch in [('post-edit',None,'full'),('public-read',None,'warm-c1'),
                ('post-edit',['initial-load'],'warm-c16'),('post-edit',None,'../escape')]:
            with self.assertRaises(ValueError):module.batch_plan(profile,phases,batch)

    def test_tail_run_keeps_fixed_scope_and_refuses_prepared_plan_changes(self):
        with tempfile.TemporaryDirectory()as temporary,ExitStack()as stack:
            base=Path(temporary).resolve();root=base/'post-edit/initial-c16-tail';root.mkdir(parents=True)
            plan=module.batch_plan('post-edit',batch='initial-c16-tail')
            gate={'path':str(base/'current/gate.json'),'sha256':'a'*64}
            for name,data in {'prepared.json':{'selectedPhases':['initial-load'],'batchPlan':plan},
                'preparation.json':{'fullGate':gate},'producer-inputs.json':{},'producer-snapshot-references.json':{}}.items():
                (root/name).write_text(json.dumps(data))
            stack.enter_context(patch.object(module,'BASE',base))
            (root/'commands.json').write_text(json.dumps(module.commands('post-edit',['initial-load'],'initial-c16-tail')))
            for obj,name,value in [(module.shared,'native_platform',None),(module.shared,'require_read_only_inputs',None),
                (module.blog.blog_fixtures,'require_read_only_inputs',None),(module,'qualify_owner',None),
                (module.shared,'retained_dependencies',None),(module.shared,'qualify',gate),
                (module.m,'verify_producers',None),(module.m,'load',object())]:
                stack.enter_context(patch.object(obj,name,return_value=value))
            stack.enter_context(patch.object(module.m,'S',root));stack.enter_context(patch.object(module.m,'BUDGET',0))
            mounts='1 0 0:1 / '+str(module.OWNER)+' ro\n2 0 0:2 / '+str(Path(gate['path']).parent)+' ro\n'
            read=Path.read_text
            stack.enter_context(patch.object(Path,'read_text',lambda p,*a,**k:mounts if str(p)=='/proc/self/mountinfo'else read(p,*a,**k)))
            def owned(name,*args,**kwargs):
                if name=='initial-load':
                    (root/'initial-load').mkdir()
                    (root/'initial-load/results.json').write_text(json.dumps({'configuration':{'rounds':2,'concurrencies':[16]},'results':[]}))
                else:(root/(name+'.stdout')).write_text(json.dumps({'serverRounds':8,'validatedResponses':65536}))
            launch=stack.enter_context(patch.object(module.m,'owned',side_effect=owned))
            validate=stack.enter_context(patch.object(module.blog,'validate_acquisition',return_value=8))
            stack.enter_context(patch.object(module,'summarize',return_value={'status':'unknown; two pairs only'}))
            (root/'environment.json').write_text(json.dumps({'clockTicksPerSecond':100}))
            module.run('post-edit','initial-c16-tail')
            self.assertEqual(validate.call_args.kwargs['rounds'],2);self.assertEqual(validate.call_args.kwargs['concurrencies'],[16])
            self.assertEqual(validate.call_args.kwargs['requests'],8192)
            self.assertEqual(launch.call_args_list[0].kwargs['budget'],100663296)
            self.assertEqual(launch.call_args_list[0].kwargs['timeout'],1800)
            state=json.loads((root/'state.json').read_text());self.assertEqual(state['serverRounds'],8)
            self.assertEqual(state['validatedLoadResponses'],65536);self.assertFalse(state['completeProfile'])
            launch.reset_mock();wrong=copy.deepcopy(plan);wrong['roundOffset']=7
            (root/'prepared.json').write_text(json.dumps({'selectedPhases':['initial-load'],'batchPlan':wrong}))
            with self.assertRaisesRegex(ValueError,'batch plan changed'):module.run('post-edit','initial-c16-tail')
            launch.assert_not_called()

    def test_fresh_restore_covers_actual_acquisition_and_unit_sources(self):
        with tempfile.TemporaryDirectory()as temporary:
            root=Path(temporary).resolve()/'restored';control=Path(temporary).resolve()/'control'
            names=['scripts/maintenance/native_blog_measurement.py','tests/unit/test_native_blog.py',
                   'tests/unit/test_native_blog_measurement.py']
            for name in names:
                source=control/name;source.parent.mkdir(parents=True,exist_ok=True);source.write_text('# current '+name)
            with patch.object(module,'ROOT',root),patch.object(module.m,'CONTROL',control/'scripts'):
                overlays=module.overlay_acquisition_sources({'coreMembers':{},'extraMembers':{}})
                self.assertEqual(set(overlays),{str(root/name)for name in names})
                for name in names:self.assertEqual(overlays[str(root/name)],{'before':None,'after':module.m.sha(root/name)})
                with self.assertRaisesRegex(ValueError,'baseline differs'):
                    module.overlay_acquisition_sources({'coreMembers':{},'extraMembers':{}})

    def test_native_correctness_admission_is_required_before_measurement(self):
        with patch.object(module,'OWNER_STATE_SHA',None),patch.object(module.m,'sha')as sha:
            with self.assertRaisesRegex(ValueError,'correctness admission'):module.qualify_owner()
            sha.assert_not_called()
        with patch.object(module.shared.sys,'platform','darwin'):
            with self.assertRaisesRegex(ValueError,'native Linux x86'):module.run('public-read')

    def test_prepared_gate_generation_and_readonly_evidence_are_required(self):
        with tempfile.TemporaryDirectory()as temporary:
            root=Path(temporary);gate={'path':str(root/'current/gate.json'),'sha256':'a'*64}
            (root/'preparation.json').write_text(json.dumps({'fullGate':gate}))
            mounts=[['1','0','0:1','/',str(root/'current'),'ro']]
            module.require_prepared_gate(root,gate,mounts)
            for changed in [{**gate,'sha256':'b'*64},{**gate,'path':str(root/'other/gate.json')}]:
                with self.assertRaisesRegex(ValueError,'correctness gate changed'):
                    module.require_prepared_gate(root,changed,mounts)
            with self.assertRaisesRegex(ValueError,'read-only'):
                module.require_prepared_gate(root,gate,[])

    def test_unchanged_state_cannot_admit_rewritten_source_and_identity_maps(self):
        with tempfile.TemporaryDirectory()as temporary:
            root=Path(temporary);collector=root/'collector.mjs';collector.write_text('qualified source')
            records={'state.json':{'unchanged':'state'},'producer-inputs.json':{str(collector):module.m.sha(collector)},
                'producer-snapshot-references.json':{'qualified':'references'}}
            for name,value in records.items():(root/name).write_text(json.dumps(value))
            expected={name:module.m.sha(root/name)for name in records}
            with patch.object(module,'OWNER',root),patch.object(module,'OWNER_STATE_SHA',expected['state.json']),patch.object(module,'OWNER_INPUTS_SHA',expected['producer-inputs.json']),patch.object(module,'OWNER_REFERENCES_SHA',expected['producer-snapshot-references.json']),patch.object(module.shared.c,'authenticate_retained_producers')as authenticate:
                collector.write_text('unqualified replacement')
                (root/'producer-inputs.json').write_text(json.dumps({str(collector):module.m.sha(collector)}))
                (root/'producer-snapshot-references.json').write_text(json.dumps({str(collector):{'path':str(collector),'sha256':module.m.sha(collector)}}))
                with self.assertRaisesRegex(ValueError,'producer-inputs.json'):module.qualify_owner()
                self.assertEqual(module.m.sha(root/'state.json'),expected['state.json'])
                (root/'producer-inputs.json').write_text(json.dumps(records['producer-inputs.json']))
                with self.assertRaisesRegex(ValueError,'producer-snapshot-references.json'):module.qualify_owner()
                authenticate.assert_not_called()

    def test_synthetic_complete_pairs_preserve_unknown_and_client_ceiling(self):
        rows=[]
        for lane in ['node-equivalent','source','program','aot']:
            for round_number in range(1,11):
                for concurrency in [1,16]:
                    metrics={field:100 for field,_ in module.METRICS.values()if '.'not in field}
                    metrics['latencyMs']={'p50':1,'p95':2,'p99':3};metrics['clientCpuUtilizationPercent']=10
                    metrics['cpuMsPerValidatedResponse']=None
                    rows.append({'lane':lane,'round':round_number,'concurrency':concurrency,'metrics':metrics})
        reports={'initial-load':{'results':rows}}
        with patch.object(module.statistics,'BOOTSTRAPS',30):
            clean=module.summarize(reports,100)
            self.assertIsNone(clean['fullGateSha256'])
            reference={'path':'/verified/current-gate.json','sha256':'b'*64}
            identified=module.summarize(reports,100,reference)
            self.assertEqual(identified['fullGate'],reference)
            self.assertEqual(identified['fullGateSha256'],reference['sha256'])
            self.assertEqual(len(clean['cells']),6)
            for cell in clean['cells']:
                self.assertEqual(cell['metrics']['cpuMsPerValidatedResponse']['vjToNode']['decision'],'unknown')
                self.assertEqual(cell['metrics']['throughput']['vjToNode']['decision'],'pass')
            saturated=copy.deepcopy(reports)
            saturated['initial-load']['results'][0]['metrics']['clientCpuUtilizationPercent']=85
            result=module.summarize(saturated,100)
            cells=[cell for cell in result['cells']if cell['concurrency']==1]
            for cell in cells:
                for name in ['throughput','p50LatencyMs','p95LatencyMs','p99LatencyMs']:self.assertEqual(cell['metrics'][name]['vjToNode']['decision'],'unknown')
                self.assertEqual(cell['metrics']['applicationReadyMs']['vjToNode']['decision'],'pass')
            tail={'initial-load':{'configuration':{'rounds':2,'concurrencies':[16]},
                'results':[r for r in rows if r['concurrency']==16 and r['round']<=2]}}
            incomplete=module.summarize(tail,100)
            self.assertEqual(len(incomplete['cells']),3)
            for cell in incomplete['cells']:
                for metric in cell['metrics'].values():
                    self.assertEqual(metric['vjToNode']['decision'],'unknown')
                    self.assertEqual(metric['vj']['status'],'unknown')
            duplicate=copy.deepcopy(tail);duplicate['initial-load']['results'][-1]=duplicate['initial-load']['results'][0]
            with self.assertRaisesRegex(ValueError,'complete paired'):module.summarize(duplicate,100)
            del reports['initial-load']['results'][-1]
            with self.assertRaisesRegex(ValueError,'complete paired'):module.summarize(reports,100)

if __name__=='__main__':unittest.main()
