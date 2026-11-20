#!/usr/bin/env python3
"""Acquire one atomic Blog action against VJ and Node."""
from __future__ import annotations

import argparse
from contextlib import closing
import json
import os
from pathlib import Path
import shutil
import sqlite3
import sys

import cryptography
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/checks/product"))
from check_http_application_equivalence import input_inventory
from check_vj_service_correctness import Process, digest, json_equal, write_json
from check_vjblog_application_equivalence import (AUTH_READ_CASES, MUTATION_CASES, POLICY_CASES,
    PUBLIC_CASES, SPECIAL_CASES, Flow, ROOT, SEED, database_rows, require)
from correctness_admission import finish_candidate_correctness, qualify_gate
from blog_package_inputs import package_inputs
from vjblog_content_public_actions_v2 import CASES, prepare, run


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--vj', type=Path, required=True)
    parser.add_argument('--correctness-gate', type=Path, required=True)
    parser.add_argument('--prerequisite-lease', type=Path, required=True)
    parser.add_argument('--lease-snapshots', type=Path, required=True)
    parser.add_argument('--lane', choices=('source', 'program', 'aot'), required=True)
    parser.add_argument('--case', choices=('read-created-post', 'read-created-page'), required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    binary, gate, output = args.vj.resolve(strict=True), args.correctness_gate.resolve(strict=True), args.output.resolve()
    os.environ['VJ_ALLOW_CANDIDATE_CORRECTNESS'] = '1'
    qualified = qualify_gate(gate, binary, candidate_mode=True, lease_receipt=args.prerequisite_lease,
                             lease_snapshots=args.lease_snapshots)
    package = package_inputs(qualified)
    node = Path(shutil.which('node') or '').resolve(strict=True)
    output.mkdir(parents=True, exist_ok=False)
    state = {'state': 'running', 'lane': args.lane, 'moduleCase': args.case, 'performance': 'not acquired'}
    write_json(output / 'state.json', state)
    try:
        paths = [binary, Path(sys.executable).resolve(), Path(__file__).resolve(),
                 ROOT / 'scripts/maintenance/vjblog_content_public_actions_v2.py', node, gate,
                 args.prerequisite_lease.resolve(strict=True), args.lease_snapshots.resolve(strict=True),
                 ROOT / 'scripts/checks/product/check_vjblog_application_equivalence.py',
                 ROOT / 'scripts/checks/product/check_http_application_equivalence.py',
                 ROOT / 'scripts/checks/product/check_vj_service_correctness.py',
                 ROOT / 'tests/unit/test_vjblog_equivalence_oracle.py']
        paths += [p for p in (ROOT / 'benchmarks/http').iterdir() if p.is_file() and p.suffix in {'.mjs', '.cjs', '.json'}]
        trees = [package, package.parent / 'engine/stdlib', ROOT / 'benchmarks/http/node_modules',
                 Path(cryptography.__file__).parent, binary.parent.parent / 'stdlib',
                 binary.parent.parent / 'cpp-runtime/stdlib']
        identities = input_inventory(paths, trees)
        write_json(output / 'identities.json', identities)
        program = None
        if args.lane != 'source':
            program = output / (args.lane + '.vjp')
            command = [str(binary), 'build', str(package / 'api.vj'), '--emit', 'program']
            if args.lane == 'aot':
                command.append('--aot')
            command += ['-o', str(program)]
            with Process(output / 'build', command, {'VJ_ARTIFACT_ROOT': str(binary.parent.parent),
                         'VJBLOG_PACKAGE_ROOT': str(package)}) as process:
                process.finish(180)
            require(program.is_file(), 'Blog artifact missing')
            write_json(output / 'artifact.json', {'lane': args.lane, 'path': str(program), 'sha256': digest(program)})
        seed = output / 'seed'
        seed.mkdir()
        with Process(output / 'migration', [str(binary), 'run', str(package / 'migrate.vj')],
                     {'VJ_ARTIFACT_ROOT': str(binary.parent.parent), 'VJBLOG_ROOT': str(seed),
                      'VJBLOG_PACKAGE_ROOT': str(package), 'VJ_ENV': 'development',
                      'VJBLOG_ADMIN_USERNAME': 'admin', 'VJBLOG_ADMIN_PASSWORD': 'admin'}) as process:
            process.finish(120)
        database = seed / 'data/vjblog.db'
        with closing(sqlite3.connect(database)) as db:
            for table in database_rows(database):
                columns = [row[1] for row in db.execute('PRAGMA table_info("' + table + '")')]
                for column in {'created_at', 'updated_at'}.intersection(columns):
                    db.execute(f'UPDATE "{table}" SET "{column}"=?', (SEED,))
            db.execute("UPDATE posts SET published_at=? WHERE status='published'", (SEED,))
            db.commit()
        write_json(output / 'seed-database.json', database_rows(database))
        write_json(output / 'seed-files.json', {str(p.relative_to(seed)): digest(p) for p in seed.rglob('*') if p.is_file()})
        flows = {}
        for owner in ('vj', 'node'):
            runtime = output / (owner + '-runtime')
            shutil.copytree(seed, runtime)
            prepare(runtime, args.case)
            flow = Flow(owner, output / owner, runtime, binary, str(node), program=program,
                        correctness_gate=gate, candidate_mode=True, package_root=package)
            run(flow, args.case)
            flows[owner] = flow
        differences = []
        for a, b in zip(flows['vj'].records, flows['node'].records, strict=True):
            require(a['label'] == b['label'], 'Blog case identity differs')
            if not a['valid'] or not b['valid'] or not json_equal(a.get('canonical'), b.get('canonical')):
                differences.append(a['label'])
        finish_candidate_correctness(gate, binary)
        require(input_inventory(paths, trees) == identities, 'Blog inputs changed during acquisition')
        result = {'scope': 'VJ-vs-Node', 'lane': args.lane, 'moduleCase': args.case,
                  'casesPerRuntime': len(flows['vj'].records),
                  'matchingPairs': len(flows['vj'].records) - len(differences), 'differences': differences,
                  'nodeComparisons': 'acquired', 'performance': 'not acquired'}
        write_json(output / 'result.json', result)
        state.update(state='complete-independent-pair' if not differences else 'failed', mismatches=len(differences))
        return 0 if not differences else 1
    except BaseException as error:
        state.update(state='failed', error=repr(error))
        raise
    finally:
        write_json(output / 'state.json', state)


if __name__ == '__main__':
    raise SystemExit(main())
