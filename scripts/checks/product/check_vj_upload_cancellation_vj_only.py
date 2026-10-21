import argparse, base64, json, os, shutil, socket, sqlite3, struct, sys, time
from pathlib import Path
sys.path.insert(0, '/Users/linkworld01/lab/vj-v2/scripts/checks/product')
from check_vjblog_application_equivalence import Flow
from check_vjblog_worker_equivalence import inventory
from check_vjblog_worker_ownership import snapshot, exclusive
from check_vj_service_correctness import Process, require

ROOT=Path(__file__).resolve().parents[3]
parser=argparse.ArgumentParser()
parser.add_argument('binary', type=Path)
parser.add_argument('--seed', type=Path, required=True)
parser.add_argument('--evidence', type=Path, required=True)
args=parser.parse_args()
BIN=args.binary.resolve()
SEED=args.seed.resolve()
OUT=args.evidence.resolve()
OUT.mkdir(parents=True, exist_ok=False)
# Build exact artifacts with current producer.
program=OUT/'program.vjp'; aot=OUT/'aot.vjp'
for target,args in ((program,[]),(aot,['--aot'])):
    with Process(OUT/('build-'+target.stem),[str(BIN),'build',str(ROOT/'vjblog/api.vj'),'--emit','program',*args,'-o',str(target)],{'VJ_ARTIFACT_ROOT':str(BIN.parent.parent)}) as p: p.finish(120)

png=base64.b64decode('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jWTkAAAAASUVORK5CYII=')
boundary='vj-upload-cancel-probe'
body=(f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="cancel-probe.png"\r\nContent-Type: image/png\r\n\r\n').encode()+png+f'\r\n--{boundary}--\r\n'.encode()
trigger='CREATE TRIGGER pending_media_insert BEFORE INSERT ON media BEGIN SELECT (WITH RECURSIVE counter(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM counter WHERE n<20000000) SELECT sum(n) FROM counter); END;'
results={}
for lane,prog in (('source',ROOT/'vjblog/api.vj'),('program',program),('aot',aot)):
    d=OUT/lane; runtime=d/'runtime'; shutil.copytree(SEED,runtime)
    dbpath=runtime/'data/vjblog.db'
    with sqlite3.connect(dbpath) as db: db.executescript(trigger)
    flow=Flow('vj',d/'process',runtime,BIN,'node',program=prog,diagnostic_tiers=True)
    rec={'lane':lane,'status':'running'}
    try:
      with flow.server as process:
        client=__import__('check_vj_service_correctness',fromlist=['Client']).Client(process,flow.port,blog=True)
        client.ready(lambda v:v['status']=='ok')
        flow.step('login','POST','/api/auth/login',200,data={'username':'admin','password':'admin'},token_label='login')
        before_rows=snapshot(dbpath); before_files=inventory(runtime)
        conn=socket.create_connection(('127.0.0.1',flow.port),timeout=30)
        req=(f'POST /api/v1/admin/media HTTP/1.1\r\nHost: 127.0.0.1:{flow.port}\r\nContent-Type: multipart/form-data; boundary={boundary}\r\nContent-Length: {len(body)}\r\nConnection: close\r\nX-Request-ID: upload-cancel-{lane}\r\nAuthorization: Bearer {flow.values["login-access"]}\r\n\r\n').encode()+body
        conn.sendall(req)
        busy=0; probes=[]; deadline=time.monotonic()+15
        while busy<3:
          require(time.monotonic()<deadline and process.process.poll() is None,'missing pending media INSERT')
          with sqlite3.connect(dbpath,timeout=0) as db:
            try: db.execute('BEGIN IMMEDIATE'); db.rollback(); busy=0
            except sqlite3.OperationalError as e:
              require(e.sqlite_errorcode==sqlite3.SQLITE_BUSY,'unexpected sqlite probe error'); busy+=1
          probes.append(busy); time.sleep(.02)
        conn.setsockopt(socket.SOL_SOCKET,socket.SO_LINGER,struct.pack('ii',1,0)); conn.close()
        exclusive(dbpath)
        time.sleep(2)
        process.finish(15,terminate=True)
        after_rows=snapshot(dbpath); after_files=inventory(runtime)
        rec.update(status='passed-scoped',busyProbes=probes,filesUnchanged=before_files==after_files,dbUnchanged=before_rows==after_rows,stdout=(d/'process/stdout').read_text(),stderr=(d/'process/stderr').read_text())
    except Exception as e:
      rec.update(status='failed',error=repr(e)); results[lane]=rec; raise
    results[lane]=rec
    (d/'result.json').write_text(json.dumps(rec,indent=2)+'\n')
(OUT/'acceptance.json').write_text(json.dumps({'status':'passed-scoped','lanes':results,'nodeComparisons':'not run','performance':'unknown'},indent=2)+'\n')
print(json.dumps(results,indent=2))
