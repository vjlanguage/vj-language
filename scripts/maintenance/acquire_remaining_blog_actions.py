#!/usr/bin/env python3
"""Acquire and verify each remaining atomic Blog action independently."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
from vjblog_content_atomic_actions import CASES as CONTENT_CASES
from vjblog_auth_atomic_actions import CASES as AUTH_CASES
from vjblog_media_atomic_actions import CASES as MEDIA_CASES
from check_blog_equivalence_modules import check_module
from correctness_evidence import EvidenceSet

CASES = (tuple(case for case in CONTENT_CASES if case not in ('create-post', 'update-post', 'delete-posts',
                                                               'read-created-post', 'read-created-page')) +
         tuple(case for case in AUTH_CASES if case not in ('refresh-replay', 'logout')) + MEDIA_CASES)
LANES = ('source', 'program', 'aot')


def size(path: Path) -> int:
    return sum(p.stat().st_size for p in path.rglob('*') if p.is_file() and not p.is_symlink())


def publish(path: Path, value: dict) -> None:
    temporary = path.with_suffix('.tmp')
    temporary.write_text(json.dumps(value, indent=2) + '\n')
    os.replace(temporary, path)


def stop_owned_children(parent: int) -> None:
    output = subprocess.check_output(['ps', '-axo', 'pid=,ppid='], text=True)
    relations = [tuple(map(int, line.split())) for line in output.splitlines() if len(line.split()) == 2]
    descendants, pending = [], [parent]
    while pending:
        current = pending.pop()
        children = [pid for pid, ppid in relations if ppid == current]
        descendants.extend(children)
        pending.extend(children)
    for pid in reversed(descendants):
        try:
            os.kill(pid, signal.SIGTERM)
        except ProcessLookupError:
            pass


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('stage', 'binary', 'manifest', 'gate', 'lease', 'snapshots'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    stage = args.stage.resolve(strict=True)
    binary, manifest, gate, lease, snapshots = (getattr(args, name).resolve(strict=True)
                                               for name in ('binary', 'manifest', 'gate', 'lease', 'snapshots'))
    plan_path = stage / 'acquisition-plan.json'
    plan = json.loads(plan_path.read_text())
    require_sha = hashlib.sha256(binary.read_bytes()).hexdigest()
    if require_sha != plan['producerSha256'] or plan['target'] != 'aarch64-macos.27.2.1...27.2.1-none':
        raise ValueError('Blog acquisition producer or target differs')
    retained = json.loads(snapshots.read_text())
    completed = set(plan.get('completedModules', []))
    failures = plan.setdefault('failedModules', {})
    plan['status'] = 'acquiring'
    publish(plan_path, plan)
    for lane in LANES:
        for case in CASES:
            name = lane + '-' + case
            if name in completed or name in failures:
                continue
            if size(stage) > plan['storageBudgetBytes']:
                plan['status'] = 'storage-budget-reached'
                plan['activeModule'] = None
                publish(plan_path, plan)
                return 1
            module = stage / name
            receipt, payload = module / 'receipt', module / 'payload'
            plan['activeModule'] = name
            publish(plan_path, plan)
            try:
                if module.exists():
                    raise ValueError('unresolved prior module state')
                command = [sys.executable, str(ROOT / 'scripts/maintenance/acquire_correctness_receipt.py'),
                           '--binary', str(binary), '--receipt-dir', str(receipt), '--payload', str(payload),
                           '--timeout', '600', '--', sys.executable,
                           str(ROOT / ('scripts/maintenance/acquire_vjblog_content_action.py' if case in CONTENT_CASES else
                                       'scripts/maintenance/acquire_vjblog_auth_action.py' if case in AUTH_CASES else
                                       'scripts/maintenance/acquire_vjblog_media_action.py')),
                           '--vj', str(binary), '--correctness-gate', str(gate), '--prerequisite-lease', str(lease),
                           '--lease-snapshots', str(snapshots), '--lane', lane, '--case', case, '--output', str(payload)]
                process = subprocess.Popen(command, cwd=ROOT)
                while process.poll() is None:
                    if size(module) > plan['perModuleBudgetBytes'] or size(stage) > plan['storageBudgetBytes']:
                        stop_owned_children(process.pid)
                        process.wait(timeout=30)
                        raise ValueError('Blog evidence storage budget exceeded')
                    time.sleep(2)
                if process.returncode != 0:
                    raise ValueError('Blog acquisition failed; inspect owned receipt')
                receipt_path = receipt / 'receipt.json'
                ref = {'path': str(receipt_path), 'sha256': hashlib.sha256(receipt_path.read_bytes()).hexdigest()}
                evidence = EvidenceSet(manifest, binary, plan['target'], verifier_owner=ROOT / 'scripts/checks/product/check_blog_equivalence_modules.py')
                result = check_module(evidence, ref, lane, case, retained)
                evidence.verify_unchanged()
                publish(module / 'verified.json', {'status': 'passed-independent-blog-pair', **result,
                                                   'receipt': ref, 'scoreIncrement': 0})
                completed.add(name)
                plan['completedModules'] = sorted(completed)
                print(name + ' passed', flush=True)
            except Exception as error:
                failures[name] = str(error)
                print(name + ' failed: ' + str(error), flush=True)
            finally:
                plan['activeModule'] = None
                publish(plan_path, plan)
    plan['status'] = 'acquired' if not failures else 'acquired-with-failures'
    publish(plan_path, plan)
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())
