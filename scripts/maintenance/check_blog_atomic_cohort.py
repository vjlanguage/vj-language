"""Validate independently acquired Blog behavior cases across execution lanes."""
import copy
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
from check_blog_equivalence_modules import check_module
from check_vj_service_correctness import json_equal
from correctness_evidence import require
from vjblog_route_catalog import routes


def normalize_scheduled_seed(target, seed):
    target = copy.deepcopy(target)
    scheduled = [row for row in seed['posts'] if row.get('slug') == 'scheduled-example']
    current = [row for row in target['effects']['tables']['posts'] if row.get('slug') == 'scheduled-example']
    require(len(scheduled) == len(current) == 1 and scheduled[0]['status'] == current[0]['status'] == 'scheduled'
            and scheduled[0]['published_at'] == current[0]['published_at'],
            'Blog scheduled seed changed during an unrelated action')
    payload = target.get('payload')
    if isinstance(payload, dict) and isinstance(payload.get('items'), list):
        for row in payload['items']:
            if isinstance(row, dict) and row.get('slug') == 'scheduled-example':
                require(str(row.get('id')) == str(scheduled[0]['id']) and row.get('status') == 'scheduled' and
                        row.get('published_at') == scheduled[0]['published_at'],
                        'Blog scheduled response differs from its seed')
                row['published_at'] = '@independent-scheduled-seed'
    current[0]['published_at'] = '@independent-scheduled-seed'
    return target


def check(evidence, reference, *, expected_package=None):
    index = evidence.reference(reference)
    require(index.get('schema') == 'vj.atomic-blog-pairs/v1', 'Blog atomic index differs')
    catalog = evidence.reference(index['catalog'])
    labels = {row['label'] for row in catalog}
    require(len(catalog) == len(labels) == 75, 'Blog behavior catalog differs')
    lanes = ('source', 'program', 'aot')
    expected = {lane + '-' + label for lane in lanes for label in labels}
    require(set(index['modules']) == expected, 'Blog atomic behavior population differs')
    snapshots = evidence.reference(index['snapshots'])
    package_root = None
    baseline, results = {}, {}
    for lane in lanes:
        observed_routes = set()
        for label in sorted(labels):
            ref = index['modules'][lane + '-' + label]
            record = check_module(evidence, ref, lane, label, snapshots)
            require(record['labels'][-1] == label and
                    all(name == 'login' for name in record['labels'][:-1]),
                    'Blog atomic module contains another target behavior')
            if package_root is None:
                package_root = Path(record['packageRoot'])
                require(expected_package is None or package_root == expected_package,
                        'Blog package differs from release')
                target_routes = {(row['method'], row['path']) for row in routes(package_root.parent)}
            require(Path(record['packageRoot']) == package_root, 'Blog package roots differ across modules')
            observed_routes.update(map(tuple, record['coverage']))
            receipt = evidence.reference(ref)
            root = Path(receipt['payloadRoot'])
            inventory = evidence.reference(receipt['payloadInventory'])
            name = 'vj/case-%03d.json' % len(record['labels'])
            target = evidence.read_pinned(root / name, inventory[name])['canonical']
            seed = evidence.read_pinned(root / 'seed-database.json', inventory['seed-database.json'])
            target = normalize_scheduled_seed(target, seed)
            if label in baseline:
                require(json_equal(baseline[label], target), 'Blog behavior differs across execution lanes')
            else:
                baseline[label] = target
            print('Blog ' + lane + ' ' + label + ' verified', flush=True)
        require(observed_routes == target_routes, 'Blog atomic route coverage is incomplete')
        results[lane] = {'matchingPairs': len(labels), 'differences': 0}
    return results
