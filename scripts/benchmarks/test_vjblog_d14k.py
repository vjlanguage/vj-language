"""Literal checks for the SQL-independent D14K response model."""
import unittest

from vjblog_d14k import expected_cases, ordered, page, post, summary
from check_vjblog_d14k_products import REQUIRED_HEADERS, validate_headers


class DatasetModelTests(unittest.TestCase):
    def test_duplicate_headers_are_rejected(self):
        pairs = list(REQUIRED_HEADERS.items()) + [('x-request-id', 'request-1')]
        validate_headers({'headerPairs': pairs})
        for extra in [('Content-Type', 'application/json; charset=utf-8'),
                      ('X-Request-ID', 'request-2')]:
            with self.assertRaises(AssertionError):
                validate_headers({'headerPairs': pairs + [extra]})

    def test_status_visibility_boundaries(self):
        expected = [(10000, 'published', True), (10001, 'draft', False),
                    (12500, 'draft', False), (12501, 'scheduled', True),
                    (13500, 'scheduled', True), (13501, 'scheduled', False)]
        for number, status, visible in expected:
            row = post(number)
            self.assertEqual(row['status'], status)
            self.assertEqual(row['public'], visible)
        self.assertEqual(post(13501)['published_at'], '9999-01-01 00:00:00')

    def test_order_ties_and_clamping(self):
        rows = ordered([post(1), post(337), post(335), post(671)])
        self.assertEqual([row['id'] for row in rows], [335, 671, 1, 337])
        result = page(rows, 999, 3)
        self.assertEqual(result['page'], '2')
        self.assertEqual(result['total_items'], '4')
        self.assertEqual([row['id'] for row in result['items']], ['337'])

    def test_projection_join_and_null_cover(self):
        row = summary(post(1))
        self.assertEqual(row['author_username'], 'admin')
        self.assertEqual(row['published_at'], '2024-01-02 12:00:00')
        self.assertEqual(row['cover_media_id'], '1')
        self.assertEqual(row['cover_storage_path'], 'media/uploads/cover-0001.png')
        absent = summary(post(7))
        self.assertEqual(absent['cover_media_id'], '0')
        self.assertEqual(absent['cover_storage_path'], '')

    def test_full_public_counts_and_taxonomy(self):
        rows = [post(number) for number in range(1, 14501)]
        cases = {case['path']: case for case in expected_cases(rows)}
        self.assertEqual(len(cases), 31)
        self.assertEqual(cases['/api/pages/page-005']['status'], 404)
        self.assertEqual(cases['/api/pages/page-001']['body']['page']['show_in_nav'], '0')
        self.assertEqual(cases['/api/feed']['body']['limit'], '20')
        self.assertEqual(cases['/api/search?q=Alpha&page=100000']['body']['page'], '110')
        posts = cases['/api/posts']['body']
        self.assertEqual(posts['total_items'], '11000')
        self.assertEqual(posts['total_pages'], '1100')
        self.assertEqual(posts['items'][0]['id'], '335')
        self.assertEqual(cases['/api/posts?page=100000&limit=50']['body']['page'], '220')
        self.assertEqual(cases['/api/search?q=Alpha']['body']['total_items'], '1100')
        for kind, count in [('categories', '55'), ('tags', '220')]:
            items = cases['/api/' + kind]['body']['items']
            self.assertEqual(len(items), 200)
            self.assertEqual({item['public_post_count'] for item in items}, {count})
        self.assertEqual(len(post(1)['tags']), len(set(post(1)['tags'])))


if __name__ == '__main__':
    unittest.main()
