-- Apply to an isolated development database before launching the browser suite.
INSERT OR IGNORE INTO media_plugin_settings(id, local_enabled, oss_enabled, default_provider, oss_upload_prefix)
VALUES (1, 1, 0, 'local', '');

INSERT OR IGNORE INTO post_discussion(post_id)
SELECT id FROM posts WHERE slug = 'hello-vjblog';

INSERT OR IGNORE INTO posts(title, slug, body_html, status, published_at)
VALUES ('Article outline browser fixture', 'outline-browser-fixture',
        '<p>Introduction.</p><h2 id="section">First repeated heading</h2><p>First section.</p><h2 id="section">Second repeated heading</h2><p>Second section, followed by enough content to scroll.</p><p>Additional article content.</p><p>Additional article content.</p><p>Additional article content.</p><p>Additional article content.</p><p>Additional article content.</p><p>Additional article content.</p><p>Additional article content.</p><p>Additional article content.</p><p>Additional article content.</p><p>Additional article content.</p>',
        'published', CURRENT_TIMESTAMP);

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

INSERT OR IGNORE INTO wxr_imports(source, source_id, kind, content_id, source_status, source_published_at)
SELECT 'browser', '700', 'post', id, 'publish', published_at FROM posts WHERE slug = 'hello-vjblog';

INSERT OR IGNORE INTO wxr_attachment_transfers(source, source_id, status, failure_stage)
VALUES ('browser', '701', 'failed', 'local_file');

INSERT OR IGNORE INTO categories(name, slug) VALUES ('Browser discovery category', 'browser-discovery-category');
INSERT OR IGNORE INTO tags(name, slug) VALUES ('Browser discovery tag', 'browser-discovery-tag');
INSERT OR IGNORE INTO post_categories(post_id, category_id)
SELECT posts.id, categories.id FROM posts, categories
WHERE (posts.slug LIKE 'pagination-sample-%' OR posts.slug = 'scheduled-example') AND categories.slug = 'browser-discovery-category';
INSERT OR IGNORE INTO post_tags(post_id, tag_id)
SELECT posts.id, tags.id FROM posts, tags
WHERE (posts.slug LIKE 'pagination-sample-%' OR posts.slug = 'scheduled-example') AND tags.slug = 'browser-discovery-tag';

INSERT OR IGNORE INTO posts(title, slug, status, published_at)
VALUES ('Comment pagination fixture', 'browser-comment-pages', 'published', '1999-01-01');

WITH RECURSIVE thread(number) AS (
  SELECT 1 UNION ALL SELECT number + 1 FROM thread WHERE number < 22
)
INSERT INTO comments(post_id, author_name, author_email, author_url, author_ip, body, status)
SELECT posts.id, 'Fixture reader ' || number,
       CASE WHEN number = 1 THEN 'comment-fixture@example.test' ELSE '' END,
       CASE WHEN number = 1 THEN 'https://example.test/comment-fixture' ELSE '' END,
       CASE WHEN number = 1 THEN '192.0.2.42' ELSE '' END,
       'Comment page thread ' || number, 'approved'
FROM thread CROSS JOIN posts WHERE posts.slug = 'browser-comment-pages'
AND NOT EXISTS (SELECT 1 FROM comments WHERE comments.post_id = posts.id);

INSERT INTO comments(post_id, parent_comment_id, author_name, author_email, body, status)
SELECT post_id, id, 'Fixture reply author', '', 'Reply on the second comment page', 'approved'
FROM comments WHERE body = 'Comment page thread 1'
AND NOT EXISTS (SELECT 1 FROM comments WHERE body = 'Reply on the second comment page');

INSERT INTO comments(post_id, author_name, author_email, body, status)
SELECT id, 'Moderation language fixture', '', 'Approve from the translated queue', 'pending'
FROM posts WHERE slug = 'browser-comment-pages'
AND NOT EXISTS (SELECT 1 FROM comments WHERE body = 'Approve from the translated queue');
