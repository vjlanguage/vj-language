#!/usr/bin/env python3
"""Acquire authorized native Linux correctness pairs with closed dependency inputs."""
from pathlib import Path,PurePosixPath
import argparse,hashlib,importlib.util,json,os,platform,selectors,subprocess,sys,tarfile
ROOT=Path('/Users/linkworld01/lab/vj-v2')
S=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-parity-20261026T2'
T1=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-20261026T1'
T2=ROOT/'docs/plan/evidence/current-native-linux-x86-d73-20261026T2'
PYTHON=Path('/opt/hostedtoolcache/Python/3.11.2/x64')
NODE_ROOT=Path('/opt/vj-checkers/linux-x86_64/node-v24.22.1-linux-x64')
NODE=NODE_ROOT/'bin/node'
MODULES=ROOT/'benchmarks/http/node_modules'
BENCH=MODULES.parent
B=ROOT/'zig-out/targets/x86_64-linux.5.10...6.19-gnu.2.31/ReleaseFast-llvm-static-none-linux-compiler-9ed78112344009d0/linux-x86_64/bin/vj'
TARGET='x86_64-linux.5.10...6.19-gnu.2.31'
PRODUCER='d73d988b1f774bbeda922b18f38b7c25dd34214850860a5c8b7a9ed7b582e591'
GATE_SHA='cc566e99c384da0bfac2af31c3bb9fad53722727dd56221eeaa09aca59f6a23c'
MANIFEST_SHA='e8c7088619e267d050f3568321ad09642236cc17a2b4faa824a9a850a95ae7e6'
BUNDLE_SHA='51d8962f24045a68794ba7f0255f3348afcc8f1d80bb81079549375650d22ced'
EXTERNAL_SHA='d36ef92d6c21f99e54bebe325fcdadb8892782b993fde55ef3df47c3d8681a27'
BUDGET=536870912
PACKAGE_SHA='80d80f0aa222b01b71874a90db242796266c159e22d39779718c212fa32ec74f'
LOCK_SHA='a3c34a251c7d1a40b07e27fb24817d17b55d48725bc64bd473279ba0a1facab6'
PARTIAL_MANIFEST_SHA='80f50613f5e97e2940823ce1207421de11d1368e6cf3911e0e059ba0b9b723d3'
# Six full writes, twelve cancellation observations, two builds, two admissions,
# and a finite allowance for process retirement and controller work.
DRAIN_DEADLINE=6*120+12*30+2*120+2*180+120
CONTROL=Path(__file__).resolve().parents[1]

def require(ok,message):
    if not ok:raise ValueError(message)

def load(name,path):
    spec=importlib.util.spec_from_file_location(name,path);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);return module

def sha(path):
    h=hashlib.sha256()
    with path.open('rb')as stream:
        for block in iter(lambda:stream.read(1048576),b''):h.update(block)
    return h.hexdigest()

def write(path,value):
    with path.open('x')as stream:stream.write(json.dumps(value,indent=2)+'\n')

def unpack(bundle):
    helper=load('native_transport',CONTROL/'maintenance/native_qualification.py')
    require(sha(CONTROL/'maintenance/native_qualification.py')=='cb66eec42acd2a2f21d126cfb59715b5dc50f925b26405489fcfe090330b6339','frozen source transport helper differs')
    require(bundle.stat().st_size<=134217728 and sha(bundle)==BUNDLE_SHA,'source bundle identity differs')
    with tarfile.open(bundle)as archive:
        helper.bundle_members(archive);control=json.load(archive.extractfile('control.json'))
        require(control['producerSha256']==PRODUCER and control['expandedBudgetBytes']==1073741824,'source package contract differs')
        stream=archive.extractfile('core-inputs.tar.gz');h=hashlib.sha256()
        for block in iter(lambda:stream.read(1048576),b''):h.update(block)
        require(h.hexdigest()==control['coreSha256'],'core source package differs')
        expanded=helper.unpack_stream(archive.extractfile('core-inputs.tar.gz'),control['coreMembers'],1073741824)
        helper.unpack_stream(archive.extractfile('extra-inputs.tar.gz'),control['extraMembers'],1073741824-expanded)
    require(sha(B)==PRODUCER,'producer identity differs')
    require(sha(NODE)==helper.NODE_SHA and NODE.resolve()==NODE,'ordinary Node identity differs')
    alias=B.parent/'vj-compiler';require(not alias.exists(),'compiler alias already exists');os.link(B,alias)
    subprocess.run(['git','init','--quiet',str(ROOT)],check=True)
    S.mkdir(parents=True,exist_ok=False)
    apply_control_overlay(control)
    return control

def apply_control_overlay(control):
    overlay={};baseline={**control['coreMembers'],**control['extraMembers']}
    pairs=[(CONTROL/'lib/maintenance'/name,ROOT/'scripts/lib/maintenance'/name)for name in ['bounded_acquisition.py','dependency_archive.py']]
    pairs.extend((CONTROL.parent/'benchmarks/http'/name,BENCH/name)for name in ['package.json','package-lock.json'])
    for source,target in pairs:
        old=sha(target)if target.exists()else None
        require(old==baseline.get(str(target)),'controlled source baseline differs')
        data=source.read_bytes();target.write_bytes(data);overlay[str(target)]={'before':old,'after':sha(target),'controlSource':str(source)}
    require(sha(BENCH/'package.json')==PACKAGE_SHA and sha(BENCH/'package-lock.json')==LOCK_SHA,'controlled Node package identity differs')
    write(S/'verification-tool-overlay.json',overlay)

def native_addon_toolchain(environment):
    identities={}
    for name in ['gcc-12','g++-12']:
        path=Path('/usr/bin')/name
        result=subprocess.run([str(path),'-dumpfullversion','-dumpversion'],env=environment,check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=10,text=True)
        version=result.stdout.strip();require(tuple(int(p)for p in version.split('.')[:2])>=(12,2),'Node24 supported GCC>=12.2 required')
        identities[str(path)]={'resolved':str(path.resolve(strict=True)),'sha256':sha(path),'version':version}
    write(S/'native-addon-toolchain.json',{'status':'supported-node24-gcc-toolchain','tools':identities,'source':'https://raw.githubusercontent.com/nodejs/node/v24.22.1/BUILDING.md'})

def owned(name,command,environment,owner,*,budget=BUDGET,timeout=300,extra=()):
    with(S/(name+'.stdout')).open('x')as out,(S/(name+'.stderr')).open('x')as err:
        # The shared owner keeps its stdout inherited, so redirect only at this boundary.
        saved_out=os.dup(1);saved_err=os.dup(2)
        try:
            os.dup2(out.fileno(),1);os.dup2(err.fileno(),2)
            owner.run_owned(name,command,environment,evidence_root=S,budget_bytes=budget,timeout_seconds=timeout,accounting_roots=extra,working_directory=ROOT)
        finally:os.dup2(saved_out,1);os.dup2(saved_err,2);os.close(saved_out);os.close(saved_err)
    write(S/(name+'-command.json'),{'command':command,'exitCode':0,'budgetBytes':budget,'accountingRoots':[str(p)for p in extra]})

def restore_external(external):
    require(external.stat().st_size<=67108864 and sha(external)==EXTERNAL_SHA,'original verifier dependency archive differs')
    total=0;seen=set()
    with tarfile.open(external)as archive:
        for member in archive:
            path=Path('/')/member.name
            require(member.isfile()and (path==PYTHON/'bin/python3.11'or path.is_relative_to(PYTHON/'lib/python3.11/site-packages/cryptography')),'unexpected verifier input')
            require(path.resolve()==path and '..'not in path.parts and str(path)not in seen,'noncanonical verifier input')
            total+=member.size;require(total<=67108864 and member.size<=16777216,'verifier expansion quota exceeded')
            data=archive.extractfile(member).read();expected=hashlib.sha256(data).hexdigest();path.parent.mkdir(parents=True,exist_ok=True)
            if path.exists():require(path.is_file()and not path.is_symlink()and sha(path)==expected,'installed verifier input differs')
            else:
                with path.open('xb')as stream:stream.write(data)
            path.chmod(member.mode&0o777);os.utime(path,(member.mtime,member.mtime));seen.add(str(path))
    require(len(seen)==187,'original verifier dependency population differs')
    write(S/'frozen-verifier-inputs.json',{'archiveSha256':EXTERNAL_SHA,'restoredInputs':len(seen),'expandedBytes':total})

def node_probe(environment):
    guard=load('kernel_node_guard',ROOT/'scripts/benchmarks/node_execution_contract.py')
    script=S/'nodeIdentity.mjs';script.write_text("console.log(JSON.stringify({platform:process.platform,arch:process.arch,version:process.version,abi:process.versions.modules}));process.stdin.resume();\n")
    with subprocess.Popen([str(NODE),str(script)],env=environment,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)as process:
        try:
            with selectors.DefaultSelector()as selector:
                selector.register(process.stdout,selectors.EVENT_READ);require(bool(selector.select(10)),'Node identity deadline expired')
            kernel=guard.validate_execution(str(NODE),[str(script)],guard.observe_process(process.pid,str(NODE)))
            out,err=process.communicate(b'',timeout=10);value=json.loads(out)
            require(process.returncode==0 and not err and value=={'platform':'linux','arch':'x64','version':'v24.22.1','abi':'137'},'Node identity differs')
            write(S/'node-execution-admission.json',{'status':'passed-native-node-kernel-invocation','kernel':kernel,'identity':value,'nodeSha256':sha(NODE)})
        finally:
            if process.poll()is None:process.kill();process.wait(timeout=5)

def share_retired_prerequisite(environment):
    sys.path.insert(0,str(ROOT/'scripts/lib/maintenance'))
    from repository_lock import repository_lock
    from evidence_request_inputs import usage
    before=usage(T1)['uniqueInodeBytes']+usage(T2)['uniqueInodeBytes']
    require(before<=536870912,'prerequisite restore exceeded its transient quota')
    existing=set(T2.glob('dedup-v2-*.json'))
    command=[sys.executable,'-B','scripts/lib/maintenance/evidence_request_inputs.py','--stage',str(T2)]
    with repository_lock(ROOT)as lock:
        with(S/'prerequisite-sharing.stdout').open('x')as out,(S/'prerequisite-sharing.stderr').open('x')as err:
            result=subprocess.run(command,cwd=ROOT,env=environment,stdout=out,stderr=err,timeout=60,pass_fds=(lock.fileno(),))
        result.check_returncode();created=set(T2.glob('dedup-v2-*.json'))-existing
        require(len(created)==1,'retention receipt population differs');created.pop().rename(S/'prerequisite-sharing-receipt.json')
    after=usage(T1)['uniqueInodeBytes']+usage(T2)['uniqueInodeBytes']
    require(after<=402653184,'retained prerequisite quota exceeded')
    write(S/'prerequisite-sharing-command.json',{'command':command,'exitCode':result.returncode,'beforeUniqueBytes':before,'afterUniqueBytes':after,'originalRawBytesUnchanged':True})

def controller_files(environment,continuation_manifest=None):
    initial=continuation_manifest or T2/'manifest-computation.json'
    expected=PARTIAL_MANIFEST_SHA if continuation_manifest else MANIFEST_SHA
    require(sha(initial)==expected,'native continuation or prerequisite manifest differs')
    (S/'manifest.json').write_bytes(initial.read_bytes());write(S/'anchor-reference.json',{'path':str(initial),'sha256':expected,'gateSha256':GATE_SHA})
    for name in ['acquire_role.py','acquisition_host.py']:
        data=(T2/name).read_text()
        if name=='acquire_role.py':
            require('budget_bytes=298354883'in data,'native controller budget boundary differs');data=data.replace('budget_bytes=298354883','budget_bytes='+str(BUDGET))
            marker="owner.run_owned(role,command,environment,"
            require(marker in data,'native acquisition owner boundary differs');data=data.replace(marker,"if role=='prerequisite':raw.mkdir()\n"+marker)
        (S/name).write_text(data)
    commands={};base=[sys.executable]
    def command(role,script,*args):commands[role]=([*base,'scripts/checks/product/'+script,*map(str,args)],environment)
    gate=(initial.parent if continuation_manifest else S)/'prerequisite/gate.json';source=S/'manifest-prerequisite.json'
    command('prerequisite','check_vj_complete_correctness_gate.py','--manifest',S/'manifest.json','--binary',B,'--target',TARGET,'--output',gate)
    command('paired-computation','acquire_vj_computation_pairs.py','--binary',B,'--node',NODE,'--target',TARGET,'--prerequisite',gate,'--source-evidence-manifest',source,'--evidence',S/'paired-computation')
    command('paired-http','check_http_application_equivalence.py','--vj',B,'--correctness-gate',gate,'--output',S/'paired-http')
    for lane in ['source','program','aot']:command('paired-blog-'+lane,'check_vjblog_application_equivalence.py','--vj',B,'--correctness-gate',gate,'--candidate-correctness','--lane',lane,'--output',S/('paired-blog-'+lane))
    command('paired-worker','check_vjblog_worker_equivalence.py',B,'--gate',gate,'--seed',T2/'blog-source/seed/data/vjblog.db','--node',NODE,'--evidence',S/'paired-worker')
    command('paired-drain','check_vjblog_http_drain.py',B,'--gate',gate,'--seed',T2/'blog-source/seed','--evidence',S/'paired-drain')
    if continuation_manifest:commands={'paired-drain':commands['paired-drain']}
    write(S/'commands.json',commands);write(S/'deadlines.json',{role:DRAIN_DEADLINE if role=='paired-drain'else 300 for role in commands})
    (S/'run_all.py').write_text("from pathlib import Path\nimport json,subprocess,sys\nfrom acquisition_host import run_role\nS=Path(__file__).resolve().parent;prior=S/'manifest.json'\nfor role in json.loads((S/'commands.json').read_text()):\n run_role(role,[sys.executable,'-B',str(S/'acquire_role.py'),role,str(prior)]);prior=S/('manifest-'+role+'.json')\nsubprocess.run([sys.executable,'-B',str(S/'gate.py'),str(prior)],check=True)\n")
    (S/'gate.py').write_text("from pathlib import Path\nimport importlib.util,sys\nROOT=Path('/Users/linkworld01/lab/vj-v2');S=Path(__file__).resolve().parent\np=ROOT/'scripts/lib/maintenance/bounded_acquisition.py';spec=importlib.util.spec_from_file_location('gate_owner',p);owner=importlib.util.module_from_spec(spec);spec.loader.exec_module(owner)\ncmd=[sys.executable,'scripts/checks/product/check_vj_full_replacement_correctness_gate.py','--manifest',sys.argv[1],'--binary',"+repr(str(B))+",'--target',"+repr(TARGET)+",'--output',str(S/'full-replacement-gate.json')]\nowner.run_owned('gate',cmd,"+repr(environment)+",evidence_root=S,budget_bytes="+str(BUDGET)+",timeout_seconds=180)\n")

def official_node_inventory(archive):
    require(archive is not None and archive.stat().st_size<=104857600 and sha(archive)=='6c172a9ab6718f7b801fb5a7bd486af2ee5e32758086a04b84fcce2aa77095e6','official Node distribution differs')
    result={}
    with tarfile.open(archive)as package:
        for member in package:
            if member.isdir():continue
            name=PurePosixPath(member.name);require(not name.is_absolute()and name.parts[0]==NODE_ROOT.name and '..'not in name.parts,'Node distribution path differs')
            path=NODE_ROOT.joinpath(*name.parts[1:]);require(str(path)not in result,'duplicate Node distribution member')
            status=path.lstat();mode=status.st_mode&0o777
            if member.issym():
                require(path.is_symlink()and os.readlink(path)==member.linkname and path.resolve(strict=True).is_relative_to(NODE_ROOT),'installed Node link differs')
                result[str(path)]={'kind':'symlink','target':member.linkname,'mode':mode,'mtimeNs':status.st_mtime_ns}
            else:
                require(member.isfile()or member.islnk(),'unsupported Node distribution member')
                require(path.is_file()and not path.is_symlink(),'installed Node member type differs')
                h=hashlib.sha256()
                with package.extractfile(member)as stream:
                    for block in iter(lambda:stream.read(1048576),b''):h.update(block)
                require(sha(path)==h.hexdigest(),'installed Node distribution bytes changed')
                result[str(path)]={'kind':'file','sha256':h.hexdigest(),'bytes':status.st_size,'mode':mode,'mtimeNs':status.st_mtime_ns}
    actual={str(p)for p in NODE_ROOT.rglob('*')if p.is_file()or p.is_symlink()}
    require(actual==set(result),'installed Node distribution population differs')
    return result

def verify_official_node_unchanged(manifest):
    require({str(p)for p in NODE_ROOT.rglob('*')if p.is_file()or p.is_symlink()}==set(manifest),'Node runtime population changed')
    for name,row in manifest.items():
        path=Path(name)
        require((os.readlink(path)==row['target'])if row['kind']=='symlink'else(not path.is_symlink()and sha(path)==row['sha256']),'Node runtime inputs changed')

def snapshot_producers(inputs):
    directory=S/'producer-snapshots';directory.mkdir()
    references={}
    for original,expected in inputs.items():
        source=Path(original);data=source.read_bytes()
        require(hashlib.sha256(data).hexdigest()==expected,'producer changed before retention')
        target=directory/expected
        if not target.exists():target.write_bytes(data)
        require(sha(target)==expected,'retained producer differs')
        references[original]={'path':str(target),'sha256':expected}
    write(S/'producer-snapshot-references.json',references)
    return references

def verify_retained_dependencies(dep,manifests,frozen):
    require(all(sha(Path(path))==expected for path,expected in frozen.items()),'retained dependency package changed')
    for archive,manifest in manifests:dep.verify_archive(archive,manifest)

def verify_producers(inputs,references):
    for original,expected in inputs.items():
        require(sha(Path(original))==expected and sha(Path(references[original]['path']))==expected,'verification producer inputs changed')

def reconcile_inputs(control,python_files,node_files,node_runtime,dependency_stage=None):
    sys.path.insert(0,str(ROOT/'scripts/checks/product'))
    from correctness_evidence import EvidenceSet,is_acquisition_tool
    evidence=EvidenceSet(S/'manifest-paired-drain.json',B,TARGET)
    covered={**control['coreMembers'],**control['extraMembers']};payloads=[]
    for role,reference in evidence.manifest['cohorts'].items():
        binding=evidence.reference(reference);payload=evidence.cohort(role);payloads.append(payload)
        for relative,expected in payload.files.items():
            covered[str(payload.root/relative)]=expected
            if relative.startswith('inputs/'):covered['/'+relative.removeprefix('inputs/')]=expected
        if 'source-input-reference.json'in payload.files:
            for original,row in payload.read('source-input-reference.json').get('overlays',{}).items():
                require(covered.get(row['path'])==row['sha256'],'retained source overlay identity differs');covered[original]=row['sha256']
    count=0;unique={}
    for payload in payloads:
        for name in ['inputs.json','identities.json','identities-final.json','artifacts.json','artifact-identities.json','generated-inputs.json']:
            if name not in payload.files:continue
            for original,value in payload.read(name).items():
                path=Path(original);expected=value['sha256']if isinstance(value,dict)else value
                if is_acquisition_tool(path):continue  # Cohort already authenticated retained source snapshots.
                require(original not in unique or unique[original]==expected,'consumed dependency generations conflict');unique[original]=expected
                package=python_files if path.is_relative_to(PYTHON)else node_files if path.is_relative_to(MODULES)else node_runtime if path.is_relative_to(NODE_ROOT)else None
                if package is not None:
                    require(original in package and sha(path)==expected,'consumed dependency is not retained by its package')
                    row=package[original]
                    require(row['kind']=='symlink'or row.get('sha256')==expected,'dependency snapshot bytes differ')
                    if isinstance(value,dict):require(value.get('symlinkTarget')==(row.get('target')if row['kind']=='symlink'else None),'dependency snapshot link differs')
                else:require(covered.get(original)==expected,'uncovered consumed input: '+original)
                count+=1
    evidence.verify_unchanged()
    packages=dependency_stage or S
    write(S/'dependency-closure.json',{'status':'all declared non-core consumed inputs retained or bound to immutable official Node package','checkedDeclarations':count,'uniqueInputPaths':len(unique),'cohorts':len(payloads),'pythonSnapshot':str(packages/'dependencies/python-runtime.tar.gz'),'nodeDependencySnapshot':str(packages/'dependencies/node-modules.tar.gz'),'nodeDistribution':str(packages/'dependencies/official-node-runtime.json'),'coreSourceBundleSha256':BUNDLE_SHA,'producerSnapshotReferences':{'path':str(S/'producer-snapshot-references.json'),'sha256':sha(S/'producer-snapshot-references.json')},'dependencyPackageInputs':{'path':str(S/'dependency-package-inputs.json'),'sha256':sha(S/'dependency-package-inputs.json')}})

def main(bundle,external,node_archive=None):
    require(sys.platform=='linux'and platform.machine()=='x86_64','native Linux x86 acquisition required')
    require(Path(sys.executable).resolve()==PYTHON/'bin/python3.11'and sha(Path(sys.executable).resolve())=='9e23d00f8ab84fc52db8753635799aaa5fc94b8260601d65cc6100d2ec896cea','frozen native verifier interpreter required')
    control=unpack(bundle);owner=load('parity_owner',ROOT/'scripts/lib/maintenance/bounded_acquisition.py');dep=load('dependency_packages',ROOT/'scripts/lib/maintenance/dependency_archive.py')
    environment={'PATH':str(NODE_ROOT/'bin')+':'+str(PYTHON/'bin')+':/usr/local/bin:/usr/bin:/bin','HOME':str(BENCH/'.cache/home'),'LANG':'C.UTF-8','TMPDIR':str(BENCH/'.cache/tmp'),'PYTHONDONTWRITEBYTECODE':'1','VJ_ALLOW_CANDIDATE_CORRECTNESS':'1','VJ_STARTUP_TRACE_MAX_BYTES':'4194304','VJ_STARTUP_TRACE_MAX_EVENTS':'32768'}
    Path(environment['HOME']).mkdir(parents=True);Path(environment['TMPDIR']).mkdir(parents=True)
    write(S/'budget.json',{'status':'active; correctness-only acquisition','retainedBudgetBytes':BUDGET,'liveStopBytes':BUDGET-33554432,'setupCombinedBudgetBytes':1073741824,'dependencySnapshotMaxCompressedBytes':134217728,'dependencySnapshotMaxExpandedBytes':536870912,'nodeComparisons':'correctness only; no performance'})
    write(S/'authorization.json',{'authorized':True,'scope':'nine computation pair cases and six HTTP/Blog/worker/drain cohorts; no performance','basis':'human explicitly approved both groups and all routine goal-aligned verification; no architecture decision'})
    require(sha(BENCH/'package.json')==PACKAGE_SHA and sha(BENCH/'package-lock.json')==LOCK_SHA,'Node package identities differ')
    setup_env={**environment,'PIP_CACHE_DIR':str(BENCH/'.cache/pip'),'npm_config_cache':str(BENCH/'.cache/npm'),'PYTHON':str(PYTHON/'bin/python3.11'),'CC':'/usr/bin/gcc-12','CXX':'/usr/bin/g++-12'}
    native_addon_toolchain(setup_env)
    setup_roots=(PYTHON,BENCH,NODE_ROOT)
    owned('python-dependencies',[sys.executable,'-B','-m','pip','install','--no-deps','--no-compile','cryptography==49.0.0','cffi==2.1.1','pycparser==3.12'],setup_env,owner,budget=1073741824,extra=setup_roots)
    restore_external(external)
    require(sha(T2/'vj-prerequisite.json')==GATE_SHA,'native prerequisite gate differs')
    sys.path.insert(0,str(ROOT/'scripts/checks/product'))
    from check_vj_complete_correctness_gate import authenticate_prerequisite
    prior=authenticate_prerequisite(T2/'vj-prerequisite.json',B,TARGET);prior.verify_unchanged();node_probe(environment)
    share_retired_prerequisite(environment);prior.verify_unchanged()
    owned('node-dependencies',[str(NODE_ROOT/'bin/npm'),'--prefix',str(BENCH),'ci','--no-audit','--no-fund'],setup_env,owner,budget=1073741824,extra=setup_roots)
    owned('stable-python-caches',[sys.executable,'-B','-m','compileall','-q','--invalidation-mode','checked-hash',str(PYTHON/'lib/python3.11/site-packages/cffi'),str(PYTHON/'lib/python3.11/site-packages/pycparser')],environment,owner,budget=1073741824,extra=setup_roots)
    prior.verify_unchanged();require(MODULES.is_dir()and not MODULES.is_symlink(),'Linux Node dependency namespace missing')
    dependencies=S/'dependencies';dependencies.mkdir();allowed=[PYTHON,MODULES,NODE_ROOT]
    (S/'capture_dependencies.py').write_text("from pathlib import Path\nimport sys\nsys.path.insert(0,"+repr(str(ROOT/'scripts/lib/maintenance'))+")\nfrom dependency_archive import capture\nallowed="+repr([str(p)for p in allowed])+"\nfor root,name in "+repr([(str(PYTHON),'python-runtime'),(str(MODULES),'node-modules')])+":\n capture(Path(root),Path("+repr(str(dependencies))+ ")/(name+'.tar.gz'),allowed_roots=allowed,max_expanded=536870912,max_compressed=134217728)\n")
    owned('dependency-snapshots',[sys.executable,'-B',str(S/'capture_dependencies.py')],environment,owner,budget=1073741824,extra=setup_roots,timeout=300)
    python_manifest=json.loads((dependencies/'python-runtime.tar.gz.json').read_text());node_manifest=json.loads((dependencies/'node-modules.tar.gz.json').read_text())
    node_runtime=official_node_inventory(node_archive);write(dependencies/'official-node-runtime.json',{'archiveUrl':'https://nodejs.org/dist/v24.22.1/node-v24.22.1-linux-x64.tar.xz','archiveSha256':'6c172a9ab6718f7b801fb5a7bd486af2ee5e32758086a04b84fcce2aa77095e6','nodeSha256':sha(NODE),'files':node_runtime})
    dependency_manifests=[(dependencies/'python-runtime.tar.gz',python_manifest),(dependencies/'node-modules.tar.gz',node_manifest)]
    frozen_dependencies={str(path):sha(path)for path in dependencies.iterdir()}
    write(S/'dependency-package-inputs.json',frozen_dependencies)
    controller_files(environment)
    producer_inputs={str(p):sha(p)for p in [Path(__file__).resolve(),ROOT/'scripts/lib/maintenance/bounded_acquisition.py',ROOT/'scripts/lib/maintenance/dependency_archive.py',ROOT/'scripts/lib/maintenance/repository_lock.py',BENCH/'package.json',BENCH/'package-lock.json',S/'native-addon-toolchain.json',S/'verification-tool-overlay.json',S/'acquire_role.py',S/'acquisition_host.py',S/'run_all.py',S/'gate.py',S/'commands.json',S/'deadlines.json',S/'manifest.json',S/'anchor-reference.json',S/'authorization.json',S/'frozen-verifier-inputs.json',S/'capture_dependencies.py',S/'dependency-package-inputs.json']}
    write(S/'producer-inputs.json',producer_inputs)
    producer_references=snapshot_producers(producer_inputs)
    reference_sha=sha(S/'producer-snapshot-references.json')
    owned('paired-workloads',[sys.executable,'-B',str(S/'run_all.py')],environment,owner,budget=1073741824,extra=setup_roots,timeout=2100)
    require(dep.inventory(PYTHON,dep.roots(allowed))==python_manifest['files']and dep.inventory(MODULES,dep.roots(allowed))==node_manifest['files'],'dependency generation changed during pairing')
    verify_official_node_unchanged(node_runtime)
    prior.verify_unchanged();require(json.loads((S/'full-replacement-gate.json').read_text())['status']=='passed-full-replacement-correctness','full replacement gate did not pass')
    verify_retained_dependencies(dep,dependency_manifests,frozen_dependencies)
    verify_producers(producer_inputs,producer_references)
    require(sha(S/'producer-snapshot-references.json')==reference_sha,'producer snapshot references changed')
    reconcile_inputs(control,python_manifest['files'],node_manifest['files'],node_runtime)
    write(S/'state.json',{'status':'complete-native-correctness-pairs-and-input-closure; independent review pending','fullReplacementGate':True,'performance':'unknown','producerSha256':PRODUCER})
    print('Native correctness pairing and dependency snapshots completed; no performance claim.')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--bundle',type=Path,required=True);parser.add_argument('--verifier-inputs',type=Path,required=True);parser.add_argument('--node-distribution',type=Path,required=True);args=parser.parse_args();main(args.bundle,args.verifier_inputs,args.node_distribution)
