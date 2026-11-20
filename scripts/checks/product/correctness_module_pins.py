"""Pin immutable acquisition evidence for independently owned modules."""
from pathlib import Path

from correctness_evidence import digest, is_acquisition_tool, require
from check_vj_service_correctness import is_module_scoped_input, product_source_inventory

ROOT = Path(__file__).resolve().parents[3]


def option(command: list[str], name: str) -> str:
    locations = [index for index, value in enumerate(command) if value == name]
    require(len(locations) == 1 and locations[0] + 1 < len(command), 'acquisition command option differs')
    return command[locations[0] + 1]


def pin_receipt(evidence, ref, snapshots):
    receipt = evidence.reference(ref)
    records = {key: evidence.reference(receipt[key]) for key in
               ("inputsBefore", "inputsAfter", "sourceBefore", "sourceAfter", "command",
                "retirement", "payloadInventory")}
    recorded_sources = records["sourceBefore"]
    require(recorded_sources == records["sourceAfter"] and
            (recorded_sources == evidence.sources or
             product_source_inventory(recorded_sources) == evidence.sources),
            "HTTP receipt source inventory differs")
    root = Path(receipt["payloadRoot"])
    for name, expected in records["payloadInventory"].items():
        evidence.track(root / name, expected)
    evidence.payloads.append((root, set(records["payloadInventory"])))
    arguments = records["command"]["command"]
    owned_tests = {(Path(value) if Path(value).is_absolute() else ROOT / value).resolve()
                   for value in arguments if not value.startswith('-')}
    evidence.owned_module_inputs = {path for path in owned_tests if is_module_scoped_input(path)}
    for name, expected in records["inputsBefore"].items():
        if evidence.sources.get(name) == expected:
            continue
        path = Path(name)
        if name in records["sourceBefore"] and is_module_scoped_input(path) and path.resolve() not in owned_tests:
            continue
        if is_acquisition_tool(path) and digest(path) != expected:
            snapshot = snapshots.get(expected, {})
            require(snapshot.get("sha256") == expected, "HTTP historical tool snapshot differs")
            path = Path(snapshot["path"])
        evidence.track(path, expected)
    return receipt, records["command"]["command"]


def pin_lease(evidence, receipt: Path, gate: Path, snapshots):
    key = (receipt, gate)
    if not hasattr(evidence, "verified_http_leases"):
        evidence.verified_http_leases = set()
    if key in evidence.verified_http_leases:
        return
    from prerequisite_lease import verify as verify_lease
    lease = verify_lease(receipt, evidence.binary, gate, snapshots=snapshots)
    owned_inputs = evidence.owned_module_inputs
    try:
        pin_receipt(evidence, {"path": str(receipt), "sha256": digest(receipt)}, snapshots)
    finally:
        evidence.owned_module_inputs = owned_inputs
    source_ref = snapshots.get('__test_sources__')
    test_sources = {}
    if source_ref is not None:
        test_sources = evidence.reference(source_ref)
    for name, expected in lease["dependencies"].items():
        path = Path(name)
        if is_module_scoped_input(path) and name in lease['sources']:
            record = test_sources.get(name, {})
            require(record.get('sha256') == expected, 'historical test source snapshot differs')
            path = Path(record['path'])
        if is_acquisition_tool(path) and (not path.is_file() or digest(path) != expected):
            snapshot = snapshots.get(expected, {})
            require(snapshot.get("sha256") == expected, "historical prerequisite tool differs")
            path = Path(snapshot["path"])
        evidence.track(path, expected)
    for item in lease["payloads"]:
        evidence.payloads.append((Path(item["root"]), set(item["files"])))
    for name, target in lease["links"].items():
        resolved = Path(lease["resolvedLinks"][name]) if target is not None else None
        evidence.track_link(Path(name), target, resolved=resolved)
    for item in lease["inputTrees"]:
        evidence.track_input_tree(Path(item["root"]), set(item["files"]))
    evidence.verified_http_leases.add(key)


def input_identity(name, item, snapshots, owned_tests=(), evidence=None):
    path = Path(name)
    if is_module_scoped_input(path) and path.resolve() not in owned_tests:
        return None
    key = (name, item['sha256'], item['symlinkTarget'])
    if evidence is not None:
        cache = getattr(evidence, 'resolved_module_inputs', {})
        cached = cache.get(key)
        if (cached is not None and evidence.dependencies.get(cached) == item['sha256'] and
                cached in evidence.links and evidence.links[cached] == item['symlinkTarget']):
            return cached
        if (evidence.dependencies.get(path) == item['sha256'] and
                item['symlinkTarget'] is None and not path.is_symlink()):
            return path
    if is_acquisition_tool(path) and (not path.is_file() or digest(path) != item['sha256']):
        retained = snapshots.get(item['sha256'], {})
        require(retained.get('sha256') == item['sha256'] and item['symlinkTarget'] is None,
                'historical acquisition input is missing')
        path = Path(retained['path'])
    require(path.is_file() and digest(path) == item['sha256'] and
            (str(path.readlink()) if path.is_symlink() else None) == item['symlinkTarget'],
            'acquisition input bytes or link differ: ' + name)
    if evidence is not None:
        if not hasattr(evidence, 'resolved_module_inputs'):
            evidence.resolved_module_inputs = {}
        evidence.resolved_module_inputs[key] = path
    return path


def pin_identities(evidence, payload: Path, identities, snapshots=None):
    for name, item in identities.items():
        path = input_identity(name, item, snapshots or {}, getattr(evidence, 'owned_module_inputs', set()), evidence)
        if path is None:
            continue
        evidence.track(path, item["sha256"])
        evidence.track_link(path, item["symlinkTarget"])
    if not hasattr(evidence, "http_input_trees"):
        evidence.http_input_trees = {}
    for root in (ROOT / "benchmarks/http/node_modules", evidence.binary.parent.parent / "stdlib",
                 evidence.binary.parent.parent / "cpp-runtime/stdlib"):
        if not root.is_dir():
            continue
        entries = {Path(name).relative_to(root).as_posix() for name in identities if Path(name).is_relative_to(root)}
        if root in evidence.http_input_trees:
            require(evidence.http_input_trees[root] == entries, "HTTP dependency population differs")
        else:
            evidence.track_input_tree(root, entries)
            evidence.http_input_trees[root] = entries


