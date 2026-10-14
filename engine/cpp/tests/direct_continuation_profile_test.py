"""Qualify isolated owner publication/removal and direct preparation metadata."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

if not __debug__ or os.environ.get('PYTHONOPTIMIZE'):
    raise RuntimeError('Profile qualification requires assertions enabled')
probe = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix='vj-direct-owner-') as temporary:
    root = Path(temporary)
    executable = root / probe.name
    shutil.copyfile(probe, executable)
    executable.chmod(0o700)
    code_file, phase_file = root / 'code.jsonl', root / 'phases.jsonl'
    environment = dict(os.environ, VJ_CPP_CODE_PROFILE_FILE=str(code_file),
                       VJ_CPP_AOT_PREPARATION_PROFILE_FILE=str(phase_file))
    result = subprocess.run([str(executable)], env=environment, capture_output=True, text=True, timeout=30)
    if result.returncode != 0 or 'DIRECT_CONTINUATION_OWNER_PASS' not in result.stdout:
        raise RuntimeError((result.returncode, result.stdout, result.stderr))
    code = [json.loads(line) for line in code_file.read_text().splitlines()]
    if not code or code[0]['event'] != 'sink_open' or code[-1]['event'] != 'sink_close':
        raise RuntimeError('Sink lifecycle is incomplete')
    if sum(r['event'] == 'sink_open' for r in code) != 1 or sum(r['event'] == 'sink_close' for r in code) != 1:
        raise RuntimeError('Sink lifecycle is duplicated')
    if [r['sequence'] for r in code] != list(range(len(code))) or len({r['sink'] for r in code}) != 1:
        raise RuntimeError('Profile sequence or sink identity is incomplete')
    owners = [r for r in code if r['event'] == 'owner_open']
    if len(owners) != 1:
        raise RuntimeError('Expected one direct code owner')
    identity = (owners[0]['owner'], owners[0]['ownerEpoch'])
    opened, closed = False, False
    loaded, removed, ranges = {}, set(), set()
    for row in code:
        event = row['event']
        if event in ('sink_open', 'sink_close'):
            continue
        if (row.get('owner'), row.get('ownerEpoch')) != identity or row.get('emitter') != 'direct-asmjit':
            raise RuntimeError('Record belongs to an unopened owner or epoch')
        if event == 'owner_open':
            if opened or closed: raise RuntimeError('Owner was reopened')
            opened = True
            continue
        if not opened or closed:
            raise RuntimeError('Code lifecycle event is outside the owner lifetime')
        resource = row['resource']
        if event == 'load':
            if resource <= 0 or resource in removed or row['unit'] != resource or row['size'] <= 0 or row['address'] <= 0:
                raise RuntimeError('Published range identity is invalid')
            key = (row['address'], row['symbol'])
            if key in ranges: raise RuntimeError('Range was published twice')
            ranges.add(key)
            loaded[resource] = loaded.get(resource, 0) + 1
        elif event == 'remove':
            if resource not in loaded or resource in removed:
                raise RuntimeError('Removal has no live published resource')
            removed.add(resource)
        elif event == 'owner_close':
            if resource != 0 or set(loaded) != removed:
                raise RuntimeError('Owner closed with live code')
            closed = True
        else:
            raise RuntimeError('Unexpected direct-owner event')
    # One scalar allocation and one two-function catalog. A catalog has several
    # ranges sharing one resource; each allocation must retire exactly once.
    if not closed or len(ranges) != 3 or sorted(loaded.values()) != [1, 2] or set(loaded) != removed:
        raise RuntimeError('Catalog publication/removal scope is incomplete')
    phases = [json.loads(line) for line in phase_file.read_text().splitlines()]
    successful = [r for r in phases if r['scope'] == 'direct_catalog' and r['completed']]
    if len(successful) != 2:
        raise RuntimeError('Expected scalar and two-function publications')
    for row in successful:
        if row['schema'] != 5 or row['emitter'] != 'direct-asmjit' or row['native_counts_available']:
            raise RuntimeError('Direct observation scope is wrong')
        if row['object_bytes'] != 0 or row['llvm_instructions'] != 0 or row['assembly_bytes'] <= 0:
            raise RuntimeError('Direct code observation is incomplete')
        counts = row['phase_samples']
        if counts['code_memory_admission']['calls'] != 1 or counts['native_emission']['calls'] != 1:
            raise RuntimeError('Direct phase boundaries are incomplete')
        if counts['object_loading_lookup']['calls'] or counts['machine_object_generation']['calls']:
            raise RuntimeError('First-tier object pipeline executed')
print('DIRECT_CONTINUATION_PROFILE_PASS')
