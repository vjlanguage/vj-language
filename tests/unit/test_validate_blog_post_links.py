"""Atomic post evidence must retain or remove its associations correctly."""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
from validate_blog_post_links import validate
from check_vj_service_correctness import CheckFailure


class PostLinkEvidenceTests(unittest.TestCase):
    def test_rejects_missing_tag(self):
        record = {'effects': {'tables': {'posts': [{'id': 3, 'slug': 'atomic-post'}],
                  'post_categories': [{'post_id': 3, 'category_id': 1}], 'post_tags': []}}}
        with self.assertRaisesRegex(CheckFailure, 'associations differ'):
            validate('create-post', record)

    def test_rejects_orphaned_link_after_delete(self):
        record = {'path': '/api/v1/admin/posts/3', 'effects': {'tables': {'posts': [],
                  'post_categories': [{'post_id': 3, 'category_id': 1}], 'post_tags': []}}}
        with self.assertRaisesRegex(CheckFailure, 'associations remain'):
            validate('delete-posts', record)


if __name__ == '__main__':
    unittest.main()
