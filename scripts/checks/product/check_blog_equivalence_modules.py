"""Replay independently owned Blog workflows against VJ and Node."""
from __future__ import annotations

import base64
import json
from pathlib import Path
import sys

from correctness_evidence import _retirement, digest, require
from blog_package_inputs import package_inputs
from correctness_module_pins import option, pin_identities, pin_lease, pin_receipt
from check_vj_service_correctness import json_equal, verify_lane_trace
from vjblog_route_catalog import routes

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
from acquire_correctness_receipt import verify_receipt
from validate_blog_post_links import validate as validate_post_links


def collector_for(case):
    atomic_taxonomy = {verb + '-' + kind for kind in ('categories', 'tags') for verb in ('create', 'update', 'delete')}
    content = {'create-post', 'update-post', 'read-created-post', 'delete-posts', 'create-page', 'update-page',
               'read-created-page', 'admin-created-page', 'delete-pages', 'update-settings'}
    auth = {'login', 'refresh', 'refresh-replay', 'refresh-revoked', 'fresh-login', 'logout', 'logout-refresh'}
    media = {'upload-not-multipart', 'upload-empty-file', 'upload-invalid-mime', 'upload-media',
             'preview-media', 'update-media', 'bulk-media', 'delete-media'}
    return (ROOT / 'scripts/checks/product/acquire_vjblog_atomic_action.py' if case in atomic_taxonomy else
                 ROOT / 'scripts/maintenance/acquire_vjblog_public_action_v2.py' if case == 'read-created-post' else
                 ROOT / 'scripts/maintenance/acquire_vjblog_public_action.py' if case == 'read-created-page' else
                 ROOT / 'scripts/maintenance/acquire_vjblog_content_action_v2.py' if case in {'create-post', 'update-post', 'delete-posts'} else
                 ROOT / 'scripts/maintenance/acquire_vjblog_content_action.py' if case in content else
                 ROOT / 'scripts/maintenance/acquire_vjblog_auth_action_v2.py' if case in {'refresh-replay', 'logout'} else
                 ROOT / 'scripts/maintenance/acquire_vjblog_auth_action.py' if case in auth else
                 ROOT / 'scripts/maintenance/acquire_vjblog_media_action.py' if case in media else
                 ROOT / 'scripts/checks/product/acquire_vjblog_pair_module.py')


def check_module(evidence, ref, lane, case, snapshots):
    receipt, command = pin_receipt(evidence, ref, snapshots)
    verify_receipt(Path(ref['path']), evidence.binary, retained_tool_snapshots=snapshots, evidence=evidence)
    root = Path(receipt['payloadRoot'])
    require((ROOT / command[1]).resolve() == collector_for(case) and
            Path(option(command, '--vj')).resolve() == evidence.binary and
            option(command, '--lane') == lane and option(command, '--case') == case and
            Path(option(command, '--output')).resolve() == root, 'Blog acquisition owner differs')
    gate = Path(option(command, '--correctness-gate')).resolve(strict=True)
    pin_lease(evidence, Path(option(command, '--prerequisite-lease')).resolve(strict=True), gate, snapshots)
    package = package_inputs(evidence.reference({'path': str(gate), 'sha256': evidence.dependencies[gate]}))
    inventory = evidence.reference(receipt['payloadInventory'])
    def read(name):
        return evidence.read_pinned(root / name, inventory[name])
    identities = read('identities.json')
    pin_identities(evidence, root, identities, snapshots)
    for name in ('vj.json', 'api.vj', 'migrate.vj'):
        require(str(package / name) in identities, 'Blog package input identity missing: ' + name)
    migration = read('migration/command.json')
    require(migration['command'] == [str(evidence.binary), 'run', '--no-env', str(package / 'migrate.vj')] and
            migration['environment'].get('VJBLOG_PACKAGE_ROOT') == str(package), 'Blog migration package differs')
    nodes = [Path(name) for name in identities if name.endswith('/bin/node')]
    require(len(nodes) == 1 and evidence.target.startswith('aarch64-macos.'), 'Blog target identity differs')
    node = nodes[0]
    for executable in (evidence.binary, node):
        with executable.open('rb') as stream:
            header = stream.read(8)
        require(header[:4] == b'\xcf\xfa\xed\xfe' and int.from_bytes(header[4:8], 'little') == 0x0100000c,
                'Blog runtime is not ARM64 Mach-O')
    program = package / 'api.vj' if lane == 'source' else root / (lane + '.vjp')
    if lane != 'source':
        build = read('build/command.json')
        expected_build = [str(evidence.binary), 'build', '--no-env', str(package / 'api.vj'), '--emit', 'program']
        if lane == 'aot':
            expected_build.append('--aot')
        require(build['command'] == [*expected_build, '-o', str(program)] and
                build['environment'].get('VJBLOG_PACKAGE_ROOT') == str(package), 'Blog build package differs')
        artifact = read('artifact.json')
        require(artifact.get('lane') == lane and artifact.get('path') == str(program) and
                artifact.get('sha256') == digest(program), 'Blog artifact identity differs')
    result, state = read('result.json'), read('state.json')
    require(result.get('scope') == 'VJ-vs-Node' and result.get('lane') == lane and
            result.get('moduleCase') == case and result.get('nodeComparisons') == 'acquired' and
            result.get('performance') == 'not acquired' and result.get('differences') == [] and
            state.get('state') == 'complete-independent-pair' and state.get('mismatches') == 0,
            'Blog pair acquisition differs')
    count = result['casesPerRuntime']
    require(type(count) is int and count > 0 and result['matchingPairs'] == count,
            'Blog pair case population differs')
    expected_routes = {(row['method'], row['path']) for row in routes(package.parent)}
    cases, coverage = {}, {}
    for owner in ('vj', 'node'):
        records = []
        for index in range(1, count + 1):
            item = read(owner + '/case-%03d.json' % index)
            response = item['response']
            require(item.get('valid') is True and response.get('status') == item.get('expectedStatus') and
                    all(response.get(key) is True for key in ('validLength', 'codingContractValid',
                        'requiredHeadersValid', 'validRejectionBody')) and
                    item['canonical']['status'] == response['status'] and
                    json_equal(item['canonical']['effects'], item['effects']), 'Blog raw response differs')
            base64.b64decode(response['bodyBase64'], validate=True)
            if 'inputFile' in item:
                path = Path(item['inputFile'])
                require(path.is_relative_to(root) and path.is_file() and path.stat().st_size == item['inputBytes']
                        and digest(path) == item['inputSha256'], 'Blog retained request input differs')
            else:
                base64.b64decode(item['inputBase64'], validate=True)
            records.append(item)
        retired = read(owner + '/exit.json')
        _retirement(retired, owner)
        require(retired.get('exit') == 0, 'Blog process exit differs')
        runtime = read(owner + '/command.json')
        expected_command = ([str(evidence.binary), 'run', '--no-env', str(program)] if owner == 'vj' else
                            [str(node), str(ROOT / 'benchmarks/http/nodeVjblogExpressEquivalentServer.mjs')])
        require(runtime['command'] == expected_command and
                runtime['environment'].get('VJBLOG_PACKAGE_ROOT') == str(package), 'Blog runtime command or package differs')
        registered = read(owner + '/coverage.json')
        require({(row['method'], row['path']) for row in registered['registered']} == expected_routes,
                'Blog registered routes differ')
        coverage[owner] = {tuple(row) for row in registered['covered']}
        if owner == 'vj':
            verify_lane_trace(root / owner, lane)
        cases[owner] = records
        labels = [row['label'] for row in records]
        require(labels == [case] or labels == ['login', case],
                'Blog atomic action includes another target behavior')
        if case in {'read-created-post', 'read-created-page'}:
            require(labels == [case], 'Blog public read depends on authentication')
        if case in {'refresh-replay', 'logout'}:
            tokens = records[-1]['effects']['tables']['refresh_tokens']
            require(len(tokens) == 2 and tokens[0]['family_id'] == tokens[1]['family_id'] and
                    all(token['revoked_at'] for token in tokens), 'Blog token family was not fully revoked')
            if case == 'refresh-replay':
                require(any(token['used_at'] and token['replaced_by_hash'] for token in tokens),
                        'Blog replay fixture does not contain a used replaced token')
        if case in {'create-post', 'update-post', 'read-created-post', 'delete-posts'}:
            validate_post_links(case, records[-1])
    require(coverage['vj'] == coverage['node'], 'Blog route coverage differs')
    for left, right in zip(cases['vj'], cases['node'], strict=True):
        require(left['label'] == right['label'] and json_equal(left['canonical'], right['canonical']),
                'Blog paired response or effects differ')
    return {'case': case, 'lane': lane, 'packageRoot': str(package), 'labels': [row['label'] for row in cases['vj']],
            'coverage': sorted(coverage['vj'])}
