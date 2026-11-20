"""Replay independently acquired Blog drain and cancellation cases."""
from __future__ import annotations

import base64
import json
from pathlib import Path
import sqlite3
import sys

from correctness_evidence import _retirement, require
from correctness_module_pins import option, pin_identities, pin_lease, pin_receipt
from check_vj_service_correctness import json_equal, verify_lane_trace

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts/maintenance"))
from acquire_correctness_receipt import verify_receipt

LANES = ("source", "program", "aot")
CASES = ("drainComplete", "clientCancel", "drainCancel")
BODY = {"title": "Drain post", "slug": "drain-post", "excerpt": "Drain effect",
        "body_source": "# Drain", "status": "draft", "category_ids": [], "tag_ids": []}


def check(evidence, reference, *, package_root=None):
    index = evidence.reference(reference)
    expected = {lane + "-" + case for lane in LANES for case in CASES}
    require(index.get("schema") == "vj.isolated-drain-pairs/v1" and
            set(index.get("modules", {})) == expected, "drain module population differs")
    snapshots = evidence.reference(index["snapshots"])
    require(evidence.target.startswith("aarch64-macos."), "drain target differs")
    pairs, across_lanes = {}, {}
    for lane in LANES:
        for case in CASES:
            module = lane + "-" + case
            ref = index["modules"][module]
            receipt, command = pin_receipt(evidence, ref, snapshots)
            verify_receipt(Path(ref["path"]), evidence.binary,
                           retained_tool_snapshots=snapshots, evidence=evidence)
            root = Path(receipt["payloadRoot"])
            require((ROOT / command[1]).resolve() == ROOT / "scripts/checks/product/check_vjblog_http_drain.py" and
                    Path(command[2]).resolve() == evidence.binary and option(command, "--lane") == lane and
                    option(command, "--case") == case and Path(option(command, "--evidence")).resolve() == root and
                    "--vj-only" not in command, "drain acquisition owner differs")
            gate = Path(option(command, "--gate")).resolve(strict=True)
            pin_lease(evidence, Path(option(command, "--prerequisite-lease")).resolve(strict=True), gate, snapshots)
            gate_record = evidence.reference({"path": str(gate), "sha256": evidence.dependencies[gate]})
            gate_binding = evidence.reference({"path": gate_record["evidenceManifest"],
                                               "sha256": gate_record["evidenceManifestSha256"]})
            package = Path(gate_binding.get("sourceRoot", ROOT)) / "vjblog"
            require(package_root is None or package == package_root, "drain package differs from release")
            if "--package-root" in command:
                cwd = Path(evidence.reference(receipt["command"])["cwd"])
                selected_package = (cwd / option(command, "--package-root")).resolve(strict=True)
                require(selected_package == package, "drain package root differs")
            else:
                require(package == ROOT / "vjblog", "frozen drain package root missing")
            inventory = evidence.reference(receipt["payloadInventory"])
            def read(name):
                return evidence.read_pinned(root / name, inventory[name])
            identities = read("inputs.json")
            pin_identities(evidence, root, identities, snapshots)
            entry = package / "api.vj"
            require(str(entry) in identities, "drain Blog entry identity missing")
            program = entry if lane == "source" else root / (lane + ".vjp")
            if lane != "source":
                build = read(lane + "-build/command.json")
                expected_build = [str(evidence.binary), "build", "--no-env", str(entry),
                                  "--emit", "program", "-o", str(program)]
                if lane == "aot":
                    expected_build.append("--aot")
                require(build["command"] == expected_build and
                        build["environment"].get("VJBLOG_PACKAGE_ROOT") == str(package),
                        "drain build entry differs")
            nodes = [Path(name) for name in identities if name.endswith("/bin/node")]
            require(len(nodes) == 1, "drain Node runtime identity differs")
            node = nodes[0]
            for executable in (evidence.binary, node):
                with executable.open("rb") as stream:
                    header = stream.read(8)
                require(header[:4] == b"\xcf\xfa\xed\xfe" and
                        int.from_bytes(header[4:8], "little") == 0x0100000c,
                        "drain runtime is not ARM64 Mach-O")
            seed = Path(option(command, "--seed")).resolve(strict=True)
            entries = {Path(name).relative_to(seed).as_posix() for name in identities
                       if Path(name).is_relative_to(seed)}
            require(bool(entries), "drain seed inputs missing")
            evidence.track_input_tree(seed, entries)
            result = read("acceptance.json")
            require(result.get("status") == "passed-bounded-http-drain-module" and
                    result.get("matchingCasePairs") == 1 and result.get("mismatches") == 0 and
                    result.get("inputStability") == "verified", "drain acquisition differs")
            paired = {}
            for owner in ("vj", "node"):
                prefix = lane + "/" + case + "/" + owner + "/"
                obs, before, after, probes, request = (read(prefix + name) for name in
                    ("observation.json", "before.json", "after.json", "writer-probes.json", "request.json"))
                require(obs.get("status") == "passed-scoped" and obs.get("owner") == owner and
                        obs.get("lane") == lane and obs.get("case") == case,
                        "drain observation identity differs")
                rows = probes.get("observations", [])
                require(probes.get("consecutiveBusy", 0) >= 3 and len(rows) >= 3 and
                        all(row.get("sqliteCode") == sqlite3.SQLITE_BUSY for row in rows[-3:]),
                        "drain active writer witness missing")
                require(request.get("method") == "POST" and request.get("path") == "/api/v1/admin/posts" and
                        request.get("requestId") == "pending-drain" and
                        json_equal(json.loads(base64.b64decode(request["inputBase64"], validate=True)), BODY),
                        "drain request differs")
                retirement = read(prefix + "process/exit.json")
                _retirement(retirement, owner)
                require(retirement.get("exit") == 0, "drain process exit differs")
                runtime = read(prefix + "process/command.json")
                expected_command = ([str(evidence.binary), "run", "--no-env", str(program)] if owner == "vj" else
                                    [str(node), str(ROOT / "benchmarks/http/nodeVjblogExpressEquivalentServer.mjs")])
                require(runtime["command"] == expected_command and
                        runtime["environment"].get("VJBLOG_PACKAGE_ROOT") == str(package),
                        "drain runtime command or package differs")
                close_probes = obs.get("listenerCloseProbes", [])
                require(bool(close_probes) and close_probes[-1].get("outcome") == "refused" and
                        close_probes[-1].get("observedUnixUs") == obs.get("listenerClosedUnixUs"),
                        "drain listener closure witness differs")
                require(before["files"] == after["files"] and
                        before["snapshot"]["schema"] == after["snapshot"]["schema"],
                        "drain changed unrelated files or schema")
                if case == "drainComplete":
                    response = read(prefix + "response.json")
                    body = json.loads(base64.b64decode(response["bodyBase64"], validate=True))
                    require(response.get("validated") is True and response.get("status") == 201 and
                            body.get("post", {}).get("slug") == "drain-post" and
                            body["post"].get("status") == "draft" and
                            obs["signalStartedUnixUs"] <= obs["listenerClosedUnixUs"],
                            "drain completion response differs")
                    old, new = before["effects"]["tables"], after["effects"]["tables"]
                    require(old.keys() == new.keys(), "drain table population differs")
                    for table in old:
                        require((len(new[table]) == len(old[table]) + 1 and json_equal(new[table][:-1], old[table]))
                                if table in ("posts", "post_revisions") else json_equal(new[table], old[table]),
                                "drain table effects differ: " + table)
                    require(json_equal(obs["paired"]["response"], body), "drain response replay differs")
                else:
                    require(json_equal(before, after), "canceled write persisted effects")
                    if case == "drainCancel":
                        require(obs["signalStartedUnixUs"] <= obs["listenerClosedUnixUs"] <= obs["resetStartedUnixUs"],
                                "drain cancellation order differs")
                require(json_equal(obs["paired"]["effects"], after["effects"]) and
                        json_equal(obs["paired"]["files"], after["files"]) and obs["paired"]["exit"] == 0,
                        "drain recorded effects differ")
                if owner == "vj":
                    verify_lane_trace(root / prefix / "process", lane)
                paired[owner] = obs["paired"]
            require(json_equal(paired["vj"], paired["node"]), "drain cross-runtime effects differ")
            if case in across_lanes:
                require(json_equal(across_lanes[case], paired["vj"]), "drain lane effects differ")
            else:
                across_lanes[case] = paired["vj"]
            pairs[module] = True
    return {"matchingPairs": len(pairs), "scope": "independent-drain-pairs"}
