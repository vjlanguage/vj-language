"""Authenticate portable, lossless current-owner Blog concurrency evidence."""
from __future__ import annotations

import importlib.util
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys

from correctness_evidence import ROOT, digest, require
from blog_concurrency_packet import PROFILES, PacketContext, validate_acquisition
from correctness_module_pins import pin_receipt

sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
from acquire_correctness_receipt import verify_receipt

REQUIRED_SCRIPTS = (
    'scripts/benchmarks/run_vjblog_api_baseline.mjs',
    'scripts/benchmarks/server_port_plan.mjs',
    'scripts/benchmarks/vjblog_response_contract.mjs',
    'scripts/benchmarks/vjblog_mutation_contract.mjs',
    'scripts/benchmarks/vjblog_admin_read_contract.mjs',
    'scripts/benchmarks/sqlite_profile_contract.mjs',
    'scripts/benchmarks/process_metrics.mjs',
    'scripts/benchmarks/node_execution_contract.mjs',
    'scripts/benchmarks/node_execution_contract.py',
    'scripts/maintenance/archive_owned_database.py',
)


def read_json(path: Path):
    return json.loads(path.read_bytes())


def execution_guard():
    path = ROOT / 'scripts/benchmarks/node_execution_contract.py'
    spec = importlib.util.spec_from_file_location('current_blog_node_execution', path)
    require(spec is not None and spec.loader is not None, 'Node execution guard unavailable')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def authenticate_payload(evidence, reference):
    """Authenticate an immutable packet, including its complete member set."""
    require(isinstance(reference, dict) and set(reference) == {"root", "inventory", "contract"},
            "required Blog concurrency evidence is missing")
    root = Path(reference["root"])
    require(root.is_absolute() and root.resolve(strict=True) == root and root.is_dir(),
            "Blog concurrency root is noncanonical")
    inventory = evidence.reference(reference["inventory"])
    require(isinstance(inventory, dict) and bool(inventory) and len(inventory) <= 10000,
            "Blog concurrency inventory is incomplete")
    population = list(root.rglob("*"))
    require(not any(path.is_symlink() for path in population) and
            {path.relative_to(root).as_posix() for path in population if path.is_file()} == set(inventory),
            "Blog concurrency member set differs")
    total = 0
    for name, record in inventory.items():
        relative = PurePosixPath(name)
        require(not relative.is_absolute() and relative.as_posix() == name and
                all(part not in {".", ".."} for part in relative.parts),
                "Blog concurrency payload escapes its root")
        path = root / name
        require(set(record) == {"sha256", "bytes"} and type(record["bytes"]) is int and
                0 <= record["bytes"] <= 134217728 and path.stat().st_size == record["bytes"],
                "Blog concurrency payload size differs")
        total += record["bytes"]
        require(total <= 134217728, "Blog concurrency packet exceeds its quota")
        evidence.track(path, record["sha256"])
        require(digest(path) == record["sha256"], "Blog concurrency payload bytes differ")
    evidence.payloads.append((root, set(inventory)))
    return root


def authenticate_profile_payloads(evidence, reference, metadata_root):
    """Bind each independently acquired profile without rewriting its paths."""
    profiles = reference.get('profilePayloads')
    require(isinstance(profiles, dict) and set(profiles) == set(PROFILES),
            'Blog concurrency profile payload population differs')
    roots = {}
    authenticated = {}
    total = sum(path.stat().st_size for path in metadata_root.rglob('*') if path.is_file())
    for name in PROFILES:
        item = profiles[name]
        require(isinstance(item, dict) and set(item) == {'root', 'inventory'},
                'Blog concurrency profile payload reference differs')
        require(item['root'] not in authenticated, 'Blog concurrency profile roots must be independent')
        inventory = evidence.reference(item['inventory'])
        require(isinstance(inventory, dict) and all(isinstance(row, dict)
                and type(row.get('bytes')) is int and row['bytes'] >= 0 for row in inventory.values()),
                'Blog concurrency profile inventory differs')
        total += sum(row['bytes'] for row in inventory.values())
        require(total <= 134217728, 'Blog concurrency profile payloads exceed quota')
        roots[name] = authenticate_payload(evidence, {**item, 'contract': reference['contract']})
        authenticated[item['root']] = (item, roots[name])
    all_roots = [metadata_root, *(root for _, root in authenticated.values())]
    require(all(not a.is_relative_to(b) and not b.is_relative_to(a)
                for i, a in enumerate(all_roots) for b in all_roots[i + 1:]),
            'Blog concurrency payload roots overlap')
    return roots


def application_inputs(evidence, contract):
    inputs = evidence.reference(contract['applicationInputs'])
    application = ROOT / 'benchmarks/http'
    paths = list(application.rglob('*'))
    expected = {str(path) for path in paths if path.is_file()
                and 'node_modules' not in path.relative_to(application).parts}
    expected.update(str(ROOT / name) for name in REQUIRED_SCRIPTS)
    require(isinstance(inputs, dict) and set(inputs) == expected,
            'Blog current application input population differs')
    for name, expected_sha in inputs.items():
        path = Path(name)
        evidence.track(path, expected_sha)
        require(not path.is_symlink() and digest(path) == expected_sha,
                'Blog current application graph differs: ' + name)
    return inputs


def sdk_inputs(evidence, contract):
    descriptor = evidence.reference(contract['dependencyInputs'])
    require(descriptor.get('schema') == 'vj.node-installed-dependencies/v1',
            'Current installed Node dependency inventory required')
    root = Path(descriptor['root'])
    require(root.is_absolute() and not root.is_symlink() and root.resolve(strict=True) == root
            and root.is_dir(), 'Node dependency root is noncanonical')
    files = descriptor['files']
    paths = list(root.rglob('*'))
    actual = {p.relative_to(root).as_posix() for p in paths if p.is_file() or p.is_symlink()}
    require(isinstance(files, dict) and bool(files) and len(files) <= 20000 and actual == set(files),
            'Installed Node dependency member set differs')
    total = 0
    for name, record in files.items():
        relative = PurePosixPath(name)
        require(not relative.is_absolute() and relative.as_posix() == name and
                all(part not in {'.', '..'} for part in relative.parts), 'Node dependency path escapes root')
        path = root / name
        if record.get('kind') == 'symlink':
            require(set(record) == {'kind', 'target', 'resolvedPath', 'resolvedSha256'} and path.is_symlink(),
                    'Node dependency link identity is incomplete')
            resolved = path.resolve(strict=True)
            require(str(resolved) == record['resolvedPath'] and resolved.is_file()
                    and digest(resolved) == record['resolvedSha256'], 'Node dependency resolved link bytes differ')
            evidence.track(resolved, record['resolvedSha256'])
            evidence.track_link(resolved, None)
            require(os.readlink(path) == record['target'], 'Node dependency link target differs')
            evidence.track_link(path, record['target'], resolved=resolved)
        else:
            require(set(record) == {'kind', 'sha256', 'bytes'} and record['kind'] == 'file'
                    and not path.is_symlink() and path.is_file() and type(record['bytes']) is int
                    and 0 <= record['bytes'] <= 134217728 and path.stat().st_size == record['bytes'],
                    'Node dependency file size/type differs')
            total += record['bytes']
            require(total <= 536870912, 'Node dependencies exceed SDK quota')
            evidence.track(path, record['sha256'])
            evidence.track_link(path, None)
            require(digest(path) == record['sha256'], 'Node dependency file bytes differ')
    evidence.track_input_tree(root, actual)
    return descriptor


def runtime_identity(evidence, contract):
    require(contract.get('schema') == 'vj.blog-concurrency-contract/v1'
            and contract.get('producerSha256') == evidence.producer_sha256
            and contract.get('binary') == str(evidence.binary)
            and contract.get('targetTriple') == evidence.target,
            'Blog current producer or target identity differs')
    node = contract['node']
    path = Path(node['binary'])
    require(path.is_absolute() and path.resolve(strict=True) == path and path.is_file()
            and not path.is_symlink() and digest(path) == node['sha256'], 'Node SDK binary identity differs')
    evidence.track(path, node['sha256'])
    guard = execution_guard()
    require(guard.elf_identity(path) == guard.elf_identity(evidence.binary),
            'Node and VJ target ELF identities differ')
    version = subprocess.run([str(path), '--version'], env={'PATH': str(path.parent) + ':/usr/bin:/bin', 'LANG': 'C.UTF-8'},
                             check=True, capture_output=True, timeout=15)
    require(version.stdout.decode().strip() == node['version'], 'Node SDK version differs')
    return path, guard


def check(evidence, *, package_root=None):
    reference = evidence.manifest.get('blogConcurrency')
    require(isinstance(reference, dict), 'required Blog concurrency evidence is missing')
    require(set(reference) == {'root', 'inventory', 'contract', 'profilePayloads', 'profileReceipts', 'snapshots'},
            'required Blog concurrency evidence is missing')
    root = authenticate_payload(evidence, {key: reference[key] for key in ('root', 'inventory', 'contract')})
    profile_roots = authenticate_profile_payloads(evidence, reference, root)
    snapshots = evidence.reference(reference['snapshots'])
    package = package_root or ROOT / 'vjblog'
    require(set(reference['profileReceipts']) == set(PROFILES), 'Blog profile receipt population differs')
    for profile in PROFILES:
        ref = reference['profileReceipts'][profile]
        receipt, command = pin_receipt(evidence, ref, snapshots)
        verify_receipt(Path(ref['path']), evidence.binary, retained_tool_snapshots=snapshots, evidence=evidence)
        require(Path(receipt['payloadRoot']) == profile_roots[profile] and
                len(command) > 1 and Path(command[1]).resolve() == ROOT / 'scripts/maintenance/acquire_current_arm64_blog_concurrency.py' and
                command.count('--profile') == 1 and command[command.index('--profile') + 1] == profile and
                command.count('--stage') == 1 and Path(command[command.index('--stage') + 1]).resolve() == profile_roots[profile],
                'Blog profile acquisition ownership differs')
        if '--package-root' in command:
            require(command.count('--package-root') == 1 and
                    Path(command[command.index('--package-root') + 1]).resolve(strict=True) == package,
                    'Blog profile acquisition package differs')
        else:
            require(package == ROOT / 'vjblog', 'frozen Blog profile package missing')
    contract = evidence.reference(reference['contract'])
    state = read_json(root / 'state.json')
    require(state.get('producerSha256') == evidence.producer_sha256
            and state.get('targetTriple') == evidence.target
            and state.get('serverRounds') == {name: 8 for name in PROFILES}
            and state.get('validatedLoadResponses') == 262144
            and state.get('performance') == 'not acquired',
            'Blog concurrency producer, population or correctness boundary differs')
    applications = application_inputs(evidence, contract)
    dependencies = sdk_inputs(evidence, contract)
    node, guard = runtime_identity(evidence, contract)
    require(state.get('nodeSha256') == contract['node']['sha256'], 'Blog concurrency Node identity differs')
    inputs = read_json(root / 'producer-inputs.json')
    snapshots = read_json(root / 'producer-snapshot-references.json')
    require(set(inputs) == set(snapshots) and set(applications) <= set(inputs),
            'Blog concurrency current application inputs are missing')
    for name, expected in inputs.items():
        record = snapshots[name]
        retained = Path(record['path'])
        require(record['sha256'] == expected and retained.resolve(strict=True) == retained
                and retained.is_relative_to(root / 'producer-snapshots') and not retained.is_symlink()
                and digest(retained) == expected, 'Blog concurrency acquisition snapshot differs')
        evidence.track(retained, expected)
        if name in applications:
            require(expected == applications[name], 'Blog application and producer source inventories differ')
        evidence.track(Path(name), expected)
        require(digest(Path(name)) == expected, 'Blog concurrency current producer source differs')
    generations = set()
    collector = ROOT / 'scripts/benchmarks/run_vjblog_api_baseline.mjs'
    for profile in PROFILES:
        stage = profile_roots[profile]
        runtime = PacketContext(ROOT, stage, evidence.binary, node, contract['node']['version'],
                                guard.validate_execution, generations, package)
        report_path = stage / profile / 'results.json'
        report = read_json(report_path)
        result = subprocess.run([str(node), str(collector), '--replay', str(report_path)],
                env={'PATH': str(node.parent) + ':/usr/bin:/bin', 'LANG': 'C.UTF-8'},
                cwd=ROOT, check=True, capture_output=True, timeout=60)
        replay = json.loads(result.stdout)
        require(set(replay) == {'schema', 'validatedResponses', 'serverRounds', 'committedStates'}
                and replay['schema'] == 'vj-blog-response-replay/v2' and replay['validatedResponses'] == 65536
                and replay['serverRounds'] == 8, 'Blog concurrency raw business response replay differs')
        require(validate_acquisition(runtime, report, profile, replay['committedStates']) == 8,
                'Blog concurrency matrix differs')
    return {'profiles': 4, 'lanes': 4, 'concurrencies': [1, 16], 'serverRounds': 32,
            'validatedResponses': 262144, 'databaseArchives': 32, 'performance': 'not acquired',
            'targetTriple': evidence.target, 'applicationInputs': applications,
            'node': contract['node'], 'dependencyFiles': len(dependencies['files'])}
