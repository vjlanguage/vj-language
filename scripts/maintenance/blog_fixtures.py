"""Restore immutable, correctness-qualified Blog input fixtures."""
from pathlib import Path
import gzip
import hashlib
import json
import sqlite3
import native_performance as shared

m = shared.m
FROZEN = m.ROOT/'docs/plan/evidence/current-native-linux-x86-d73-blog-correctness-20261026T1'
ARCHIVE_SHA = '80ebf0c99dd334518e0512eddcb0a1243fb3b9772073e319278dbba58d7b6b4e'
ARCHIVE_BYTES = 11977841
PROFILES = ['public-read','admin-read','category-edit','post-edit']


def restore(archive):
    shared.c.restore_partial(archive,destination=FROZEN,expected_bytes=ARCHIVE_BYTES,expected_sha=ARCHIVE_SHA,expanded_budget=134217728)
    shared.c.authenticate_retained_producers(FROZEN)
    state=json.loads((FROZEN/'state.json').read_text())
    m.require(state['producerSha256']==m.PRODUCER and state['fullGateSha256']==shared.FULL_GATE_SHA and state['performance']=='not acquired','Qualified Blog fixture producer differs')


def manifest(profile, report, frozen=FROZEN):
    m.require(profile in PROFILES and report['configuration']['profile']==profile and report['performance']=='not acquired','Qualified fixture profile differs')
    work=Path(report['workRoot']);m.require(work.resolve(strict=True)==work and work.is_relative_to(frozen/'products'/profile),'Qualified fixture namespace differs')
    seed=work/'seed/data/vjblog.db';m.require(seed.resolve(strict=True)==seed and seed.is_file(),'Qualified seed differs')
    authentication=None
    if profile!='public-read':
        candidates=[row for row in report['results']if row['lane']=='node-equivalent'and row['round']==1 and row['concurrency']==1]
        m.require(len(candidates)==1,'Qualified authentication fixture population differs')
        record=candidates[0]['fixture']['databaseArchive'];archive=Path(record['path'])
        m.require(archive.resolve(strict=True)==archive and archive.is_relative_to(work)and m.sha(archive)==record['sha256'],'Qualified fixture database archive differs')
        with gzip.open(archive,'rb')as stream:data=stream.read(67108865)
        m.require(len(data)<=67108864 and len(data)==record['plainBytes']and hashlib.sha256(data).hexdigest()==record['plainSha256'],'Qualified authentication database bytes differ')
        database=sqlite3.connect(':memory:')
        try:
            database.deserialize(data)
            row=database.execute("SELECT password_hash,role FROM users WHERE username='admin'").fetchone()
            m.require(row is not None and row[1]=='admin'and isinstance(row[0],str)and row[0].startswith(('$2a$10$','$2b$10$','$2y$10$')),'Qualified public fixture password hash differs')
            authentication={'username':'admin','passwordHash':row[0],'purpose':'Public isolated fixture credential only; no user secret'}
        finally:database.close()
    return {'schema':'vj.fixed-blog-fixture/v1','profile':profile,'producerSha256':m.PRODUCER,'fullGateSha256':shared.FULL_GATE_SHA,
        'sourceArchiveSha256':ARCHIVE_SHA,'seed':{'path':str(seed),'sha256':m.sha(seed),'bytes':seed.stat().st_size},'authentication':authentication}


def create_manifests(stage, frozen=FROZEN):
    directory=stage/'fixtures';directory.mkdir()
    paths={}
    for profile in PROFILES:
        report_path=frozen/profile/'results.json';value=manifest(profile,json.loads(report_path.read_text()),frozen)
        value['sourceReportSha256']=m.sha(report_path)
        path=directory/(profile+'.json');m.write(path,value);paths[profile]=path
    return paths


def require_read_only_inputs(stage):
    records=[line.split() for line in Path('/proc/self/mountinfo').read_text().splitlines()]
    for root in [FROZEN,stage/'fixtures']:
        m.require(any(row[4]==str(root)and'ro'in row[5].split(',')for row in records),'Fixed fixture input must be a read-only mount: '+str(root))
