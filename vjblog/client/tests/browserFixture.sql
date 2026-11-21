-- Apply to an isolated development database before launching the browser suite.
INSERT OR IGNORE INTO post_discussion(post_id)
SELECT id FROM posts WHERE slug = 'hello-vjblog';

WITH RECURSIVE sample(number) AS (
  SELECT 1 UNION ALL SELECT number + 1 FROM sample WHERE number < 55
)
INSERT OR IGNORE INTO posts(title, slug, status, published_at)
SELECT 'Pagination sample ' || number, 'pagination-sample-' || number,
       'published', datetime('2000-01-01', '+' || number || ' days')
FROM sample;

INSERT OR IGNORE INTO pages(title, slug, status, show_in_nav, nav_label)
VALUES ('Navigation parent fixture', 'browser-nav-parent', 'published', 1, 'Navigation parent fixture');

INSERT OR IGNORE INTO pages(title, slug, status, show_in_nav, nav_label, nav_parent_id)
SELECT 'Navigation child fixture', 'browser-nav-child', 'published', 1, 'Navigation child fixture', id
FROM pages WHERE slug = 'browser-nav-parent';

INSERT OR IGNORE INTO wxr_attachment_transfers(source, source_id, status, failure_stage)
VALUES ('browser', '701', 'failed', 'local_file');

INSERT OR IGNORE INTO categories(name, slug) VALUES ('Browser discovery category', 'browser-discovery-category');
INSERT OR IGNORE INTO tags(name, slug) VALUES ('Browser discovery tag', 'browser-discovery-tag');
INSERT OR IGNORE INTO post_categories(post_id, category_id)
SELECT posts.id, categories.id FROM posts, categories
WHERE posts.slug IN ('pagination-sample-30', 'scheduled-example') AND categories.slug = 'browser-discovery-category';
INSERT OR IGNORE INTO post_tags(post_id, tag_id)
SELECT posts.id, tags.id FROM posts, tags
WHERE posts.slug IN ('pagination-sample-30', 'scheduled-example') AND tags.slug = 'browser-discovery-tag';
