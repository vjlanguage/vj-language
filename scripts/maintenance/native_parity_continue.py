#!/usr/bin/env python3
"""Continue an authenticated native correctness acquisition without rerunning passed roles."""
from pathlib import Path,PurePosixPath
import argparse,importlib.util,json,platform,stat,sys,zipfile

HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('native_parity',HERE/'native_parity.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
PARTIAL=m.ROOT/'docs/plan/evidence/current-native-linux-x86-d73-parity-20261026T2'
STAGE=m.ROOT/'docs/plan/evidence/current-native-linux-x86-d73-parity-20261026T4'
STAGE_BUDGET=134217728
PARTIAL_ARCHIVE_SHA='7077a8cc3d9e62b5b5e8b0a605fe3b941a2430e32fda1ffac6f2a8541c878c19'
PARTIAL_ARCHIVE_BYTES=151287860


def restore_partial(archive,*,destination=None,expected_bytes=None,expected_sha=None,expanded_budget=536870912):
    target_root=PARTIAL if destination is None else destination
    byte_count=PARTIAL_ARCHIVE_BYTES if expected_bytes is None else expected_bytes
    archive_sha=PARTIAL_ARCHIVE_SHA if expected_sha is None else expected_sha
    m.require(type(expanded_budget)is int and 0<expanded_budget<=536870912,'invalid packet expansion budget')
    m.require(archive is not None and archive.stat().st_size==byte_count and m.sha(archive)==archive_sha,'partial ZIP identity differs')
    m.require(not target_root.exists()and target_root.parent.resolve(strict=True)==target_root.parent,'partial restore namespace is not fresh/canonical')
    with zipfile.ZipFile(archive)as package:
        members=package.infolist();m.require(len(members)<=10000 and sum(row.file_size for row in members)<=expanded_budget,'partial restore quota exceeded')
        seen=set()
        for row in members:
            name=PurePosixPath(row.filename);mode=row.external_attr>>16
            m.require(not name.is_absolute()and name.as_posix()==row.filename.rstrip('/')and all(part not in('.','..')for part in name.parts)and str(name)not in seen,'unsafe or duplicate partial ZIP path')
            m.require(stat.S_IFMT(mode)in(0,stat.S_IFDIR if row.is_dir()else stat.S_IFREG)and row.file_size<=134217728,'unsupported partial ZIP member')
            seen.add(str(name))
        target_root.mkdir()
        for row in members:
            path=target_root/row.filename
            if row.is_dir():path.mkdir(parents=True,exist_ok=True);continue
            path.parent.mkdir(parents=True,exist_ok=True)
            with package.open(row)as source,path.open('xb')as target:
                for block in iter(lambda:source.read(1048576),b''):target.write(block)
            mode=(row.external_attr>>16)&0o777
            if mode:path.chmod(mode)


def authenticate_retained_producers(partial):
    inputs=json.loads((partial/'producer-inputs.json').read_text())
    refs=json.loads((partial/'producer-snapshot-references.json').read_text())
    m.require(set(inputs)==set(refs),'partial producer snapshot population differs')
    for original,expected in inputs.items():
        row=refs[original];path=Path(row['path'])
        m.require(row['sha256']==expected and path.resolve(strict=True)==path and path.is_relative_to(partial/'producer-snapshots')and m.sha(path)==expected,'partial producer snapshot differs')


def recover_omitted_input_copies(partial,initial,node_manifest):
    """Recover only transport-omitted input copies from their exact retained package."""
    recovered=[]
    for ref in json.loads(initial.read_text())['cohorts'].values():
        binding_path=Path(ref['path']);m.require(m.sha(binding_path)==ref['sha256'],'partial binding differs')
        binding=json.loads(binding_path.read_text());root=Path(binding['evidenceRoot'])
        if not root.is_relative_to(partial):continue
        m.require(root.resolve(strict=True)==root,'partial payload root is noncanonical')
        for relative,expected in binding['files'].items():
            destination=root/relative
            if destination.is_file():continue
            m.require(relative.startswith('inputs/'),'missing raw result cannot be reconstructed')
            original=Path('/')/relative.removeprefix('inputs/')
            row=node_manifest['files'].get(str(original),{})
            m.require(original.is_relative_to(m.MODULES)and original.resolve(strict=True)==original and row.get('kind')=='file'and row.get('sha256')==expected and m.sha(original)==expected,'missing input is not present in its authenticated package')
            m.require(not destination.exists()and not destination.is_symlink()and destination.parent.resolve().is_relative_to(root),'missing input target is not fresh/canonical')
            destination.parent.mkdir(parents=True,exist_ok=True)
            with original.open('rb')as source,destination.open('xb')as target:
                for block in iter(lambda:source.read(1048576),b''):target.write(block)
            m.require(m.sha(destination)==expected,'recovered input copy differs')
            recovered.append({'path':str(destination),'source':str(original),'sha256':expected})
    return recovered


def main(bundle,node_archive,partial_archive=None,bootstrap_receipt=None):
    m.require(sys.platform=='linux'and platform.machine()=='x86_64','native Linux x86 continuation required')
    m.require(Path(sys.executable).resolve()==m.PYTHON/'bin/python3.11'and m.sha(Path(sys.executable).resolve())=='9e23d00f8ab84fc52db8753635799aaa5fc94b8260601d65cc6100d2ec896cea','frozen verifier interpreter required')
    restore_partial(partial_archive)
    initial=PARTIAL/'manifest-paired-worker.json'
    m.require(m.sha(initial)==m.PARTIAL_MANIFEST_SHA,'partial manifest differs')
    authenticate_retained_producers(PARTIAL)
    m.S=STAGE;m.BUDGET=STAGE_BUDGET
    control=m.unpack(bundle)
    owner=m.load('continuation_owner',m.ROOT/'scripts/lib/maintenance/bounded_acquisition.py')
    dep=m.load('continuation_packages',m.ROOT/'scripts/lib/maintenance/dependency_archive.py')
    dependencies=PARTIAL/'dependencies'
    frozen=json.loads((PARTIAL/'dependency-package-inputs.json').read_text())
    m.require(set(frozen)=={str(path)for path in dependencies.iterdir()},'partial dependency package population differs')
    manifests=[(dependencies/(name+'.tar.gz'),json.loads((dependencies/(name+'.tar.gz.json')).read_text()))for name in ['python-runtime','node-modules']]
    m.verify_retained_dependencies(dep,manifests,frozen)
    bootstrap=json.loads(bootstrap_receipt.read_text())
    m.require(bootstrap.get('status')=='frozen-verifier-restored-to-empty-isolated-prefix'and bootstrap.get('bootstrapSourceSha256')==m.sha(HERE/'native_parity_bootstrap.py')and bootstrap.get('partialZipSha256')==PARTIAL_ARCHIVE_SHA and bootstrap.get('dependencyArchiveSha256')==manifests[0][1]['archiveSha256']and bootstrap.get('overwrittenFiles')==0,'frozen verifier bootstrap differs')
    m.write(STAGE/'python-bootstrap.json',bootstrap)
    # The two expanded512MiB caps plus the fixed201,757,420-byte Node root
    # remain below the declared1.25GiB restore envelope; no installer runs.
    allowed=[m.PYTHON,m.MODULES,m.NODE_ROOT]
    m.MODULES.mkdir(parents=True,exist_ok=True)
    for archive,manifest in manifests:
        dep.restore(archive,manifest,allowed_roots=allowed,max_expanded=536870912)
    recovered=recover_omitted_input_copies(PARTIAL,initial,manifests[1][1])
    node_runtime=m.official_node_inventory(node_archive)
    retained_node=json.loads((dependencies/'official-node-runtime.json').read_text())
    m.require(node_runtime==retained_node['files'],'restored official Node generation differs')
    environment={'PATH':str(m.NODE_ROOT/'bin')+':'+str(m.PYTHON/'bin')+':/usr/local/bin:/usr/bin:/bin','HOME':str(m.BENCH/'.cache/home'),'TMPDIR':str(m.BENCH/'.cache/tmp'),'LANG':'C.UTF-8','PYTHONDONTWRITEBYTECODE':'1','VJ_ALLOW_CANDIDATE_CORRECTNESS':'1','VJ_STARTUP_TRACE_MAX_BYTES':'4194304','VJ_STARTUP_TRACE_MAX_EVENTS':'32768'}
    Path(environment['HOME']).mkdir(parents=True,exist_ok=True);Path(environment['TMPDIR']).mkdir(parents=True,exist_ok=True)
    m.write(STAGE/'budget.json',{'status':'active-correctness-continuation','retainedStageBudgetBytes':STAGE_BUDGET,'retirementReserveBytes':33554432,'retainedPartialBudgetBytes':536870912,'runtimeCombinedBudgetBytes':1073741824,'expandedRestoreBudgetBytes':1342177280,'drainDeadlineSeconds':m.DRAIN_DEADLINE,'outerDeadlineSeconds':2100,'performance':'unknown'})
    m.write(STAGE/'authorization.json',{'scope':'already-authorized drain correctness and full replacement verification; reuse authenticated successful cohorts','performance':'not run'})
    m.write(STAGE/'dependency-package-inputs.json',frozen)
    m.write(STAGE/'dependency-restore.json',{'status':'verified-exact-captured-generation','archives':{str(path):m.sha(path)for path,_ in manifests},'partialManifestSha256':m.PARTIAL_MANIFEST_SHA,'expandedBytes':sum(value['expandedBytes']for _,value in manifests),'installersRun':False,'transportOmittedInputCopiesRecovered':recovered,'rawResultsRegenerated':False})
    sys.path.insert(0,str(m.ROOT/'scripts/checks/product'))
    from check_vj_complete_correctness_gate import authenticate_prerequisite
    from correctness_evidence import EvidenceSet
    prior=authenticate_prerequisite(m.T2/'vj-prerequisite.json',m.B,m.TARGET)
    partial=EvidenceSet(initial,m.B,m.TARGET)
    for role in partial.manifest['cohorts']:partial.cohort(role)
    partial.verify_unchanged();prior.verify_unchanged()
    m.node_probe(environment);m.share_retired_prerequisite(environment)
    m.controller_files(environment,continuation_manifest=initial)
    producer_inputs={str(path):m.sha(path)for path in [Path(__file__).resolve(),HERE/'native_parity.py',HERE/'native_parity_bootstrap.py',m.ROOT/'scripts/lib/maintenance/bounded_acquisition.py',m.ROOT/'scripts/lib/maintenance/dependency_archive.py',m.ROOT/'scripts/lib/maintenance/repository_lock.py',m.BENCH/'package.json',m.BENCH/'package-lock.json',STAGE/'acquire_role.py',STAGE/'acquisition_host.py',STAGE/'run_all.py',STAGE/'gate.py',STAGE/'commands.json',STAGE/'deadlines.json',STAGE/'manifest.json',STAGE/'anchor-reference.json',STAGE/'authorization.json',STAGE/'budget.json',STAGE/'dependency-package-inputs.json',STAGE/'dependency-restore.json',STAGE/'verification-tool-overlay.json',STAGE/'python-bootstrap.json']}
    m.write(STAGE/'producer-inputs.json',producer_inputs)
    refs=m.snapshot_producers(producer_inputs);refs_sha=m.sha(STAGE/'producer-snapshot-references.json')
    m.owned('paired-workloads',[sys.executable,'-B',str(STAGE/'run_all.py')],environment,owner,budget=1073741824,timeout=2100,extra=(m.PYTHON,m.BENCH,m.NODE_ROOT))
    m.require(dep.inventory(m.PYTHON,dep.roots(allowed))==manifests[0][1]['files']and dep.inventory(m.MODULES,dep.roots(allowed))==manifests[1][1]['files'],'restored dependency inputs changed')
    m.verify_retained_dependencies(dep,manifests,frozen);m.verify_official_node_unchanged(node_runtime)
    authenticate_retained_producers(PARTIAL);prior.verify_unchanged();partial.verify_unchanged()
    m.verify_producers(producer_inputs,refs)
    m.require(m.sha(STAGE/'producer-snapshot-references.json')==refs_sha,'continuation producer references changed')
    m.require(json.loads((STAGE/'full-replacement-gate.json').read_text())['status']=='passed-full-replacement-correctness','full gate did not pass')
    m.reconcile_inputs(control,manifests[0][1]['files'],manifests[1][1]['files'],node_runtime,dependency_stage=PARTIAL)
    m.write(STAGE/'state.json',{'status':'native-continuation-complete; independent review pending','fullReplacementGate':True,'producerSha256':m.PRODUCER,'partialManifestSha256':m.PARTIAL_MANIFEST_SHA,'performance':'unknown'})
    print('Native drain continuation and full correctness gate completed; no performance claim.')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--bundle',type=Path,required=True);parser.add_argument('--node-distribution',type=Path,required=True);parser.add_argument('--partial-archive',type=Path,required=True);parser.add_argument('--bootstrap-receipt',type=Path,required=True);args=parser.parse_args();main(args.bundle,args.node_distribution,args.partial_archive,args.bootstrap_receipt)
