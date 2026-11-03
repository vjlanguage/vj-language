"""Share immutable packet inputs; the caller must hold the repository build lock."""
from pathlib import Path
import argparse
import filecmp
import hashlib
import json
import os
import subprocess
import time
import uuid
from typing import Any

ROOT = Path(__file__).resolve().parents[3]


def require(condition: bool, message: str) -> None:
    if not condition:
        raise RuntimeError(message)


def digest(path: Path) -> str:
    value = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1048576), b''):
            value.update(chunk)
    return value.hexdigest()


def retired(value: dict[str, Any]) -> bool:
    return (type(value.get('exit')) is int and value['exit'] == 0 and
            type(value.get('expectedExit')) is int and value['expectedExit'] == 0 and
            value.get('forced') is False and value.get('childReaped') is True and
            value.get('processGroupExited') is True and value.get('interrupted') is None and
            value.get('retirementError') is None)


def usage(stage: Path) -> dict[str, int]:
    seen = set()
    logical = unique = 0
    for path in stage.rglob('*'):
        if not path.is_file():
            continue
        status = path.stat()
        logical += status.st_size
        key = status.st_dev, status.st_ino
        if key not in seen:
            seen.add(key)
            unique += status.st_size
    return {'logicalBytes': logical, 'uniqueInodeBytes': unique}


def proof(stage: Path, role: str, refs: dict[str, Any] | None = None):
    suffixes = {'binding': role + '-binding.json', 'completion': role + '-command.json',
                'process': 'role-' + role + '-container-process.json',
                'retirement': 'role-' + role + '-retirement.json'}
    values = {}
    actual_refs = {}
    for kind, suffix in suffixes.items():
        path = stage / suffix
        require(path.is_file() and not path.is_symlink() and path.resolve(strict=True) == path,
                'retention proof is missing or noncanonical')
        actual = {'path': str(path), 'sha256': digest(path)}
        if refs is not None:
            require(refs.get(kind) == actual, 'retention proof or binding changed')
        values[kind] = json.loads(path.read_text())
        actual_refs[kind] = actual
    binding, completion = values['binding'], values['completion']
    require(type(completion.get('exitCode')) is int and completion['exitCode'] == 0 and
            isinstance(completion.get('command'), list) and bool(completion['command']),
            'host completion lacks its acquisition command')
    require(isinstance(binding.get('command'), list) and bool(binding['command']) and
            values['process'].get('command') == binding['command'], 'owned acquisition command differs')
    require(retired(values['retirement']) and retired(binding.get('retirement', {})) and
            values['retirement'] == binding['retirement'], 'owned acquisition retirement differs')
    return values, actual_refs


def issue_ready(stage: Path, role: str) -> Path:
    """Called by the host owner only after its exact acquisition process exits."""
    stage = stage.resolve(strict=True)
    require(stage.is_relative_to(ROOT) and role and all(x in 'abcdefghijklmnopqrstuvwxyz0123456789-' for x in role),
            'invalid retention stage or role')
    values, refs = proof(stage, role)
    record = {'schema': 'vj.retired-packet-inputs/v1', 'role': role, 'proofs': refs,
              'command': values['binding']['command'], 'hostCommand': values['completion']['command'],
              'issuedUnixTime': time.time()}
    output = stage / (role + '-retention-ready.json')
    temporary = stage / ('.retention-ready-' + uuid.uuid4().hex)
    try:
        temporary.write_text(json.dumps(record, indent=2) + '\n')
        os.link(temporary, output)  # Publish atomically without replacing an earlier attempt.
    finally:
        temporary.unlink(missing_ok=True)
    return output


def candidates(stage: Path) -> list[Path]:
    anchor = json.loads((stage / 'manifest.json').read_text())['producer']
    target = anchor['identity']['buildConfiguration']['targetTriple']
    paths = []
    for ready_path in sorted(stage.glob('*-retention-ready.json')):
        name = ready_path.name.removesuffix('-retention-ready.json')
        require(not ready_path.is_symlink() and ready_path.resolve(strict=True) == ready_path,
                'retention readiness path is noncanonical')
        ready = json.loads(ready_path.read_text())
        require(ready.get('schema') == 'vj.retired-packet-inputs/v1' and ready.get('role') == name and
                isinstance(ready.get('proofs'), dict), 'retention readiness identity differs')
        values, _ = proof(stage, name, ready['proofs'])
        binding = values['binding']
        require(ready.get('command') == binding['command'] and
                ready.get('hostCommand') == values['completion']['command'],
                'retention readiness command differs')
        require(binding.get('schema') == 'vj.correctness-acquisition/v3' and
                binding.get('mode') == 'acquired' and type(binding.get('exitCode')) is int and
                binding['exitCode'] == 0 and retired(binding.get('retirement', {})),
                'candidate lacks verified acquisition retirement')
        require(binding.get('producerSha256') == anchor['sha256'] and
                binding.get('targetTriple') == target, 'candidate producer or target differs')
        root = Path(binding['evidenceRoot'])
        if root.parent != stage:
            continue  # Shared core payloads belong to their own acquisition owner.
        require(root.is_absolute() and root.resolve(strict=True) == root and
                root.name == name, 'candidate root is not canonical')
        for path in sorted((root / 'request-inputs').glob('*.bin')):
            require(not path.is_symlink() and path.resolve(strict=True) == path and path.is_file(),
                    'packet input is not a canonical regular file')
            expected = path.stem
            require(len(expected) == 64 and all(x in '0123456789abcdef' for x in expected) and
                    binding['files'].get(path.relative_to(root).as_posix()) == expected and
                    digest(path) == expected, 'packet bytes differ from retained identity')
            paths.append(path)
    # Prefer the already-shared inode, avoiding unnecessary canonical churn.
    return sorted(paths, key=lambda path: (-path.stat().st_nlink, str(path)))


def main(stage: Path) -> None:
    stage = stage.resolve(strict=True)
    require(stage.is_relative_to(ROOT), 'evidence stage is outside the workspace')
    paths = candidates(stage)
    if paths:
        tracked = subprocess.run(['git', 'ls-files', '--',
                                  *[str(path.relative_to(ROOT)) for path in paths]],
                                 cwd=ROOT, stdout=subprocess.PIPE, check=True)
        require(not tracked.stdout, 'refuse to replace tracked evidence input')
    before = usage(stage)
    canonical = {}
    rows = []
    for path in paths:
        identity = path.stat()
        prior = canonical.setdefault((identity.st_size, path.stem), path)
        if os.path.samefile(prior, path):
            continue
        require(filecmp.cmp(prior, path, shallow=False), 'candidate bytes differ')
        current = path.stat()
        require((identity.st_dev, identity.st_ino, identity.st_size, identity.st_mtime_ns) ==
                (current.st_dev, current.st_ino, current.st_size, current.st_mtime_ns),
                'packet input changed after validation')
        # Keep staging names outside every immutable cohort's member set.
        temporary = stage / ('.dedup-link-' + uuid.uuid4().hex)
        linked = False
        try:
            os.link(prior, temporary)
            linked = True
            require(digest(temporary) == path.stem, 'canonical bytes changed')
            os.replace(temporary, path)
        finally:
            if linked:
                temporary.unlink(missing_ok=True)
        require(digest(path) == path.stem, 'shared packet bytes differ')
        rows.append({'path': str(path), 'canonical': str(prior), 'sha256': path.stem,
                     'duplicateLogicalPayloadBytesReleased': identity.st_size})
    report = {'status': 'verified-retired-inputs-shared', 'before': before, 'after': usage(stage),
              'eligibleInputs': len(paths), 'files': rows,
              'duplicateLogicalPayloadBytesReleased': sum(row['duplicateLogicalPayloadBytesReleased'] for row in rows),
              'actualFilesystemFreeSpaceAttribution': 'unknown'}
    output = stage / ('dedup-v2-' + str(time.time_ns()) + '.json')
    output.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stage', type=Path, required=True)
    main(parser.parse_args().stage)
