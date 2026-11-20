#!/usr/bin/env python3
"""Bind existing isolated Blog behavior receipts without changing the GA score."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
from check_vjblog_application_equivalence import PUBLIC_CASES, AUTH_READ_CASES, POLICY_CASES
from vjblog_atomic_actions import TAXONOMY_ACTIONS
from vjblog_content_atomic_actions import CASES as CONTENT_CASES
from vjblog_auth_atomic_actions import CASES as AUTH_CASES
from vjblog_media_atomic_actions import CASES as MEDIA_CASES


def ref(path):
    path = path.resolve(strict=True)
    return {'path': str(path), 'sha256': hashlib.sha256(path.read_bytes()).hexdigest()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--workflow-stage', type=Path, action='append', required=True)
    for name in ('taxonomy-stage', 'action-stage', 'family-stage', 'public-stage', 'post-stage', 'manifest', 'snapshots', 'catalog', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    workflow = set(PUBLIC_CASES) | set(AUTH_READ_CASES) | set(POLICY_CASES)
    taxonomy = set(TAXONOMY_ACTIONS)
    actions = set(CONTENT_CASES) | set(AUTH_CASES) | set(MEDIA_CASES)
    expected = {item['label'] for item in json.loads(args.catalog.read_text())}
    if len(workflow) + len(taxonomy) + len(actions) != 75 or workflow | taxonomy | actions != expected:
        raise ValueError('atomic Blog behavior mapping differs')
    modules = {}
    for lane in ('source', 'program', 'aot'):
        for label in sorted(expected):
            name = lane + '-' + label
            if label in workflow:
                matches = [stage for stage in args.workflow_stage
                           if (stage / name / 'receipt/receipt.json').is_file() and
                           name in json.loads((stage / 'acquisition-plan.json').read_text()).get('completedModules', []) and
                           name not in json.loads((stage / 'acquisition-plan.json').read_text()).get('failedModules', {})]
                if len(matches) != 1:
                    raise ValueError('independent Blog behavior has no unique completed receipt: ' + name)
                stage = matches[0]
            else:
                stage = (args.taxonomy_stage if label in taxonomy else
                     args.family_stage if label in {'refresh-replay', 'logout'} else
                     args.post_stage if label in {'create-post', 'update-post', 'read-created-post', 'delete-posts'} else
                     args.public_stage if label == 'read-created-page' else args.action_stage)
            plan = json.loads((stage / 'acquisition-plan.json').read_text())
            if name not in plan.get('completedModules', []) or name in plan.get('failedModules', {}):
                raise ValueError('independent Blog behavior is incomplete: ' + name)
            modules[name] = ref(stage / name / 'receipt/receipt.json')
    args.output.mkdir(parents=True, exist_ok=False)
    index = {'schema': 'vj.atomic-blog-pairs/v1', 'catalog': ref(args.catalog),
             'snapshots': ref(args.snapshots), 'modules': modules}
    index_path = args.output / 'atomic-blog-index.json'
    index_path.write_text(json.dumps(index, indent=2) + '\n')
    manifest = json.loads(args.manifest.read_text())
    manifest['pairedBlogAtomicModules'] = ref(index_path)
    (args.output / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')


if __name__ == '__main__':
    main()
