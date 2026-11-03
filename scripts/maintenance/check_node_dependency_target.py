#!/usr/bin/env python3
"""Reject cross-platform Node dependency mounts before application acquisition."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import subprocess


TARGETS = {"linux-x86_64": ("x64", 62), "linux-aarch64": ("arm64", 183)}


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def require_absolute_node(path: Path) -> None:
    require(path.is_absolute(), "Node executable path must be absolute")


def verify_elf(header: bytes, target: str) -> None:
    require(target in TARGETS, "unsupported dependency target")
    require(len(header) >= 20 and header[:6] == b"\x7fELF\x02\x01",
            "dependency must be a little-endian ELF64 binary")
    require(int.from_bytes(header[18:20], "little") == TARGETS[target][1],
            "native dependency ISA differs from target")


def verify_mount(mounts: list[dict], destination: str, volume: str) -> None:
    matching = [row for row in mounts if row.get("Destination") == destination]
    require(len(matching) == 1, "one explicit dependency mount is required")
    row = matching[0]
    require(row.get("Type") == "volume" and row.get("Name") == volume and
            row.get("RW") is False, "acquisition dependencies require the pinned read-only volume")
    require(not any(str(other.get("Destination", "")).startswith(destination.rstrip("/") + "/")
                    for other in mounts), "nested mounts must not override target dependencies")


def verify_static(result: dict, target: str, node_sha: str, lock_sha: str) -> set[str]:
    require(result["nodeSha256"] == node_sha and result["lockSha256"] == lock_sha,
            "Node or package lock identity differs")
    verify_elf(bytes.fromhex(result["nodeHeader"]), target)
    require(bool(result["native"]), "native dependency population is empty")
    selected = set()
    platform = "linux-x64" if target == "linux-x86_64" else "linux-arm64"
    for name, row in result["native"].items():
        parts = Path(name).parts
        # npm distributions can retain foreign prebuilds as package data.
        # Validate every active build and every prebuild for this target.
        if "prebuilds" in parts:
            index = parts.index("prebuilds")
            require(index + 1 < len(parts), "invalid prebuild path")
            if parts[index + 1] != platform:
                continue
        verify_elf(bytes.fromhex(row["header"]), target)
        selected.add(name)
    require(bool(selected), "target native dependency population is empty")
    return selected


def probe_runtime(result: dict, target: str, node_sha: str, lock_sha: str,
                  node_version: str, probe) -> set[str]:
    selected = verify_static(result, target, node_sha, lock_sha)
    runtime = probe()
    require(runtime["platform"] == "linux" and runtime["arch"] == TARGETS[target][0] and
            runtime["version"] == node_version, "Node runtime target or version differs")
    result["runtime"] = runtime
    return selected


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--container", required=True)
    parser.add_argument("--target", choices=TARGETS, required=True)
    parser.add_argument("--node", type=Path, required=True)
    parser.add_argument("--node-sha256", required=True)
    parser.add_argument("--node-version", required=True)
    parser.add_argument("--package-root", type=Path, required=True)
    parser.add_argument("--volume", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    require_absolute_node(args.node)
    root = args.package_root.resolve(strict=True)
    lock_sha = hashlib.sha256((root / "package-lock.json").read_bytes()).hexdigest()
    inspect = json.loads(subprocess.check_output(["docker", "inspect", args.container]))
    require(len(inspect) == 1, "ambiguous acquisition container")
    require(inspect[0]["HostConfig"]["NetworkMode"] == "none",
            "acquisition container must have networking disabled")
    verify_mount(inspect[0]["Mounts"], str(root / "node_modules"), args.volume)
    volume = json.loads(subprocess.check_output(["docker", "volume", "inspect", args.volume]))
    require(len(volume) == 1 and volume[0].get("Labels", {}).get("vj.target") == args.target and
            volume[0].get("Labels", {}).get("vj.lock") == lock_sha,
            "dependency volume target or lock label differs")
    guest = r'''
import hashlib,json,pathlib,sys
node,root=map(pathlib.Path,sys.argv[1:3]);modules=root/'node_modules'
resolved_node=node.resolve(strict=True)
if resolved_node!=node:raise ValueError('Node executable path must be canonical')
for p in modules.rglob('*.node'):
 if p.is_symlink() or not p.resolve().is_relative_to(modules.resolve()):raise ValueError('native dependency escaped target volume')
native={str(p.relative_to(modules)):{'header':p.read_bytes()[:20].hex(),'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(modules.rglob('*.node')) if p.is_file()}
print(json.dumps({'nodePath':str(resolved_node),'nodeSha256':hashlib.sha256(node.read_bytes()).hexdigest(),'nodeHeader':node.read_bytes()[:20].hex(),'lockSha256':hashlib.sha256((root/'package-lock.json').read_bytes()).hexdigest(),'native':native}))
'''
    result = json.loads(subprocess.check_output(
        ["docker", "exec", args.container, "python3", "-c", guest,
         str(args.node), str(root)]))
    require(result["nodePath"] == str(args.node), "Node canonical path differs")
    prefix = ["docker", "exec", "--workdir", str(root), args.container, result["nodePath"]]
    identity = "JSON.stringify({platform:process.platform,arch:process.arch,version:process.version,abi:process.versions.modules})"
    selected = probe_runtime(result, args.target, args.node_sha256, lock_sha, args.node_version,
        lambda: json.loads(subprocess.check_output(prefix + ["-p", identity], timeout=30)))
    load = "const c=require('cmark-gfm');if(c.renderHtmlSync('target').trim()!=='<p>target</p>')throw Error('cmark failed');const s=require('@appthreat/sqlite3');const d=new s.Database(':memory:',e=>{if(e)throw e;d.get('SELECT 1 AS value',(e,row)=>{if(e)throw e;if(row.value!==1)throw Error('sqlite failed');d.close(e=>{if(e)throw e;console.log(JSON.stringify({status:'NATIVE_DEPENDENCIES_LOAD_PASS',nativeModules:Object.keys(require.cache).filter(p=>p.endsWith('.node'))}))})})})"
    loaded = json.loads(subprocess.check_output(prefix + ["-e", load], timeout=30))
    loaded["nativeModules"] = [str(Path(p).relative_to(root / "node_modules"))
                               for p in loaded["nativeModules"]]
    result["loadResult"] = loaded
    require(loaded["status"] == "NATIVE_DEPENDENCIES_LOAD_PASS" and
            len(loaded["nativeModules"]) >= 2, "native module load failed")
    for name in loaded["nativeModules"]:
        require(name in selected, "loaded native module escaped target dependency inventory")
        verify_elf(bytes.fromhex(result["native"][name]["header"]), args.target)
    result.update(status="passed-node-dependency-target", target=args.target,
                  containerId=inspect[0]["Id"], image=inspect[0]["Image"], volume=args.volume)
    with args.output.open("x") as stream:
        stream.write(json.dumps(result, indent=2) + "\n")
    print(json.dumps({"status": result["status"], "target": args.target,
                      "loadedNativeModules": len(loaded["nativeModules"]),
                      "inventoriedNativeFiles": len(result["native"])}))


if __name__ == "__main__":
    main()
