#!/usr/bin/env python3
"""Transport exact checked-runtime inputs to an isolated native Linux verifier."""
from __future__ import annotations
import argparse
import hashlib
import gzip
import importlib.util
import io
import json
import os
from pathlib import Path, PurePosixPath
import platform
import selectors
import subprocess
import sys
import tarfile

ROOT = Path('/Users/linkworld01/lab/vj-v2')
PRODUCER = 'd73d988b1f774bbeda922b18f38b7c25dd34214850860a5c8b7a9ed7b582e591'
BINARY = ROOT / 'zig-out/targets/x86_64-linux.5.10...6.19-gnu.2.31/ReleaseFast-llvm-static-none-linux-compiler-9ed78112344009d0/linux-x86_64/bin/vj'
MAX_TRANSFER = 134217728
MAX_EXPANDED = 1073741824
MAX_CONTROL = 4194304
MAX_SOURCE = 16777216
NODE_SHA = 'e32e2d16081cf644f88392934288086e7662529d0d43277c34f7aad2207cfafb'
STAGE = ROOT / 'docs/plan/evidence/current-native-linux-x86-d73-20261026T2'

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def sha(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1048576), b''):
            h.update(block)
    return h.hexdigest()

def write(path, value):
    with Path(path).open('x') as stream:
        stream.write(json.dumps(value, indent=2) + '\n')

def safe_member(name):
    p = PurePosixPath(name)
    require(not p.is_absolute() and p.as_posix() == name and all(x not in ('.', '..') for x in p.parts), 'noncanonical archive member')
    target = Path('/') / name
    require(target.is_relative_to(ROOT) and target != ROOT and target.resolve().is_relative_to(ROOT.resolve()), 'archive member escapes the declared workspace')
    return target

def add_bytes(archive, name, data, mode=0o644):
    info = tarfile.TarInfo(name)
    info.size = len(data)
    info.mode = mode
    info.mtime = 0
    archive.addfile(info, io.BytesIO(data))

def pack(output):
    core_root = ROOT / 'docs/plan/evidence/current-5cd717f4-borrowed-host-20261026T1/service'
    core = core_root / 'inputs.tar.gz'
    identities = json.loads((core_root / 'identities.json').read_bytes())
    require(sha(BINARY) == PRODUCER and identities[str(BINARY)] == PRODUCER, 'producer identity differs')
    require(sha(core) == json.loads((core_root / 'input-archive.json').read_bytes())['sha256'], 'sealed core archive changed')
    paths = set()
    blocked = {'node_modules', '__pycache__', '.git', '.cache', 'zig-out', '.zig-cache'}
    for base in (ROOT / 'scripts', ROOT / 'tests', ROOT / 'benchmarks/http', ROOT / 'vjblog/scripts'):
        for p in sorted(base.rglob('*')):
            if p.is_file() and not p.is_symlink() and not set(p.relative_to(base).parts) & blocked and p.suffix in {'.py','.sh','.mjs','.cjs','.js','.vj','.json','.txt'} and str(p) not in identities:
                paths.add(p)
    receipt = BINARY.parent.parent / 'CPP-BUILD.json'
    paths.add(receipt)
    templates = ROOT / 'docs/plan/evidence/current-d73d988b-correctness-20261026T1'
    for name in ('acquire_role.py','acquisition_host.py','run_all.py','gate.py','commands.json','deadlines.json'):
        paths.add(templates / name)
    sizes = {p:p.stat().st_size for p in paths}
    require(all(not p.name.startswith('.env') and size <= MAX_SOURCE for p,size in sizes.items()), 'source overlay violates its file contract')
    require(core.stat().st_size + MAX_CONTROL + 1048576 + sum(size+8192 for size in sizes.values()) <= MAX_TRANSFER, 'source overlay exceeds conservative transfer budget')
    require(json.loads((core_root/'input-archive.json').read_bytes())['expandedBytes'] + sum(sizes.values()) <= MAX_EXPANDED, 'source overlay exceeds expanded budget')
    extras = {}
    for p in sorted(paths):
        with p.open('rb') as stream:data=stream.read(MAX_SOURCE+1)
        require(len(data)==sizes[p] and len(data)<=MAX_SOURCE, 'source overlay changed during bounded read')
        extras[p]=data
    control = {'schema':'vj.native-verifier-bundle/v1','producerSha256':PRODUCER,'nodeSha256':NODE_SHA,
               'coreSha256':sha(core),'coreMembers':identities,'extraMembers':{str(p):hashlib.sha256(data).hexdigest() for p,data in extras.items()},
               'templates':str(templates),'expandedBudgetBytes':MAX_EXPANDED,'retainedBudgetBytes':402653184}
    require(len(json.dumps(control).encode()) <= MAX_CONTROL, 'bundle control exceeds its cap')
    extra_stream = io.BytesIO()
    with gzip.GzipFile(fileobj=extra_stream,mode='wb',mtime=0) as compressed:
        with tarfile.open(fileobj=compressed,mode='w|') as archive:
            for p, data in extras.items():
                add_bytes(archive,str(p).lstrip('/'),data,0o755 if os.access(p, os.X_OK) else 0o644)
    with tarfile.open(output, 'x') as archive:
        add_bytes(archive,'control.json',(json.dumps(control,sort_keys=True)+'\n').encode())
        info = tarfile.TarInfo('core-inputs.tar.gz');info.size=core.stat().st_size;info.mode=0o644;info.mtime=0
        with core.open('rb') as stream:archive.addfile(info,stream)
        add_bytes(archive,'extra-inputs.tar.gz',extra_stream.getvalue())
    require(output.stat().st_size <= MAX_TRANSFER, 'transfer bundle exceeds128MiB')
    require(all(sha(p) == hashlib.sha256(data).hexdigest() for p,data in extras.items()), 'source overlay changed during packing')
    write(Path(str(output)+'.json'),{'bundleSha256':sha(output),'bytes':output.stat().st_size,'control':control})

def unpack_stream(stream, expected, budget):
    require(type(budget) is int and 0 <= budget <= MAX_EXPANDED, 'invalid expanded budget')
    found = set()
    expanded = 0
    with tarfile.open(fileobj=stream, mode='r:gz') as archive:
        for member in archive:
            target = safe_member(member.name)
            key = str(target)
            require(member.isfile() and key in expected and key not in found, 'unexpected archive member')
            expanded += member.size
            require(0 <= member.size <= 134217728 and expanded <= budget, 'expanded archive budget exceeded')
            require(not target.exists(), 'refuse to overwrite workspace input')
            target.parent.mkdir(parents=True,exist_ok=True)
            source = archive.extractfile(member)
            require(source is not None, 'unreadable archive member')
            with target.open('xb') as out:
                for block in iter(lambda:source.read(1048576),b''):
                    out.write(block)
            require(sha(target) == expected[key], 'archive member hash differs')
            target.chmod(member.mode & 0o755)
            found.add(key)
    require(found == set(expected), 'archive member population differs')
    return expanded

def validate_node_path(node):
    require(node.is_absolute() and node.resolve(strict=True) == node and node.is_file(), 'absolute canonical Node path required')

def bundle_members(archive):
    members = []
    for member in archive:
        require(len(members)<3 and member.isfile() and 0 <= member.size <= MAX_TRANSFER, 'invalid outer bundle member')
        members.append(member)
    require([m.name for m in members] == ['control.json','core-inputs.tar.gz','extra-inputs.tar.gz'] and members[0].size <= MAX_CONTROL, 'bundle population or control size differs')
    return members

def authenticate_service_anchor(prior_manifest, expected_sha):
    require(prior_manifest.is_absolute() and prior_manifest.resolve(strict=True) == prior_manifest and
            prior_manifest == ROOT/'docs/plan/evidence/current-native-linux-x86-d73-20261026T1/manifest-service.json', 'unexpected continuation anchor')
    approved_bytes = prior_manifest.read_bytes()
    require(hashlib.sha256(approved_bytes).hexdigest() == expected_sha, 'continuation manifest identity differs')
    sys.path.insert(0,str(ROOT/'scripts/checks/product'))
    from correctness_evidence import EvidenceSet
    from check_vj_complete_correctness_gate import check_service
    prior = EvidenceSet(prior_manifest,BINARY,'x86_64-linux.5.10...6.19-gnu.2.31')
    require(prior.manifest_sha256 == expected_sha, 'continuation manifest changed during admission')
    prior.track(prior_manifest, expected_sha)
    require(set(prior.manifest['cohorts']) == {'service'}, 'continuation anchor must contain exactly the admitted service cohort')
    check_service(prior);prior.verify_unchanged()
    sys.path.insert(0,str(ROOT/'scripts/lib/maintenance'))
    from evidence_request_inputs import usage
    prior_bytes = usage(prior_manifest.parent)['uniqueInodeBytes']
    require(prior_bytes < 134217728, 'continuation anchor exceeds its128MiB budget')
    prior.verify_unchanged()
    return approved_bytes, prior_bytes

def run(bundle, expected_sha, node, prior_manifest=None, prior_manifest_sha256=None):
    require((prior_manifest is None) == (prior_manifest_sha256 is None), 'continuation requires an exact manifest identity')
    validate_node_path(node)
    require(sys.platform == 'linux' and platform.machine() == 'x86_64', 'native Linux x86 runner required')
    require(bundle.is_file() and bundle.stat().st_size <= MAX_TRANSFER, 'transfer bundle exceeds its hard limit')
    require(sha(bundle) == expected_sha, 'transfer bundle hash differs')
    with tarfile.open(bundle) as archive:
        bundle_members(archive)
        control = json.load(archive.extractfile('control.json'))
        require(control['schema'] == 'vj.native-verifier-bundle/v1' and control['producerSha256'] == PRODUCER, 'bundle contract differs')
        limit = control['expandedBudgetBytes']
        require(type(limit) is int and 0 < limit <= MAX_EXPANDED, 'manifest cannot expand the hard input budget')
        core = archive.extractfile('core-inputs.tar.gz')
        h = hashlib.sha256()
        for block in iter(lambda:core.read(1048576),b''):
            h.update(block)
        require(h.hexdigest() == control['coreSha256'], 'core archive identity differs')
        expanded = unpack_stream(archive.extractfile('core-inputs.tar.gz'),control['coreMembers'],limit)
        unpack_stream(archive.extractfile('extra-inputs.tar.gz'),control['extraMembers'],limit-expanded)
    require(sha(BINARY) == PRODUCER and sha(node) == NODE_SHA, 'runtime identities differ')
    compiler = BINARY.parent / 'vj-compiler'
    require(not compiler.exists(), 'compiler alias already present')
    os.link(BINARY, compiler)
    subprocess.run(['git','init','--quiet',str(ROOT)],check=True)
    STAGE.mkdir(parents=True,exist_ok=False)
    prior_bytes = 0
    if prior_manifest is not None:
        approved_bytes,prior_bytes = authenticate_service_anchor(prior_manifest,prior_manifest_sha256)
        (STAGE/'manifest.json').write_bytes(approved_bytes)
        write(STAGE/'anchor-reference.json',{'path':str(prior_manifest),'sha256':prior_manifest_sha256,'uniqueBytes':prior_bytes,'status':'authenticated service predicates replayed; failed retention preserved'})
    retained_budget = 402653184-prior_bytes
    env = {'PATH':str(Path(sys.executable).parent)+':/usr/bin:/bin:/usr/local/bin','HOME':str(STAGE/'home'),'LANG':'C.UTF-8','TMPDIR':'/tmp','PYTHONDONTWRITEBYTECODE':'1'}
    (STAGE/'home').mkdir()
    probe = STAGE/'nodeIdentity.mjs'
    probe.write_text("console.log(JSON.stringify({platform:process.platform,arch:process.arch,version:process.version,abi:process.versions.modules}));process.stdin.resume();\n")
    spec = importlib.util.spec_from_file_location('node_guard',ROOT/'scripts/benchmarks/node_execution_contract.py')
    guard = importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
    with subprocess.Popen([str(node),str(probe)],env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE) as child:
        try:
            with selectors.DefaultSelector() as selector:
                selector.register(child.stdout,selectors.EVENT_READ)
                require(bool(selector.select(10)), 'Node identity deadline expired')
            observed = guard.validate_execution(str(node),[str(probe)],guard.observe_process(child.pid,str(node)))
            out,err = child.communicate(b'',timeout=10)
            identity = json.loads(out)
            require(child.returncode == 0 and identity == {'platform':'linux','arch':'x64','version':'v24.22.1','abi':'137'}, 'Node identity differs')
            write(STAGE/'node-execution-admission.json',{'status':'passed-native-node-kernel-invocation','nodeSha256':sha(node),'kernel':observed,'identity':identity,'stderr':err.decode(),'exitCode':child.returncode})
        finally:
            if child.poll() is None:
                child.kill();child.wait(timeout=5)
    template = Path(control['templates'])
    cmds = json.loads((template/'commands.json').read_bytes())
    if prior_manifest is not None:
        del cmds['service']
    for command, environment in cmds.values():
        command[:] = [value.replace(str(template),str(STAGE)) for value in command]
        environment.update({k:v.replace(str(template),str(STAGE)) for k,v in environment.items()})
        environment['PATH'] = env['PATH']
    write(STAGE/'commands.json',cmds)
    for name in ('acquire_role.py','acquisition_host.py','run_all.py','gate.py','deadlines.json'):
        text = (template/name).read_text()
        text = text.replace("['docker','exec','-w',str(ROOT),'vj-x86-linux-release-20261025-t322','python3',","['python3',")
        text = text.replace("'PATH':'/usr/bin:/bin'", "'PATH':"+repr(env['PATH']))
        text = text.replace('budget_bytes=402653184', 'budget_bytes='+str(retained_budget))
        if name == 'acquire_role.py':
            old="owner_path,ROOT/'scripts/lib/maintenance/evidence_request_inputs.py')"
            require(old in text,'controller input boundary changed')
            text=text.replace(old,"owner_path,ROOT/'scripts/lib/maintenance/evidence_request_inputs.py',ROOT/'scripts/lib/maintenance/repository_lock.py')")
            if prior_manifest is not None:
                text=text.replace("ROOT/'scripts/lib/maintenance/repository_lock.py')", "ROOT/'scripts/lib/maintenance/repository_lock.py',S/'manifest.json',S/'anchor-reference.json')")
        if name == 'acquisition_host.py':
            require("def require(ok,message):" in text and "sys.executable,'scripts/lib/maintenance/with_vj_build_lock.py','--',sys.executable," in text,'repository exclusion boundary changed')
            text=text.replace("def require(ok,message):", "sys.path.insert(0,str(ROOT/'scripts/lib/maintenance'))\nfrom repository_lock import repository_lock\ndef require(ok,message):")
            text=text.replace("sys.executable,'scripts/lib/maintenance/with_vj_build_lock.py','--',sys.executable,",'sys.executable,')
            old=" with(S/(name+'-dedup.stdout')).open('x')as out,(S/(name+'-dedup.stderr')).open('x')as err:\n  shared=subprocess.run(dedup,cwd=ROOT,stdout=out,stderr=err)"
            require(old in text,'retention subprocess boundary changed')
            text=text.replace(old," with repository_lock(ROOT)as lock:\n  with(S/(name+'-dedup.stdout')).open('x')as out,(S/(name+'-dedup.stderr')).open('x')as err:\n   shared=subprocess.run(dedup,cwd=ROOT,stdout=out,stderr=err,pass_fds=(lock.fileno(),))")
        if name == 'run_all.py' and prior_manifest is not None:
            require('prior=None' in text,'continuation controller boundary changed')
            text=text.replace('prior=None','prior=Path('+repr(str(STAGE/'manifest.json'))+')')
        (STAGE/name).write_text(text)
    write(STAGE/'budget.json',{'retainedBudgetBytes':retained_budget,'combinedRetainedBudgetBytes':402653184,'priorRetainedBytes':prior_bytes,'expandedInputBudgetBytes':1073741824,'status':'active; native VJ-only prerequisite; no Node application comparisons'})
    write(STAGE/'runtime-environment.json',{'platform':platform.platform(),'machine':platform.machine(),'cpuCount':os.cpu_count(),'clockTicks':os.sysconf('SC_CLK_TCK'),'python':sys.version,'producerSha256':sha(BINARY),'nodeSha256':sha(node),'bundleSha256':expected_sha})
    require(sha(Path(__file__)) == sha(ROOT/'scripts/maintenance/native_qualification.py'), 'controller checkout differs from bundle')
    owner_path = ROOT/'scripts/lib/maintenance/bounded_acquisition.py'
    spec = importlib.util.spec_from_file_location('native_owner',owner_path)
    owner = importlib.util.module_from_spec(spec);spec.loader.exec_module(owner)
    command = [sys.executable,str(STAGE/'run_all.py')]
    if prior_manifest is not None:
        require(sha(STAGE/'manifest.json') == prior_manifest_sha256, 'continuation anchor changed before acquisition')
    owner.run_owned('all',command,env,evidence_root=STAGE,budget_bytes=retained_budget,timeout_seconds=2100)
    write(STAGE/'host-command.json',{'command':command,'exitCode':0})
    print('Native kernel Node admission and complete VJ prerequisite passed; no performance comparison.')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='mode',required=True)
    p = sub.add_parser('pack');p.add_argument('--output',type=Path,required=True)
    p = sub.add_parser('run');p.add_argument('--bundle',type=Path,required=True);p.add_argument('--sha256',required=True);p.add_argument('--node',type=Path,required=True);p.add_argument('--resume-prerequisite-manifest',type=Path);p.add_argument('--resume-prerequisite-manifest-sha256')
    args = parser.parse_args()
    if args.mode == 'pack':pack(args.output)
    else:run(args.bundle,args.sha256,args.node,args.resume_prerequisite_manifest,args.resume_prerequisite_manifest_sha256)

if __name__ == '__main__':
    main()
