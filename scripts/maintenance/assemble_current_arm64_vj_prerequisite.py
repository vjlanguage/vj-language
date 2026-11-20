#!/usr/bin/env python3
"""Assemble current ARM64 VJ-only cohorts into the v3 prerequisite contract.

This tool only binds already-acquired payloads. It never runs Node, benchmarks,
or copies a producer. The prerequisite checker remains the authority: an
assembly that is missing a lifecycle or input invariant must fail there.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from correctness_evidence import acquisition_command_inputs, is_acquisition_tool, validate_frozen_source_root
# Keep the assembly identity aligned with the authenticated current producer.
# Historical cohorts using the former SDK triple must fail provenance checks;
# they are never relabeled as current evidence.
TARGET = "aarch64-macos.27.0.1...15.6-none"
BINARY = ROOT / "zig-out/targets" / TARGET / "ReleaseFast-llvm-static-none-macos-compiler-9ed78112344009d0" / "bin/vj"
EVIDENCE = ROOT / "docs/plan/evidence"
BLOG_CONCURRENCY = EVIDENCE / "aarch64-current-blog-concurrency-20261030T242"

COHORTS = {
    # Bind only cohorts acquired against the current ARM64 producer/source
    # generation.  The former entries below pointed at pre-pool-fix evidence;
    # mixing those snapshots with a newer producer makes the provenance gate
    # correctly reject the entire set.
    "service": "aarch64-current-service-correctness-20261030T245",
    "blog-cancellation-source": "blog-cancellation-source",
    "blog-cancellation-program": "blog-cancellation-program",
    "blog-cancellation-aot": "blog-cancellation-aot",
    "blog-source": "aarch64-current-blog-source-20261030T260",
    "blog-program": "aarch64-current-blog-program-20261030T261",
    "blog-aot": "aarch64-current-blog-aot-20261030T262",
    "worker": "aarch64-current-worker-equivalence-20261030T258",
    "drain": "aarch64-current-http-drain-20261030T248",
    "computation": "aarch64-current-computation-cancellation-20261030T257",
    "cleanup": "aarch64-current-cleanup-20261030T249",
    "host-effects": "aarch64-current-host-effects-20261030T259",
    "host-effect-failure": "aarch64-current-host-effect-failure-20261030T250",
    "package": "aarch64-current-checked-package-invalidation-20261030T255",
    "cycle": "aarch64-current-package-cycle-20261030T252",
    "provider": "aarch64-current-provider-invalidation-20261030T253",
    "paired-computation": "aarch64-current-paired-computation-20261030T294",
    "paired-http": "aarch64-current-paired-http-20261030T281",
    "paired-blog-source": "aarch64-current-paired-blog-source-20261030T267",
    "paired-blog-program": "aarch64-current-paired-blog-program-20261030T268",
    "paired-blog-aot": "aarch64-current-paired-blog-aot-20261030T269",
    "paired-worker": "aarch64-current-paired-worker-20261030T271",
    "paired-drain": "aarch64-current-paired-drain-20261030T280",
}

PREREQUISITE_ROLES = tuple(name for name in COHORTS if not name.startswith("paired-"))


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def files(root: Path) -> dict[str, str]:
    return {p.relative_to(root).as_posix(): digest(p)
            for p in sorted(root.rglob("*")) if p.is_file()}


def payload_inventory(root: Path) -> dict[str, dict[str, object]]:
    """Create the byte/sha inventory required by the Blog packet contract."""
    return {name: {"sha256": sha, "bytes": (root / name).stat().st_size}
            for name, sha in files(root).items()}


def latest_prerequisite_gate() -> Path:
    candidates = []
    for path in EVIDENCE.glob("aarch64-current-complete-correctness-*"):
        if not path.is_file():
            continue
        try:
            value = json.loads(path.read_text())
        except (OSError, json.JSONDecodeError):
            continue
        if (value.get("status") == "passed-vj-complete-prerequisite" and
                value.get("producerSha256") == digest(BINARY)):
            candidates.append(path)
    if not candidates:
        raise SystemExit("current VJ prerequisite gate is missing before full assembly")
    return sorted(candidates)[-1]


def source_inventory(source_root: Path | None = None) -> dict[str, str]:
    # Importing the product helper keeps this assembly aligned with the exact
    # inventory used by EvidenceSet instead of inventing a source list.
    import sys
    sys.path.insert(0, str(ROOT / "scripts/checks/product"))
    from check_vj_service_correctness import program_inputs
    return program_inputs(BINARY, source_root=source_root)


def tool_snapshots(inventory: dict[str, str], root: Path | None, snapshot_root: Path, *,
                   retained_tool_snapshots: dict[str, dict[str, str]] | None = None,
                   source_root: Path = ROOT) -> dict[str, dict[str, object]]:
    snapshots = {}
    observed: dict[str, str] = dict(inventory)
    for name in ("identities.json", "identities-final.json", "inputs.json", "generated-inputs.json", "artifacts.json", "artifact-identities.json"):
        if root is None:
            break
        path = root / name
        if not path.is_file():
            continue
        value = json.loads(path.read_text())
        if isinstance(value, dict):
            for source, expected in value.items():
                if isinstance(expected, dict):
                    expected = expected.get("sha256")
                if isinstance(source, str) and isinstance(expected, str):
                    if is_acquisition_tool(Path(source), source_root=source_root) and source in observed and observed[source] != expected:
                        raise ValueError("conflicting acquisition tool identities within cohort: " + source)
                    observed[source] = expected
    for name, expected in observed.items():
        path = Path(name)
        if not is_acquisition_tool(path, source_root=source_root):
            continue
        retained = snapshot_root / (expected + "-" + path.name)
        supplied = (retained_tool_snapshots or {}).get(expected)
        if not retained.exists() and supplied is not None:
            source = Path(supplied["path"])
            if (supplied.get("sha256") != expected or not source.is_absolute() or source.is_symlink() or
                    source.resolve(strict=True) != source or digest(source) != expected):
                raise ValueError("retained acquisition tool snapshot differs: " + name)
            retained.write_bytes(source.read_bytes())
        if not retained.exists() and path.is_file() and digest(path) == expected:
            retained.write_bytes(path.read_bytes())
        if not retained.exists() or digest(retained) != expected:
            raise ValueError("historical acquisition tool snapshot is missing: " + name)
        snapshots[name] = {"snapshot": {"path": str(retained), "sha256": expected},
                           "symlinkTarget": None}
    return snapshots


def historical_tool_identity_conflicts(
    roots: list[Path], current_inventory: dict[str, str], *, source_root: Path = ROOT
) -> dict[str, dict[str, str]]:
    """Return application or package paths whose sealed cohort hashes disagree."""
    observed: dict[str, dict[str, str]] = {}
    identity_names = (
        "identities.json", "identities-final.json", "inputs.json",
        "generated-inputs.json", "artifacts.json", "artifact-identities.json",
    )
    for root in roots:
        for name in identity_names:
            identity_file = root / name
            if not identity_file.is_file():
                continue
            try:
                values = json.loads(identity_file.read_text())
            except (OSError, json.JSONDecodeError):
                continue
            if not isinstance(values, dict):
                continue
            for path, value in values.items():
                if isinstance(value, dict):
                    value = value.get("sha256")
                if isinstance(path, str) and isinstance(value, str):
                    if is_acquisition_tool(Path(path), source_root=source_root):
                        continue
                    observed.setdefault(path, {})[root.name] = value
    # The new manifest binds the current producer's source inventory.  Report
    # any retained cohort that points at a different byte before assembly; the
    # gate would reject that combination later as a conflicting identity.
    for path, expected in current_inventory.items():
        values = observed.get(path, {})
        if values and any(actual != expected for actual in values.values()):
            values["current-producer"] = expected
    return {path: hashes for path, hashes in observed.items()
            if len(set(hashes.values())) > 1}


def producer_record(binary: Path, target: str, release_archive: Path | None = None,
                    release_archive_sha256: str | None = None) -> dict[str, object]:
    if (release_archive is None) != (release_archive_sha256 is None):
        raise ValueError("release archive path and expected SHA256 are required together")
    identity = json.loads(subprocess.run([str(binary), "build-info"], check=True,
                                         capture_output=True, text=True, timeout=15).stdout)
    producer = {"binary": str(binary), "sha256": digest(binary), "identity": identity}
    if release_archive is not None:
        archive = release_archive.resolve(strict=True)
        if not archive.name.endswith(".tar.gz") or digest(archive) != release_archive_sha256:
            raise ValueError("release archive identity differs")
        if identity["buildConfiguration"]["targetTriple"] != target:
            raise ValueError("requested target differs from release producer identity")
        producer["releaseArchive"] = {"path": str(archive), "sha256": release_archive_sha256}
        return producer

    prefix = binary.parent.parent
    receipt_path = prefix / "CPP-BUILD.json"
    receipt_digest = digest(receipt_path)
    producer["buildReceipt"] = {"path": str(receipt_path), "sha256": receipt_digest}
    receipt = json.loads(receipt_path.read_text())
    original_root = Path(receipt.get("contentRoot", ""))
    if original_root != prefix:
        original_root = original_root.resolve(strict=True)
        original_receipt = original_root / "CPP-BUILD.json"
        if digest(original_receipt) != receipt_digest:
            raise ValueError("relocated producer differs from its original build receipt")
        producer["buildOrigin"] = {"root": str(original_root),
                                   "buildReceipt": {"path": str(original_receipt), "sha256": receipt_digest}}
    return producer


def main(output: Path, roles: tuple[str, ...], binary: Path, target: str,
         cohort_root: Path | None, acquisition_tool_snapshots: Path | None = None, *,
         release_archive: Path | None = None, release_archive_sha256: str | None = None,
         source_root: Path | None = None) -> None:
    """Bind cohorts for one producer.

    With ``cohort_root``, each role is the subdirectory of that name, so a
    fresh acquisition for a new producer needs no edits to ``COHORTS``.
    """
    global BINARY, TARGET
    BINARY, TARGET = binary.resolve(), target
    if source_root is not None:
        if release_archive is None:
            raise ValueError("a frozen source root requires a release archive")
        source_root = validate_frozen_source_root(source_root)
    acquisition_root = source_root or ROOT
    if cohort_root is None:
        raise SystemExit("an explicit cohort root with acquisition-owned receipts is required")
    prerequisite_only = roles == PREREQUISITE_ROLES
    if not prerequisite_only:
        raise SystemExit("full cross-runtime assembly requires acquisition-owned receipts and is not yet supported")
    def cohort_dir(role: str) -> Path:
        # The gate requires canonical payload roots; cohorts may be linked
        # rather than copied from their immutable acquisition directories.
        return (cohort_root / role if cohort_root else EVIDENCE / COHORTS[role]).resolve()
    # The gate needs warmed request-bound JIT evidence only when the
    # cancellation matrix lacks it; bind the cohort whenever it was acquired.
    if cohort_root:
        warmed = tuple("computation-warmed-jit-" + lane for lane in ("source", "program")
                       if (cohort_root / ("computation-warmed-jit-" + lane)).is_dir())
        roles = roles + warmed
    output = output.resolve()
    if output.exists():
        raise SystemExit(f"assembly output already exists: {output}")
    if not BINARY.is_file():
        raise SystemExit(f"current ARM64 producer is missing: {BINARY}")
    producer = producer_record(BINARY, TARGET, release_archive, release_archive_sha256)
    cohort_roots = [cohort_dir(role) for role in roles]
    missing = [str(root) for root in cohort_roots if not root.is_dir()]
    if missing:
        raise SystemExit("missing acquired cohorts before assembly: " + ", ".join(missing))
    # Receipts are made by the acquisition process, not reconstructed here.
    # Reject old payloads with no independently retained before/after records.
    from acquire_correctness_receipt import verify_receipt
    retained_tools = {}
    retained_index_ref = None
    if acquisition_tool_snapshots is not None:
        acquisition_tool_snapshots = acquisition_tool_snapshots.resolve(strict=True)
        retained_tools = json.loads(acquisition_tool_snapshots.read_text())
        if not isinstance(retained_tools, dict):
            raise ValueError("acquisition tool snapshot index is invalid")
        retained_index_ref = {"path": str(acquisition_tool_snapshots), "sha256": digest(acquisition_tool_snapshots)}
    owner_receipts = {}
    for role in roles:
        path = (cohort_root / ".receipts" / role / "receipt.json").resolve()
        if not path.is_file():
            raise SystemExit(f"acquisition-owned receipt is missing for {role}: {path}")
        owned = json.loads(path.read_text())
        if owned.get("payloadRoot") != str(cohort_dir(role)):
            raise SystemExit(f"acquisition-owned payload root differs for {role}")
        if owned.get("status") == "completed-expected-nonzero":
            acceptance = json.loads((cohort_dir(role) / "acceptance.json").read_text())
            if role != "computation" or acceptance.get("status") != "incomplete-jit-coverage":
                raise SystemExit(f"nonzero acquisition is not an admissible JIT coverage gap: {role}")
        owner_receipts[role] = (path, owned)
    inventory = source_inventory(source_root)
    conflicts = historical_tool_identity_conflicts(cohort_roots, inventory, source_root=acquisition_root)
    if conflicts:
        sample = list(conflicts.items())[:8]
        details = "; ".join(
            f"{path}: " + ", ".join(f"{cohort}={digest[:12]}" for cohort, digest in hashes.items())
            for path, hashes in sample
        )
        raise SystemExit(
            "conflicting application or package input snapshots: "
            + details
        )
    output.mkdir(parents=True)
    snapshot_root = output / "tool-snapshots"
    snapshot_root.mkdir()
    for root in cohort_roots:
        metadata_path = root / "input-archive.json"
        if metadata_path.is_file():
            metadata = json.loads(metadata_path.read_text())
            for row in metadata.get("acquisitionOverlays", {}).values():
                retained_tools.setdefault(row["sha256"], row)
        archive = root / "inputs.tar.gz"
        if not archive.is_file():
            continue
        with tarfile.open(archive, "r:gz") as package:
            for member in package:
                name = "/" + member.name
                if not member.isfile() or not is_acquisition_tool(Path(name), source_root=acquisition_root):
                    continue
                data = package.extractfile(member).read()
                sha256 = hashlib.sha256(data).hexdigest()
                retained = snapshot_root / (sha256 + "-" + Path(member.name).name)
                if not retained.exists():
                    retained.write_bytes(data)
                retained_tools.setdefault(sha256, {"path": str(retained), "sha256": sha256})
    owner_tools = {}
    for role, (path, owned) in owner_receipts.items():
        verify_receipt(path, BINARY, allow_nonzero=role == "computation", retained_tool_snapshots=retained_tools,
                       source_root=source_root, source_inventory=inventory)
        before = json.loads(Path(owned["inputsBefore"]["path"]).read_text())
        command = json.loads(Path(owned["command"]["path"]).read_text())["command"]
        owner_tools[role] = {name: before[name] for name in acquisition_command_inputs(
            BINARY, command, source_root=source_root, source_inventory=inventory)
                             if is_acquisition_tool(Path(name), source_root=acquisition_root)}
    source_path = output / "source-inventory.json"
    source_path.write_text(json.dumps(inventory, indent=2) + "\n")
    producer_path = output / "producer.json"
    producer_path.write_text(json.dumps(producer, indent=2) + "\n")
    source_ref = {"path": str(source_path), "sha256": digest(source_path)}
    cohorts = {}
    for role in roles:
        root = cohort_dir(role)
        owned_path, owned = owner_receipts[role]
        members = files(root)
        snapshots = tool_snapshots(inventory, root, snapshot_root, retained_tool_snapshots=retained_tools,
                                   source_root=acquisition_root)
        owner_snapshots = tool_snapshots(owner_tools[role], None, snapshot_root,
                                         retained_tool_snapshots=retained_tools, source_root=acquisition_root)
        # A cohort must contain process retirement evidence or an explicit
        # receipt. Existing checkers retain exit.json for process-owned lanes.
        has_exit = any(Path(name).name == "exit.json" for name in members)
        binding = {"schema": "vj.correctness-acquisition/v3",
                   "status": "passed-scoped-vj-only", "producerSha256": producer["sha256"],
                   "targetTriple": TARGET, "sourceInventory": source_ref,
                   "inputsBefore": owned["sourceBefore"], "inputsAfter": owned["sourceAfter"],
                   "ownerReceipt": {"path": str(owned_path), "sha256": digest(owned_path)},
                   "exitCode": json.loads(Path(owned["retirement"]["path"]).read_text())["exit"],
                   "command": json.loads(Path(owned["command"]["path"]).read_text())["command"],
                   "mode": "acquired", "evidenceRoot": str(root), "files": members,
                   "acquisitionInputSnapshots": snapshots, "ownerInputSnapshots": owner_snapshots}
        if not has_exit:
            binding["retirement"] = json.loads(Path(owned["retirement"]["path"]).read_text())
        receipt = output / (role + ".json")
        receipt.write_text(json.dumps(binding, indent=2) + "\n")
        cohorts[role] = {"path": str(receipt), "sha256": digest(receipt)}
    if prerequisite_only:
        # The prerequisite gate is the output of this assembly; it cannot be
        # an input, and Blog concurrency belongs to the cross-runtime gate.
        manifest = {"schema": "vj.correctness-evidence-set/v3", "producer": producer,
                    "sourceInventory": source_ref, "cohorts": cohorts}
        if source_root is not None:
            manifest["sourceRoot"] = str(source_root)
        if retained_index_ref is not None:
            if digest(acquisition_tool_snapshots) != retained_index_ref["sha256"]:
                raise ValueError("acquisition tool snapshot index changed")
            manifest["acquisitionToolSnapshots"] = retained_index_ref
        manifest_path = output / "manifest.json"
        manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")
        print(json.dumps({"manifest": str(manifest_path), "producerSha256": producer["sha256"],
                          "cohorts": sorted(cohorts)}, indent=2))
        return
    # The full cross-runtime checker consumes these two references in addition
    # to ordinary cohorts.  Keep them byte-authenticated inside the assembly:
    # the packet remains at its acquisition root, while its inventory is sealed
    # beside the manifest; the prerequisite gate is copied as an immutable
    # single-file cohort member.
    if not BLOG_CONCURRENCY.is_dir():
        raise SystemExit(f"current Blog concurrency packet is missing: {BLOG_CONCURRENCY}")
    blog_inventory_path = output / "blog-concurrency-inventory.json"
    blog_inventory_path.write_text(json.dumps(payload_inventory(BLOG_CONCURRENCY), indent=2) + "\n")
    blog_contract = BLOG_CONCURRENCY / "contract.json"
    if not blog_contract.is_file():
        raise SystemExit(f"current Blog concurrency contract is missing: {blog_contract}")
    prerequisite_gate = latest_prerequisite_gate()
    prerequisite_root = output / "prerequisite"
    prerequisite_root.mkdir()
    prerequisite_gate_copy = prerequisite_root / "gate.json"
    prerequisite_gate_copy.write_bytes(prerequisite_gate.read_bytes())
    prerequisite_binding = output / "prerequisite.json"
    prerequisite_binding.write_text(json.dumps({
        "schema": "vj.correctness-acquisition/v3",
        "status": "passed-scoped-vj-only",
        "producerSha256": producer["sha256"],
        "targetTriple": TARGET,
        "sourceInventory": source_ref,
        "inputsBefore": before_ref,
        "inputsAfter": after_ref,
        "exitCode": 0,
        "command": ["current-producer-vj-only", "prerequisite"],
        "mode": "acquired",
        "evidenceRoot": str(prerequisite_root),
        "files": files(prerequisite_root),
        "acquisitionInputSnapshots": {},
        "retirement": {"exit": 0, "expectedExit": 0, "forced": False,
                        "childReaped": True, "processGroupExited": True,
                        "interrupted": None, "retirementError": None},
    }, indent=2) + "\n")
    cohorts["prerequisite"] = {"path": str(prerequisite_binding), "sha256": digest(prerequisite_binding)}
    manifest = {"schema": "vj.correctness-evidence-set/v3", "producer": producer,
                "sourceInventory": source_ref, "cohorts": cohorts,
                "blogConcurrency": {
                    "root": str(BLOG_CONCURRENCY),
                    "inventory": {"path": str(blog_inventory_path), "sha256": digest(blog_inventory_path)},
                    "contract": {"path": str(blog_contract), "sha256": digest(blog_contract)},
                }}
    manifest_path = output / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps({"manifest": str(manifest_path), "producerSha256": producer["sha256"],
                      "cohorts": sorted(cohorts)}, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--prerequisite-only", action="store_true",
                        help="assemble only current VJ prerequisite roles; exclude paired cross-runtime cohorts")
    parser.add_argument("--binary", type=Path, default=BINARY)
    parser.add_argument("--target", default=TARGET)
    parser.add_argument("--cohort-root", type=Path,
                        help="directory holding one subdirectory per role, named by role")
    parser.add_argument("--acquisition-tool-snapshots", type=Path,
                        help="immutable SHA256-keyed index of retained acquisition tool bytes")
    parser.add_argument("--release-archive", type=Path,
                        help="published-format archive containing the installed producer")
    parser.add_argument("--release-archive-sha256",
                        help="expected SHA256 of the supplied release archive")
    parser.add_argument("--source-root", type=Path, help="frozen source tree used to acquire release receipts")
    args = parser.parse_args()
    if (args.release_archive is None) != (args.release_archive_sha256 is None):
        parser.error("--release-archive and --release-archive-sha256 are required together")
    main(args.output, PREREQUISITE_ROLES if args.prerequisite_only else tuple(COHORTS),
         args.binary, args.target, args.cohort_root, args.acquisition_tool_snapshots,
         release_archive=args.release_archive, release_archive_sha256=args.release_archive_sha256,
         source_root=args.source_root)
