"""The Blog acquisition controller permits correctness only and replays real DB bytes."""
from pathlib import Path
import copy,gzip,hashlib,importlib.util,json,sqlite3,sys,tempfile,unittest
from unittest.mock import patch
SOURCE=Path(__file__).resolve().parents[2]/'scripts/maintenance/native_blog.py'
sys.path.insert(0,str(SOURCE.parent))
spec=importlib.util.spec_from_file_location('native_blog',SOURCE);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)


class BlogTests(unittest.TestCase):
    def test_performance_partitions_preserve_correctness_full_concurrency_contract(self):
        self.assertEqual(module.acquisition_concurrencies('correctness'),[1,16])
        for values in [[1],[16],[1,16]]:
            self.assertEqual(module.acquisition_concurrencies('performance',values),values)
        for mode,values in [('correctness',[1]),('correctness',[16]),('performance',[]),
            ('performance',[16,1]),('performance',[1,1]),('performance',[True]),
            ('performance',[1.0]),('performance','1,16'),('performance',[32])]:
            with self.assertRaisesRegex(ValueError,'concurrency contract'):
                module.acquisition_concurrencies(mode,values)

    def test_server_port_plan_rejects_ephemeral_duplicates_and_bad_kernel_ranges(self):
        plan={'schema':'vj.acquisition-server-ports/v1','policy':'unique unprivileged ports outside actual Linux ephemeral range',
            'ephemeralRange':[32768,60999],'unprivilegedMinimum':1024,'ports':list(range(16000,16008))}
        module.validate_port_plan(plan,8)
        for mutate in [lambda p:p['ports'].__setitem__(0,34080),lambda p:p['ports'].__setitem__(0,16001),
            lambda p:p['ports'].__setitem__(0,True),lambda p:p.update(ephemeralRange=[60000,30000]),lambda p:p.update(unprivilegedMinimum=0)]:
            wrong=copy.deepcopy(plan);mutate(wrong)
            with self.assertRaises(ValueError):module.validate_port_plan(wrong,8)

    def metric_fixture(self):
        samples=[{'latencyMs':i+1,'requestStartedFromLoadMs':i}for i in range(16)]
        values={'loadDurationMs':1000,'throughputRequestsPerSecond':16,'latencyMs':{'p50':9,'p95':16,'p99':16,'max':16},'cpuObservations':{'startProcessMs':100,'endProcessMs':300},'cpuProcessTimeMs':200,'cpuMsPerValidatedResponse':12.5,'clientCpuMs':100,'clientCpuUtilizationPercent':10,'timeToApplicationReadyMs':11,'timeToFirstValidResponseMs':10,'timeToAllPathsReadyMs':12,'timeToFirstLoadResponseMs':14,'readinessRssBytes':102400,'loadStartRssBytes':112640,'rssEndBytes':122880,'peakRssBytesThroughLoad':133120,'peakRssBytesBeforeShutdown':143360}
        return values,samples

    def test_synthetic_metric_arithmetic_and_boundary_negatives(self):
        values,samples=self.metric_fixture()
        module.validate_metrics({'metrics':values},samples)
        for key,value in [('throughputRequestsPerSecond',999),('cpuMsPerValidatedResponse',0),('clientCpuUtilizationPercent',0),('timeToFirstValidResponseMs',100),('peakRssBytesBeforeShutdown',1)]:
            wrong=copy.deepcopy(values);wrong[key]=value
            with self.assertRaises(ValueError):module.validate_metrics({'metrics':wrong},samples)
        wrong=copy.deepcopy(values);wrong['latencyMs']['p95']=0
        with self.assertRaises(ValueError):module.validate_metrics({'metrics':wrong},samples)
        missing=copy.deepcopy(values);missing['cpuObservations']={'startProcessMs':None,'endProcessMs':None};missing['cpuProcessTimeMs']=None;missing['cpuMsPerValidatedResponse']=None
        for field in ['readinessRssBytes','loadStartRssBytes','rssEndBytes','peakRssBytesThroughLoad','peakRssBytesBeforeShutdown']:missing[field]=None
        module.validate_metrics({'metrics':missing},samples)

    def test_kernel_hwm_checkpoints_can_decrease_without_changing_literal_values(self):
        values,samples=self.metric_fixture()
        # Native Linux category-edit Node c1/round7 reported these literal checkpoints.
        values.update(readinessRssBytes=81743872,loadStartRssBytes=82939904,
            rssEndBytes=248123392,peakRssBytesThroughLoad=248123392,peakRssBytesBeforeShutdown=247894016)
        before=copy.deepcopy(values)
        observation=module.validate_metrics({'metrics':values},samples)
        self.assertEqual(values,before)
        self.assertTrue(observation['reportedHwmDecreased'])
        self.assertEqual(observation['loadEndReportedHwmBytes'],248123392)
        self.assertEqual(observation['preShutdownReportedHwmBytes'],247894016)
        self.assertIsNone(observation['exactLifetimePeakRssBytes'])
        for key,value in [('peakRssBytesThroughLoad',247894016),('rssEndBytes',True),
            ('peakRssBytesBeforeShutdown',1),('readinessRssBytes',0),('loadStartRssBytes',1024.0),
            ('peakRssBytesBeforeShutdown',-1024),('rssEndBytes',float('nan'))]:
            wrong=copy.deepcopy(values);wrong[key]=value
            with self.assertRaises(ValueError):module.validate_metrics({'metrics':wrong},samples)
        values['peakRssBytesBeforeShutdown']=None
        observation=module.validate_metrics({'metrics':values},samples)
        self.assertIsNone(observation['reportedHwmDecreased'])
        self.assertIsNone(observation['preShutdownReportedHwmBytes'])

    def test_command_cannot_acquire_performance_or_inject_settings(self):
        profile='public-read'
        record={'command':[str(module.m.NODE),str(module.COLLECTOR)],'environment':{**module.environment(),'BENCHMARK_WORKLOAD_PROFILE':profile,'BENCHMARK_OUTPUT':str(module.STAGE/profile/'results.json'),'BENCHMARK_RUN_ROOT_PARENT':str(module.STAGE/'products'/profile),'BENCHMARK_FIXTURE_MANIFEST':str(module.STAGE/'fixtures'/(profile+'.json'))}}
        module.require_correctness_command(profile,record)
        for key,value in [('BENCHMARK_MODE','performance'),('BENCHMARK_REQUESTS','32'),('NODE_OPTIONS','--jitless'),('BENCHMARK_OUTPUT','/outside/result.json'),('BENCHMARK_PROMOTION_PRELOAD_MS','2000')]:
            changed=copy.deepcopy(record);changed['environment'][key]=value
            with self.assertRaisesRegex(ValueError,'fixed correctness'):module.require_correctness_command(profile,changed)
        changed=copy.deepcopy(record);changed['command']=[str(module.m.NODE),'/wrong.mjs']
        with self.assertRaisesRegex(ValueError,'fixed correctness'):module.require_correctness_command(profile,changed)

    def test_wrong_platform_cannot_restore_or_launch(self):
        with patch.object(module.shared.sys,'platform','darwin'),patch.object(module.shared.c,'restore_partial')as restore:
            with self.assertRaisesRegex(ValueError,'native Linux x86'):module.prepare(None,None,None,None,None)
            restore.assert_not_called()

    def test_unqualified_report_is_rejected_before_opening_any_payload(self):
        for report in [{},{'schema':'vjblog-api-baseline/v2','performance':'measured'},{'results':[]}]:
            with self.assertRaisesRegex(ValueError,'report identity'):module.validate_report(report,'public-read')

    def test_archive_replays_committed_business_rows_and_rejects_forged_state(self):
        with tempfile.TemporaryDirectory()as temporary:
            root=Path(temporary).resolve();db=root/'fixture.db'
            connection=sqlite3.connect(db)
            connection.executescript('CREATE TABLE posts(id INTEGER);CREATE TABLE categories(id INTEGER,name TEXT,slug TEXT,description TEXT);CREATE TABLE post_revisions(id INTEGER);CREATE TABLE refresh_tokens(id INTEGER);INSERT INTO categories VALUES(10000,"committed","slug","é 🚀");');connection.close()
            plain=db.read_bytes();archive=root/'db.gz';archive.write_bytes(gzip.compress(plain,mtime=0))
            record={'path':str(archive),'readbackVerified':True,'codec':'gzip','bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'plainBytes':len(plain),'plainSha256':hashlib.sha256(plain).hexdigest()}
            state={'expected':{'schema':'committed-category-state/v1','items':[{'id':'10000','name':'committed','slug':'slug','description':'é 🚀'}]},'counts':{'posts':0,'categories':1,'post_revisions':0,'refresh_tokens':0}}
            self.assertEqual(module.database_archive(record,root,state),state)
            wrong=copy.deepcopy(state);wrong['expected']['items'][0]['name']='echoed but not committed'
            with self.assertRaisesRegex(ValueError,'business state'):module.database_archive(record,root,wrong)
            changed=copy.deepcopy(record);changed['plainSha256']='0'*64
            with self.assertRaisesRegex(ValueError,'readback'):module.database_archive(changed,root,state)

    def test_post_archive_replays_html_and_node_json_revision_fingerprint(self):
        with tempfile.TemporaryDirectory()as temporary:
            root=Path(temporary).resolve();db=root/'fixture.db'
            source='# Title\n\n"quoted" \\ end <>& é 🚀'
            html='<h1 id="title">Title</h1><p>"quoted" \\ end &lt;&gt;&amp; é 🚀</p>'
            revision={'post_id':30000,'title':'Title','slug':'post','excerpt':'Excerpt','body_source':source,'body_html':html,'status':'published','cover_media_id':0,'seo_title':'SEO','seo_description':'Description','published_at':'2020-02-03 00:00:00','category_ids_csv':'','tag_ids_csv':'','editor_user_id':1,'editor_username':'admin','editor_display_name':'Fixture admin'}
            connection=sqlite3.connect(db)
            columns='id INTEGER,title TEXT,slug TEXT,excerpt TEXT,body_source TEXT,status TEXT,published_at TEXT,cover_media_id INTEGER,seo_title TEXT,seo_description TEXT,body_html TEXT'
            connection.executescript('CREATE TABLE posts('+columns+');CREATE TABLE categories(id INTEGER);CREATE TABLE refresh_tokens(id INTEGER);CREATE TABLE post_revisions('+','.join(k+(' INTEGER'if k in ['post_id','cover_media_id','editor_user_id']else' TEXT')for k in revision)+');')
            values=(30000,'Title','post','Excerpt',source,'published','2020-02-03 00:00:00',0,'SEO','Description',html)
            connection.execute('INSERT INTO posts VALUES('+','.join('?'for _ in values)+')',values)
            connection.execute('INSERT INTO post_revisions VALUES('+','.join('?'for _ in revision)+')',tuple(revision.values()));connection.commit();connection.close()
            plain=db.read_bytes();archive=root/'post.gz';archive.write_bytes(gzip.compress(plain,mtime=0))
            record={'path':str(archive),'readbackVerified':True,'codec':'gzip','bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'plainBytes':len(plain),'plainSha256':hashlib.sha256(plain).hexdigest()}
            item={'id':'30000','title':'Title','slug':'post','excerpt':'Excerpt','body_source':source,'status':'published','published_at':'2020-02-03 00:00:00','cover_media_id':'0','seo_title':'SEO','seo_description':'Description'}
            state={'expected':{'schema':'committed-post-state/v1','items':[item]},'counts':{'posts':1,'categories':0,'post_revisions':1,'refresh_tokens':0},'renderedPosts':[{'id':'30000','body_source':source,'body_html':html}],'revisionCount':1,'revisionSemanticSha256':'863530128e49e1ad3f9e0958d59f9fa8455c6022c3440e6515d0222ced76d185'}
            self.assertEqual(module.database_archive(record,root,state),state)
            for field in ['renderedPosts','revisionSemanticSha256']:
                wrong=copy.deepcopy(state)
                if field=='renderedPosts':wrong[field][0]['body_html']='not rendered'
                else:wrong[field]='0'*64
                with self.assertRaisesRegex(ValueError,'business state'):module.database_archive(record,root,wrong)


if __name__=='__main__':unittest.main()
