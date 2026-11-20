"""Verify the linked post effect retained by an atomic Blog action."""
from check_vj_service_correctness import require


def validate(case, record):
    tables = record['effects']['tables']
    if case == 'delete-posts':
        identity = int(record['path'].rsplit('/', 1)[1])
        require(not any(row['id'] == identity for row in tables['posts']) and
                not any(row['post_id'] == identity for row in tables['post_categories']) and
                not any(row['post_id'] == identity for row in tables['post_tags']),
                'deleted post or its associations remain')
        return
    posts = [row for row in tables['posts'] if row['slug'] == 'atomic-post']
    require(len(posts) == 1, 'atomic post effect is missing')
    identity = posts[0]['id']
    require([row['category_id'] for row in tables['post_categories'] if row['post_id'] == identity] == [1] and
            [row['tag_id'] for row in tables['post_tags'] if row['post_id'] == identity] == [1],
            'atomic post associations differ')
