"""Verify bounded admin collections and their existing queryless API."""

from http.client import HTTPConnection
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
from tempfile import TemporaryDirectory
from urllib.error import HTTPError
from urllib.parse import urlencode
from urllib.request import ProxyHandler, Request, build_opener

from test_media_plugin_control_http import wait_for

REPO = Path(__file__).resolve().parents[3]
ADMIN = "/api/v1/admin/"


def seed(database):
    with sqlite3.connect(database) as db:
        db.executemany(
            "INSERT INTO posts(title,slug,status,body_source,updated_at) VALUES(?,?,'draft','body','2026-11-20 00:00:00')",
            [(f"List fixture post {index}", f"list-fixture-post-{index}") for index in range(5)],
        )
        db.executemany(
            "INSERT INTO pages(title,slug,status,body_source,nav_order) VALUES(?,?,'draft','body',?)",
            [(f"List fixture page {index}", f"list-fixture-page-{index}", 5 - index) for index in range(5)],
        )
        for table in ("categories", "tags"):
            db.executemany(
                f"INSERT INTO {table}(name,slug) VALUES(?,?)",
                [(f"List fixture term {index}", f"list-fixture-term-{index}") for index in range(5)],
            )
        for collection, singular in (("posts", "post"), ("pages", "page")):
            parent = db.execute(
                f"SELECT id FROM {collection} WHERE slug=?", (f"list-fixture-{singular}-0",),
            ).fetchone()[0]
            db.executemany(
                f"INSERT INTO {singular}_revisions({singular}_id,title,body_source) VALUES(?,?,?)",
                [(parent, f"Revision {index}", f"Body {index}") for index in range(35)],
            )
        db.executemany(
            "INSERT INTO media(storage_path,original_name,mime_type,alt_text,created_at) VALUES(?,?,?,?,'2026-11-20 00:00:00')",
            [
                (f"/media/uploads/{index}.png", f"list-fixture-{index:03}.png", "image/png", "List fixture media")
                for index in range(105)
            ],
        )
        db.execute(
            "INSERT INTO media(storage_path,original_name,mime_type,alt_text) "
            "VALUES('/media/oss/fixture.pdf','list-fixture.pdf','application/pdf','List fixture media')"
        )
        db.execute(
            "INSERT INTO media_storage(media_id,provider,object_key) "
            "SELECT id,'oss','fixture.pdf' FROM media WHERE storage_path='/media/oss/fixture.pdf'"
        )


def run_fixture(runtime, api, migration, root):
    with socket.socket() as api_listener, socket.socket() as oss_listener, socket.socket() as worker_listener:
        for listener in (api_listener, oss_listener, worker_listener):
            listener.bind(("127.0.0.1", 0))
        port, oss_port, worker_port = (
            listener.getsockname()[1] for listener in (api_listener, oss_listener, worker_listener)
        )
    environment = {
        **os.environ,
        "VJ_ENV": "development",
        "VJ_ENV_FILE": os.devnull,
        "VJBLOG_ROOT": str(root),
        "VJBLOG_HOST": "127.0.0.1",
        "VJBLOG_PORT": str(port),
        "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "600",
        "VJBLOG_ADMIN_USERNAME": "admin",
        "VJBLOG_ADMIN_PASSWORD": "admin",
        "VJBLOG_ADMIN_PASSWORD_HASH": "",
        "VJBLOG_OSS_ENDPOINT": f"http://127.0.0.1:{oss_port}",
        "VJBLOG_OSS_REGION": "oss-cn-hangzhou",
        "VJBLOG_OSS_BUCKET": "fixture-vjblog",
        "VJBLOG_OSS_PREFIX": "vjblog",
        "VJBLOG_OSS_PORT": str(worker_port),
        "VJBLOG_OSS_ACCESS_KEY_ID": "fixture-key",
        "VJBLOG_OSS_ACCESS_KEY_SECRET": "fixture-secret",
        "VJBLOG_OSS_PUBLIC_ORIGIN": "",
        "VJBLOG_OSS_ROLE_ARN": "",
        "VJBLOG_OSS_STS_TOKEN": "",
    }
    opener = build_opener(ProxyHandler({}))

    def request(path, token=None, data=None, method=None):
        headers = {"Authorization": f"Bearer {token}"} if token else {}
        if data is not None:
            headers["Content-Type"] = "application/json"
            data = json.dumps(data).encode()
        with opener.open(Request(f"http://127.0.0.1:{port}{path}", data, headers, method=method), timeout=5) as response:
            return json.load(response)

    def health_ready():
        try:
            request("/health")
        except OSError:
            return False
        return True

    subprocess.run([runtime, "run", migration], env=environment, check=True)
    with sqlite3.connect(root / "data/vjblog.db") as db:
        users_sql = db.execute("SELECT sql FROM sqlite_master WHERE name='users'").fetchone()[0]
        db.execute("DROP TABLE admin_list_preferences")
        db.execute("ALTER TABLE users RENAME TO current_users")
        db.execute(users_sql.replace(",'author'", ""))
        db.execute("INSERT INTO users SELECT * FROM current_users")
        db.execute("DROP TABLE current_users")
        db.executescript("""
            CREATE TABLE admin_list_preferences (
                user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
                collection TEXT NOT NULL CHECK (collection IN ('posts', 'pages', 'categories', 'tags', 'media')),
                page_size INTEGER NOT NULL CHECK (page_size IN (20, 50, 100)),
                PRIMARY KEY (user_id, collection)
            );
            INSERT INTO admin_list_preferences SELECT id, 'posts', 100 FROM users WHERE username = 'admin';
            ALTER TABLE post_revisions DROP COLUMN previous_status;
            ALTER TABLE page_revisions DROP COLUMN previous_status;
            INSERT INTO post_revisions(post_id, title, status, editor_username)
              SELECT id, 'Legacy publication snapshot', 'published', 'admin' FROM posts WHERE slug = 'hello-vjblog';
            DROP TABLE markdown_templates;
            CREATE TABLE markdown_templates (id INTEGER PRIMARY KEY, name TEXT NOT NULL COLLATE NOCASE UNIQUE,
                body_source TEXT NOT NULL);
            INSERT INTO markdown_templates VALUES(17, 'Existing template', '# Existing template');
        """)
    subprocess.run([runtime, "run", migration], env=environment, check=True)
    with sqlite3.connect(root / "data/vjblog.db") as db:
        db.execute("SAVEPOINT author_role")
        db.execute("INSERT INTO users(username,password_hash,role) VALUES('schema-author','fixture','author')")
        db.execute("ROLLBACK TO author_role")
        db.execute("RELEASE author_role")
        assert db.execute("PRAGMA foreign_key_check").fetchall() == []
        assert db.execute(
            "SELECT previous_status FROM post_revisions WHERE title = 'Legacy publication snapshot'"
        ).fetchone() == (None,)
    seed(root / "data/vjblog.db")
    server = subprocess.Popen([runtime, "run", api], env=environment)
    oss_fixture = worker = restored_api = restored_worker = ingress = None
    try:
        wait_for(health_ready)
        token = request("/api/auth/login", data={"username": "admin", "password": "admin"})["access_token"]
        assert request(ADMIN + "preferences/posts", token) == {"page_size": "100"}
        pattern = {"name": "Release checklist", "body_source": "## Summary\n\n- Verify deployment"}
        template_endpoint = ADMIN + "templates"
        assert request(template_endpoint + "/17", token)["body_source"] == "# Existing template"
        template_id = request(template_endpoint, token, pattern)["id"]
        template_list = request(template_endpoint + "?q=checklist&page_size=1", token)
        assert template_list["items"] == [{"id": template_id, "name": pattern["name"]}]
        assert request(f"{template_endpoint}/{template_id}", token) == {**pattern, "id": template_id}
        try:
            request(template_endpoint, token, {**pattern, "name": "release checklist"})
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("A duplicate template replaced or duplicated the first template")
        template_update = {
            "name": "Deployment checklist", "body_source": "# Updated Markdown",
            "expected_name": pattern["name"], "expected_body_source": pattern["body_source"],
        }
        assert request(f"{template_endpoint}/{template_id}", token, template_update, method="PATCH") == {"id": template_id}
        try:
            request(f"{template_endpoint}/{template_id}", token, template_update, method="PATCH")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "template_conflict"
        else:
            raise AssertionError("A stale template edit overwrote a newer version")
        assert request(f"{template_endpoint}/{template_id}", token)["body_source"] == "# Updated Markdown"
        try:
            request(f"{template_endpoint}/{template_id}", token, {
                "expected_name": pattern["name"], "expected_body_source": pattern["body_source"],
            }, method="DELETE")
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("A stale template delete removed a newer version")
        assert request(f"{template_endpoint}/{template_id}", token, {
            "expected_name": template_update["name"], "expected_body_source": template_update["body_source"],
        }, method="DELETE") == {"ok": True}
        assert request(template_endpoint, token)["items"] == [{"id": "17", "name": "Existing template"}]
        replacement_id = request(template_endpoint, token, {
            "name": template_update["name"], "body_source": template_update["body_source"],
        })["id"]
        assert replacement_id != template_id
        assert request(ADMIN + "activity?q=Legacy+publication+snapshot", token)["items"] == []
        for collection, size in (("users", "50"), ("comments", "100")):
            endpoint = ADMIN + f"preferences/{collection}"
            assert request(endpoint, token) == {"page_size": "20"}
            assert request(endpoint, token, {"page_size": size}, method="PATCH") == {"page_size": size}
        assert request(ADMIN + "preferences/users", token) == {"page_size": "50"}
        assert request(ADMIN + "preferences/comments", token) == {"page_size": "100"}

        def listing(collection, **query):
            suffix = f"?{urlencode(query)}" if query else ""
            return request(ADMIN + collection + suffix, token)

        def status(path):
            try:
                request(path, token)
            except HTTPError as error:
                return error.code
            return 200



        for collection in ("posts", "pages", "categories", "tags", "media"):
            if collection != "posts":
                assert set(listing(collection)) == {"items"}, collection
            empty = listing(collection, q="no fixture match", page=50, page_size=2)
            assert empty == {
                "items": [], "page": "1", "page_size": "2", "total_items": "0", "total_pages": "1",
            }, collection

        posts = listing("posts", q="LIST FIXTURE", status="draft", page=2, page_size=2, sort="title")
        assert [item["slug"] for item in posts["items"]] == ["list-fixture-post-2", "list-fixture-post-3"]
        assert posts["total_items"] == "5" and posts["total_pages"] == "3"
        assert all("body_source" not in item for item in posts["items"])
        default_posts = listing("posts")
        assert default_posts["page"] == "1" and default_posts["page_size"] == "20"
        assert default_posts["items"] and len(default_posts["items"]) <= 20
        assert all("body_source" not in item and "body_html" not in item for item in default_posts["items"])
        detail = request(f"{ADMIN}posts/{posts['items'][0]['id']}", token)["post"]
        assert detail["body_source"] == "body"

        recent = listing("posts", q="List fixture", page_size=2)
        assert [item["slug"] for item in recent["items"]] == ["list-fixture-post-4", "list-fixture-post-3"]

        pages = listing("pages", q="list fixture", status="draft", page=99, page_size=2)
        assert pages["page"] == "3" and pages["total_pages"] == "3"
        assert [item["slug"] for item in pages["items"]] == ["list-fixture-page-0"]
        assert "body_source" not in pages["items"][0]
        assert "body_source" in listing("pages")["items"][0]

        for collection in ("categories", "tags"):
            terms = listing(collection, q="fixture term", page=1, page_size=2, sort="name_desc")
            assert [item["slug"] for item in terms["items"]] == ["list-fixture-term-4", "list-fixture-term-3"]
            assert terms["total_items"] == "5"
            selected = listing(collection, ids=terms["items"][1]["id"], page_size=100)
            assert selected["items"] == [terms["items"][1]]
            assert status(ADMIN + collection + "?ids=0") == 400

        for collection, singular in (("posts", "post"), ("pages", "page")):
            content = listing(collection, q=f"list-fixture-{singular}-0")["items"][0]
            endpoint = f"{ADMIN}{collection}/{content['id']}/revisions"
            legacy = request(endpoint, token)
            assert len(legacy["items"]) == 30 and legacy["items"][0]["body_source"] == "Body 34"
            older = request(endpoint + "?page=2&page_size=20", token)
            assert older["total_items"] == "35" and len(older["items"]) == 15
            oldest = older["items"][-1]
            assert oldest["title"] == "Revision 0" and "body_source" not in oldest
            detail = request(f"{endpoint}/{oldest['id']}", token)["item"]
            assert detail == {**oldest, "body_source": "Body 0"}
            assert status(f"{ADMIN}{collection}/999999/revisions?page=1") == 404
            assert status(f"{ADMIN}{collection}/999999/revisions/{oldest['id']}") == 404

        images = listing("media", q="list fixture media", provider="local", mime="image", page_size=1000)
        assert images["page_size"] == "100"
        assert len(images["items"]) == 100 and images["total_items"] == "105"
        files = listing("media", provider="oss", mime="application/pdf")
        assert files["total_items"] == "1" and files["items"][0]["storage_provider"] == "oss"
        assert listing("media", q="%", page=1)["items"] == []
        dated = listing("media", uploaded_from="2026-11-20", uploaded_through="2026-11-20", mime="image", page_size=2)
        assert dated["total_items"] == "105" and len(dated["items"]) == 2
        assert listing("media", uploaded_through="2026-11-19", mime="image")["total_items"] == "0"
        assert status(ADMIN + "media?uploaded_from=2026-02-30") == 400
        assert status(ADMIN + "media?uploaded_from=2026-11-20&uploaded_through=2026-11-19") == 400
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE pages SET cover_media_id=(SELECT id FROM media WHERE storage_path='/media/uploads/0.png')")
            db.execute("UPDATE posts SET body_html='<p><img src=\"/media/uploads/1.png?size=1\"></p>' WHERE slug='list-fixture-post-1'")
        references = listing("media", q="List fixture media", sort="name", page_size=3, references=1)
        assert [item["reference_status"] for item in references["items"]] == [
            "referenced", "referenced", "no_current_reference",
        ]
        media_id = images["items"][0]["id"]
        bulk_path = ADMIN + "media/bulk"
        invalid_batches = ([media_id, media_id], [media_id, "bad"], list(range(1, 102)))
        for ids in invalid_batches:
            try:
                request(bulk_path, token, {"operation": "update_alt_text", "ids": ids, "alt_text": "invalid batch"})
            except HTTPError as error:
                assert error.code == 400
            else:
                raise AssertionError("Accepted invalid media IDs")
        assert listing("media", q="invalid batch")["total_items"] == "0"
        result = request(bulk_path, token, {"operation": "update_alt_text", "ids": [media_id, "999999"], "alt_text": "Batch result"})
        assert result == {"ok": False, "operation": "update_alt_text", "updated": "1", "results": [
            {"id": media_id, "status": "updated"}, {"id": "999999", "status": "not_found"},
        ]}
        assert listing("media", q="Batch result")["items"][0]["id"] == media_id
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE posts SET status='published', published_at='2020-01-02 00:00:00' WHERE slug LIKE 'list-fixture-post-%'")
            author_id = db.execute("SELECT id FROM users WHERE username='admin'").fetchone()[0]
            db.execute("UPDATE posts SET author_id=? WHERE slug='list-fixture-post-1'", (author_id,))
            for collection, singular in (("categories", "category"), ("tags", "tag")):
                db.execute(
                    f"INSERT INTO post_{collection}(post_id,{singular}_id) "
                    f"SELECT posts.id,{collection}.id FROM posts CROSS JOIN {collection} "
                    f"WHERE posts.slug LIKE 'list-fixture-post-%' AND {collection}.slug='list-fixture-term-0'"
                )
        settings = request(ADMIN + "settings", token)["settings"]
        assert settings["public_article_page_size"] == "10"
        for invalid in ("0", "51", "x", "", 2):
            try:
                request(ADMIN + "settings", token, {**settings, "public_article_page_size": invalid}, method="PATCH")
            except HTTPError as error:
                assert error.code == 400
            else:
                raise AssertionError(f"Accepted invalid page size {invalid!r}")
        updated = request(ADMIN + "settings", token, {**settings, "public_article_page_size": "2"}, method="PATCH")
        assert updated["settings"]["public_article_page_size"] == "2"
        for path in (
            "/api/posts", "/api/search?q=List+fixture", "/api/archive/2020", "/api/archive/2020/01",
            "/api/categories/list-fixture-term-0", "/api/tags/list-fixture-term-0",
        ):
            result = request(path)
            assert result["page_size"] == "2" and len(result["items"]) == 2, path
        assert request("/api/posts?limit=3")["page_size"] == "3"
        category = listing("categories", q="List fixture term 0")["items"][0]["id"]
        tag = listing("tags", q="List fixture term 0")["items"][0]["id"]
        other_tag = listing("tags", q="List fixture term 1")["items"][0]["id"]
        filtered = listing("posts", q="List fixture", category_id=category, tag_id=tag,
                           published_from="2020-01-02", published_through="2020-01-02", status_counts=1, page_size=2)
        assert filtered["total_items"] == "5" and filtered["status_counts"] == {"published": "5"}
        assert listing("posts", q="List fixture", category_id=category, author_id=author_id)["total_items"] == "1"
        unassigned = listing("posts", q="list-fixture-post-1", author_id="unassigned", page_size=1)
        assert unassigned["total_items"] == str(
            int(listing("posts", q="list-fixture-post-1")["total_items"]) - 1
        )
        assert all(item["slug"] != "list-fixture-post-1" for item in unassigned["items"])
        owned = listing("posts", q="list-fixture-post-1", author_id=author_id)["items"][0]
        author_route = f"{ADMIN}posts/{owned['id']}/author"
        assert request(author_route, token, {
            "author_id": str(author_id), "expected_updated_at": owned["updated_at"],
        }, "PATCH")["updated_at"] == owned["updated_at"]
        removal = {"author_id": "unassigned", "expected_updated_at": owned["updated_at"]}
        cleared = request(author_route, token, removal, "PATCH")
        assert request(author_route, token, {
            **removal, "expected_updated_at": cleared["updated_at"],
        }, "PATCH") == cleared
        assert listing("posts", q=owned["slug"], author_id=author_id)["total_items"] == "0"
        try:
            request(author_route, token, removal, "PATCH")
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Stale article version accepted")
        request(author_route, token, {
            "author_id": str(author_id), "expected_updated_at": cleared["updated_at"],
        }, "PATCH")
        assert listing("posts", q=owned["slug"], author_id=author_id)["total_items"] == "1"
        assert listing("posts", category_id=category, tag_id=other_tag)["total_items"] == "0"
        assert listing("posts", category_id=category, published_through="2020-01-01")["total_items"] == "0"
        assert status(ADMIN + "posts?tag_id=oops") == 400
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO post_trash SELECT id, status FROM posts WHERE slug='list-fixture-post-0'")
        published = listing("posts", q="List fixture", status="published", status_counts=1, page_size=2)
        assert published["status_counts"] == {"published": "4", "trash": "1"}
        assert published["total_items"] == "4" and len(published["items"]) == 2
        trash = listing("posts", q="List fixture", status="trash", status_counts=1)
        assert trash["status_counts"] == published["status_counts"]
        assert [item["slug"] for item in trash["items"]] == ["list-fixture-post-0"]
        assert listing("pages", q="List fixture", status="published", status_counts=1)["status_counts"] == {"draft": "5"}
        assert listing("posts", q="no fixture match", status_counts=1)["status_counts"] == {}
        legacy_settings = {key: value for key, value in settings.items() if key != "public_article_page_size"}
        assert request(ADMIN + "settings", token, legacy_settings, method="PATCH")["settings"]["public_article_page_size"] == "2"
        page_id = listing("pages", q="list-fixture-page-0", page=1)["items"][0]["id"]
        identity = {**legacy_settings, "author_display_name": "Fixture Author", "author_bio": "Saved bio"}
        saved_identity = request(ADMIN + "settings", token, identity, method="PATCH")["settings"]
        assert saved_identity["author_display_name"] == "Fixture Author"
        site_only = {key: value for key, value in legacy_settings.items() if not key.startswith("author_")}
        try:
            request(ADMIN + "settings", token, {**site_only, "home_page_id": page_id}, method="PATCH")
        except HTTPError as error:
            assert error.code == 400
        else:
            raise AssertionError("Accepted an unpublished homepage")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE pages SET status='published' WHERE id=?", (page_id,))
            nav_page_id = db.execute("INSERT INTO pages(title,slug,status) VALUES('Navigation fixture', 'navigation-fixture', 'published')").lastrowid
        for current_id, order, label in ((page_id, "2", "Fixture home link"), (str(nav_page_id), "1", "Fixture second link")):
            endpoint = f"{ADMIN}pages/{current_id}"
            page_before = request(endpoint, token)["page"]
            nav_change = {"show_in_nav": "1", "nav_order": order, "nav_label": label, "expected_updated_at": page_before["updated_at"]}
            assert request(endpoint + "/navigation", token, nav_change, method="PATCH") == {"id": current_id}
            assert request(endpoint, token)["page"]["body_source"] == page_before["body_source"]
            try:
                request(endpoint + "/navigation", token, nav_change, method="PATCH")
            except HTTPError as error:
                assert error.code == 409
            else:
                raise AssertionError("Accepted stale navigation change")
        assert request("/api/navigation")["items"][:2] == [
            {"slug": "navigation-fixture", "label": "Fixture second link", "order": "1"},
            {"slug": "list-fixture-page-0", "label": "Fixture home link", "order": "2"},
        ]
        managed = listing("pages", navigation="visible", sort="navigation")["items"]
        assert [row["id"] for row in managed[:2]] == [str(nav_page_id), page_id]
        assert request(f"{ADMIN}pages/{nav_page_id}/navigation", token, {
            "show_in_nav": "0", "nav_order": "1", "nav_label": "", "expected_updated_at": managed[0]["updated_at"],
        }, method="PATCH") == {"id": str(nav_page_id)}
        assert not any(item["slug"] == "navigation-fixture" for item in request("/api/navigation")["items"])
        selected_home = request(ADMIN + "settings", token, {**site_only, "home_page_id": page_id, "public_theme": "classic"}, method="PATCH")["settings"]
        assert selected_home["home_page_id"] == page_id and selected_home["author_bio"] == "Saved bio"
        metadata = request("/api/metadata")
        assert metadata["home_page_slug"] == "list-fixture-page-0" and metadata["public_theme"] == "classic"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE pages SET status='draft' WHERE id=?", (page_id,))
        assert request("/api/metadata")["home_page_slug"] == ""
        assert request(ADMIN + "settings", token)["settings"]["home_page_id"] == "0"
        assert request(ADMIN + "settings", token)["settings"]["author_display_name"] == "Fixture Author"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            temporary_id = db.execute("INSERT INTO pages(title,slug,status) VALUES('Temporary', 'temporary-home', 'published')").lastrowid
        request(ADMIN + "settings", token, {**site_only, "home_page_id": str(temporary_id)}, method="PATCH")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM pages WHERE id=?", (temporary_id,))
            db.execute("INSERT INTO pages(id,title,slug,status) VALUES(?, 'Replacement', 'replacement-home', 'published')", (temporary_id,))
        assert request("/api/metadata")["home_page_slug"] == ""
        request(ADMIN + "settings", token, {**site_only, "home_page_id": "0"}, method="PATCH")
        for collection, singular in (("posts", "post"), ("pages", "page")):
            row = listing(collection, q=f"list-fixture-{singular}-0" if singular == "page" else "list-fixture-post-1", page=1)["items"][0]
            endpoint = f"{ADMIN}{collection}/{row['id']}"
            before = request(endpoint, token)[singular]
            change = {"title": "Quick edited", "slug": f"quick-{singular}", "status": "published",
                      "expected_updated_at": row["updated_at"]}
            assert request(endpoint + "/quick-edit", token, change, method="PATCH") == {"id": row["id"]}
            after = request(endpoint, token)[singular]
            assert after["title"] == change["title"] and after["slug"] == change["slug"]
            assert after["body_source"] == before["body_source"]
            if singular == "post":
                assert after["category_ids"] == before["category_ids"]
                assert after["tag_ids"] == before["tag_ids"]
                assert after["published_at"] == before["published_at"]
            assert request(endpoint + "/revisions?page=1", token)["items"][0]["title"] == change["title"]
            try:
                request(endpoint + "/quick-edit", token, {**change, "title": "Stale title"}, method="PATCH")
            except HTTPError as error:
                assert error.code == 409 and json.load(error)["error"] == "content_conflict"
            else:
                raise AssertionError("Accepted stale Quick Edit")
            batch = request(ADMIN + collection + "/batch-status", token, {"status": "draft", "items": [
                {"id": row["id"], "expected_updated_at": after["updated_at"]},
                {"id": "999999", "expected_updated_at": after["updated_at"]},
            ]}, method="PATCH")["results"]
            assert batch[0] == {"id": row["id"], "outcome": ""}
            assert batch[1]["id"] == "999999" and batch[1]["outcome"]
            latest = request(endpoint, token)[singular]
            assert latest["status"] == "draft"
            assert all(latest[field] == after[field] for field in ("title", "slug", "body_source"))
            if singular == "post":
                endpoint_taxonomy = ADMIN + "posts/batch-taxonomy"
                other_category = listing("categories", q="List fixture term 1")["items"][0]["id"]
                for kind, term_id, field in (("category", other_category, "category_ids"), ("tag", other_tag, "tag_ids")):
                    prior_ids = latest[field]
                    target = {"id": row["id"], "expected_updated_at": latest["updated_at"]}
                    payload = {"kind": kind, "term_id": term_id, "operation": "add", "items": [target]}
                    assert request(endpoint_taxonomy, token, payload, method="PATCH")["results"] == [{"id": row["id"], "outcome": ""}]
                    latest = request(endpoint, token)[singular]
                    assert set(latest[field]) == {*prior_ids, term_id}
                    assert request(endpoint_taxonomy, token, payload, method="PATCH")["results"][0]["outcome"]
                    target["expected_updated_at"] = latest["updated_at"]
                    assert request(endpoint_taxonomy, token, payload, method="PATCH")["results"][0]["outcome"] == ""
                    assert request(endpoint, token)[singular]["updated_at"] == latest["updated_at"]
                    assert request(endpoint_taxonomy, token, {**payload, "operation": "remove"}, method="PATCH")["results"][0]["outcome"] == ""
                    latest = request(endpoint, token)[singular]
                    assert latest[field] == prior_ids and latest["body_source"] == before["body_source"]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.executemany(
                "INSERT INTO posts(title,slug,status) VALUES(?,?,'draft')",
                [(f"Batch Trash {index}", f"batch-trash-{index}") for index in range(100)],
            )
        target_rows = listing("posts", q="Batch Trash", page_size=100)["items"]
        targets = [{"id": row["id"], "expected_updated_at": row["updated_at"]} for row in target_rows]
        trash_endpoint = ADMIN + "posts/batch-trash"
        result = request(trash_endpoint, token, {"operation": "trash", "items": targets})["results"]
        assert result == [{"id": item["id"], "outcome": ""} for item in targets]
        stale = request(trash_endpoint, token, {"operation": "recover", "items": targets[:1]})["results"]
        assert stale[0]["outcome"]
        assert listing("posts", q="Batch Trash", status="trash", page_size=100)["total_items"] == "100"
        trash_rows = listing("posts", q="Batch Trash", status="trash", page_size=100)["items"]
        recover_targets = [{"id": row["id"], "expected_updated_at": row["updated_at"]} for row in trash_rows]
        recovered = request(trash_endpoint, token, {"operation": "recover", "items": recover_targets})["results"]
        assert recovered == [{"id": item["id"], "outcome": ""} for item in recover_targets]
        assert listing("posts", q="Batch Trash", status="draft")["total_items"] == "100"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            post_id = db.execute("SELECT id FROM posts WHERE slug='list-fixture-post-2'").fetchone()[0]
            insert = "INSERT INTO comments(post_id,parent_comment_id,author_name,author_email,author_ip,body,status) VALUES(?,?,?,'private@example.test','127.0.0.1',?,?)"
            oldest = db.execute(insert, (post_id, 0, "Oldest", "Oldest thread", "approved")).lastrowid
            db.executemany(insert, [(post_id, 0, f"Reader {i}", f"Thread {i}", "approved") for i in range(20)])
            db.execute(insert, (post_id, oldest, "Reply", "Approved reply", "approved"))
            db.execute(insert, (post_id, oldest, "Private reply", "Not public", "pending"))
            pending = db.execute(insert, (post_id, 0, "Pending", "Pending thread", "pending")).lastrowid
            db.execute(insert, (post_id, pending, "Hidden", "Reply below pending thread", "approved"))
        comments = "/api/posts/list-fixture-post-2/comments"
        first = request(comments)
        assert first["total_items"] == "21" and first["total_pages"] == "2" and len(first["items"]) == 20
        last = request(comments + "?page=99")
        assert last["page"] == "2" and len(last["items"]) == 1
        root_comment = last["items"][0]
        assert root_comment["id"] == str(oldest)
        assert [reply["body"] for reply in root_comment["replies"]] == ["Approved reply"]
        assert set(root_comment) == {"id", "author_name", "body", "created_at", "replies"}
        assert set(root_comment["replies"][0]) == {"id", "author_name", "body", "created_at"}
        comment_settings = request(ADMIN + "settings", token)["settings"]
        assert comment_settings["public_comment_page_size"] == "20"
        assert comment_settings["default_accepting_comments"] == "0"
        request(ADMIN + "settings", token, {**comment_settings, "default_accepting_comments": "1"}, method="PATCH")
        new_discussion_post = request(ADMIN + "posts", token, {
            "title": "Default discussion fixture", "slug": "default-discussion-fixture", "status": "draft",
        })["post"]
        new_discussion = listing("posts", q="default-discussion-fixture")["items"][0]
        assert new_discussion["accepting_comments"] == "1"
        new_endpoint = f"{ADMIN}posts/{new_discussion_post['id']}"
        editable = request(new_endpoint, token)["post"]
        assert editable["accepting_comments"] == "1"
        request(new_endpoint, token, {**editable, "expected_updated_at": editable["updated_at"],
                                     "accepting_comments": "0"}, method="PATCH")
        assert request(new_endpoint, token)["post"]["accepting_comments"] == "0"
        closed_post = request(ADMIN + "posts", token, {
            "title": "Explicit closed discussion", "slug": "explicit-closed-discussion",
            "status": "draft", "accepting_comments": "0",
        })["post"]
        assert request(f"{ADMIN}posts/{closed_post['id']}", token)["post"]["accepting_comments"] == "0"
        try:
            request(ADMIN + "posts", token, {
                "title": "Invalid discussion", "slug": "invalid-discussion", "accepting_comments": False,
            })
        except HTTPError as error:
            assert error.code == 400
        else:
            raise AssertionError("Post creation accepted a non-string discussion override")
        closed_editor = request(new_endpoint, token)["post"]
        request(new_endpoint + "/discussion", token, {
            "accepting_comments": "1", "expected_updated_at": closed_editor["updated_at"],
        }, method="PATCH")
        try:
            request(new_endpoint, token, {**closed_editor, "expected_updated_at": closed_editor["updated_at"]},
                    method="PATCH")
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("A stale editor overwrote a newer discussion setting")
        try:
            request(new_endpoint + "/discussion", token, {
                "accepting_comments": "0", "expected_updated_at": closed_editor["updated_at"],
            }, method="PATCH")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "content_conflict"
        else:
            raise AssertionError("A stale list action overwrote a newer discussion setting")
        assert request(new_endpoint, token)["post"]["accepting_comments"] == "1"
        assert request(f"{ADMIN}posts/{new_discussion_post['id']}/discussion", token,
                       {"accepting_comments": "0"}, method="PATCH") == {"accepting_comments": "0"}
        assert listing("posts", q="default-discussion-fixture")["items"][0]["accepting_comments"] == "0"
        request(ADMIN + "settings", token, comment_settings, method="PATCH")
        try:
            request(ADMIN + "settings", token, {**comment_settings, "public_comment_page_size": "0"}, method="PATCH")
        except HTTPError as error:
            assert error.code == 400
        else:
            raise AssertionError("Accepted a zero comment page size")
        request(ADMIN + "settings", token, {**comment_settings, "public_comment_page_size": "5"}, method="PATCH")
        resized = request(comments + "?page=99")
        assert resized["page"] == "5" and resized["page_size"] == "5" and resized["total_items"] == "21"
        assert resized["items"] == [root_comment]
        request(ADMIN + "settings", token, comment_settings, method="PATCH")
        assert status("/api/posts/list-fixture-post-0/comments") == 404
        discussion = f"{ADMIN}posts/{post_id}/discussion"
        submission = {"author_name": "Guest", "body": "Awaiting moderation", "parent_id": str(oldest)}
        try:
            request(comments, data=submission)
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Accepted a submission while discussion was closed")
        assert request(discussion, token, {"accepting_comments": "1"}, method="PATCH")["accepting_comments"] == "1"
        assert request(comments)["accepting_comments"] == "1"
        assert request(comments, data=submission) == {"status": "pending"}
        assert request(comments + "?page=2")["items"][0]["replies"] == root_comment["replies"]
        try:
            request(comments, data={**submission, "parent_id": str(pending)})
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Accepted a reply to a pending thread")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute("SELECT status, author_email, author_ip FROM comments WHERE body='Awaiting moderation'").fetchone() == ("pending", "", "")
        queue = listing("comments", post_id=post_id, status="pending", q="Awaiting moderation", page_size=1)
        assert queue["total_items"] == "1"
        comment_id = queue["items"][0]["id"]
        assert "author_email" not in queue["items"][0]
        original_version = queue["items"][0]["version"]
        version = original_version
        for new_status in ("approved", "spam", "trash"):
            changed = request(ADMIN + "comments/moderate", token, {
                "status": new_status, "items": [{"id": comment_id, "expected_version": version}],
            }, method="PATCH")
            assert changed["results"] == [{"id": comment_id, "outcome": ""}]
            updated_queue = listing("comments", post_id=post_id, status=new_status, q="Awaiting moderation")
            assert updated_queue["total_items"] == "1"
            version = updated_queue["items"][0]["version"]
            replies = request(comments + "?page=2")["items"][0]["replies"]
            assert any(item["id"] == comment_id for item in replies) == (new_status == "approved")
        restored = request(ADMIN + "comments/moderate", token, {
            "status": "pending", "items": [{"id": comment_id, "expected_version": version}],
        }, method="PATCH")
        assert restored["results"] == [{"id": comment_id, "outcome": ""}]
        restored_queue = listing("comments", post_id=post_id, status="pending", q="Awaiting moderation")
        assert restored_queue["items"][0]["version"] != original_version
        conflict = request(ADMIN + "comments/moderate", token, {
            "status": "approved", "items": [{"id": comment_id, "expected_version": original_version}],
        }, method="PATCH")
        assert conflict["results"][0]["outcome"]
        assert request(discussion, token, {"accepting_comments": "0"}, method="PATCH")["accepting_comments"] == "0"
        assert request(comments)["accepting_comments"] == "0"
        root_row = listing("comments", post_id=post_id, status="approved", q="Oldest thread")["items"][0]
        assert root_row["post_is_public"] == "1"
        moderator_reply = request(f"{ADMIN}comments/{oldest}/reply", token, {
            "body": "Moderator response", "author_name": "Ignored", "expected_version": root_row["version"],
        })
        assert moderator_reply == {"status": "approved"}
        moderator_public = request(comments + "?page=2")["items"][0]["replies"][-1]
        assert moderator_public["body"] == "Moderator response" and moderator_public["author_name"] == "Fixture Author"
        export_path = f"{ADMIN}comments/export/{post_id}"
        export_request = Request(f"http://127.0.0.1:{port}{export_path}", headers={"Authorization": f"Bearer {token}"})
        with opener.open(export_request, timeout=5) as exported:
            assert "no-store" in exported.headers["Cache-Control"]
            archive = json.load(exported)
        assert archive["post_id"] == str(post_id)
        assert any(item["author_email"] == "private@example.test" for item in archive["items"])
        assert any(item["id"] == str(pending) and item["status"] == "pending" for item in archive["items"])
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO users(username,password_hash,role) SELECT 'export-editor',password_hash,'editor' FROM users WHERE username='admin'")
        editor_session = request("/api/auth/login", data={"username": "export-editor", "password": "admin"})
        editor_token = editor_session["access_token"]
        try:
            request(export_path, editor_token)
        except HTTPError as error:
            assert error.code == 403
        else:
            raise AssertionError("An editor exported restricted comment data")
        erase_path = ADMIN + "comments/erase"
        erase_payload = {"items": [{"id": str(oldest), "expected_version": root_row["version"]}]}
        try:
            request(erase_path, editor_token, erase_payload, method="PATCH")
        except HTTPError as error:
            assert error.code == 403
        else:
            raise AssertionError("An editor erased restricted comment data")
        erased = request(erase_path, token, erase_payload, method="PATCH")
        assert erased["results"] == [{"id": str(oldest), "outcome": ""}]
        redacted = request(comments + "?page=2")["items"][0]
        assert redacted["author_name"] == "Removed" and redacted["body"] == "[Comment removed]"
        assert redacted["replies"][-1] == moderator_public
        archived_root = next(item for item in request(export_path, token)["items"] if item["id"] == str(oldest))
        assert all(archived_root[field] == "" for field in ("author_email", "author_url", "author_ip"))
        assert request(erase_path, token, erase_payload, method="PATCH")["results"][0]["outcome"]
        users = listing("users", q="export-editor", page=9, page_size=1)
        assert users["page"] == "1" and users["total_items"] == "1"
        editor_id = users["items"][0]["id"]
        assert users["items"][0]["role"] == "editor" and "password_hash" not in users["items"][0]
        matching_editors = listing("users", q="export", status="active", role="editor", page=2, page_size=1)
        assert matching_editors["page"] == "1" and matching_editors["total_items"] == "1"
        assert matching_editors["items"][0]["id"] == editor_id
        assert listing("users", q="export", status="active", role="admin")["total_items"] == "0"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE users SET created_at = '2026-10-01 00:00:00' WHERE username IN ('admin', 'export-editor')")
        assert listing("users", sort="newest", page_size=1)["items"][0]["id"] == editor_id
        assert listing("users", sort="oldest", page=2, page_size=1)["items"][0]["id"] == editor_id
        assert listing("authors", id=editor_id)["total_items"] == "0"
        assert listing("authors", q="export-editor", assignable=1)["items"] == [
            {"id": editor_id, "username": "export-editor", "display_name": ""},
        ]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE posts SET author_id=? WHERE slug='list-fixture-post-2'", (editor_id,))
        authors = request(ADMIN + "authors?q=export-editor&page_size=1", editor_token)
        assert authors["items"] == [{"id": editor_id, "username": "export-editor", "display_name": ""}]
        user_toggle = f"{ADMIN}users/{editor_id}/active"
        for path, rejected_token, data, method, expected in (
            (ADMIN + "users", editor_token, None, None, 403),
            (f"{ADMIN}users/{author_id}/active", token, {"is_active": "0"}, "PATCH", 409),
        ):
            try:
                request(path, rejected_token, data, method)
            except HTTPError as error:
                assert error.code == expected
            else:
                raise AssertionError("Unexpected access to user management")
        assert request(user_toggle, token, {"is_active": "0"}, method="PATCH") == {}
        assert listing("users", q="export-editor", status="inactive")["total_items"] == "1"
        assert listing("authors", id=editor_id)["total_items"] == "1"
        assert listing("authors", id=editor_id, assignable=1)["total_items"] == "0"
        assert listing("posts", author_id=editor_id)["total_items"] == "1"
        try:
            request("/api/auth/session", editor_token)
        except HTTPError as error:
            assert error.code == 403
        else:
            raise AssertionError("Deactivated access token still worked")
        assert request(user_toggle, token, {"is_active": "1"}, method="PATCH") == {}
        try:
            request("/api/auth/session", editor_token)
        except HTTPError as error:
            assert error.code == 403
        else:
            raise AssertionError("Reactivated account restored an old access token")
        try:
            request("/api/auth/refresh", data={"refresh_token": editor_session["refresh_token"]})
        except HTTPError as error:
            assert error.code == 401
        else:
            raise AssertionError("Reactivated account restored a revoked refresh token")
        assert request("/api/auth/login", data={"username": "export-editor", "password": "admin"})["access_token"] != editor_token
        account = {
            "username": "provisioned-editor", "display_name": "Provisioned Editor", "role": "editor",
            "password_hash": "$2b$12$abcdefghijklmnopqrstuuTAABmMxvu5JciO5EHt6Zx1cHZohHE6y",
        }
        assert request(ADMIN + "users", token, account) == {}
        assert listing("users", q="Provisioned Editor", status="active")["total_items"] == "1"
        signed_in = request("/api/auth/login", data={"username": account["username"], "password": "fixture-only-password"})
        assert request("/api/auth/session", signed_in["access_token"])["user"]["role"] == "editor"
        editor_access = signed_in["access_token"]
        editor_row = listing("posts", q="batch-trash-99", status="draft")["items"][0]
        editor_change = {"title": "Editor published this draft", "slug": editor_row["slug"], "status": "published",
                         "expected_updated_at": editor_row["updated_at"]}
        assert request(f"{ADMIN}posts/{editor_row['id']}/quick-edit", editor_access, editor_change, method="PATCH") == {"id": editor_row["id"]}
        assert request("/api/posts/batch-trash-99")["post"]["title"] == editor_change["title"]
        editor_activity, = listing("activity", kind="post", q=account["username"])["items"]
        assert editor_activity["content_id"] == editor_row["id"]
        assert editor_activity["previous_status"] == "draft" and editor_activity["status"] == "published"
        assert editor_activity["actor"] == account["username"]
        author_account = {**account, "username": "provisioned-author", "display_name": "Provisioned Author", "role": "author"}
        assert request(ADMIN + "users", token, author_account) == {}
        assert listing("users", q="provisioned-author", role="author")["total_items"] == "1"
        author_session = request("/api/auth/login", data={
            "username": author_account["username"], "password": "fixture-only-password",
        })
        refreshed_author = request("/api/auth/refresh", data={"refresh_token": author_session["refresh_token"]})
        author_token = refreshed_author["access_token"]
        assert request("/api/auth/session", author_token)["user"]["role"] == "author"
        author_id_for_scope = listing("users", q="provisioned-author")["items"][0]["id"]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE posts SET author_id=? WHERE slug IN ('batch-trash-98', 'batch-trash-99')", (author_id_for_scope,))
        author_posts = request(ADMIN + "posts?q=batch-trash&status_counts=1&page_size=1", author_token)
        assert author_posts["total_items"] == "1" and author_posts["status_counts"] == {"draft": "1"}
        assert author_posts["items"][0]["slug"] == "batch-trash-98"
        own_post_id = author_posts["items"][0]["id"]
        assert request(f"{ADMIN}posts/{own_post_id}", author_token)["post"]["slug"] == "batch-trash-98"
        for rejected_post_id in (owned["id"], editor_row["id"]):
            try:
                request(f"{ADMIN}posts/{rejected_post_id}", author_token)
            except HTTPError as error:
                assert error.code == 404
            else:
                raise AssertionError("Author accessed a post outside the editable draft scope")
        assert request(ADMIN + f"posts?author_id={editor_id}", author_token)["total_items"] == "0"
        author_draft = {"title": "Author draft", "slug": "author-created-draft", "body_source": "# Draft",
                        "status": "draft", "author_id": str(editor_id)}
        for forbidden_status in ("published", "scheduled"):
            try:
                request(ADMIN + "posts", author_token, {**author_draft, "status": forbidden_status})
            except HTTPError as error:
                assert error.code == 403
            else:
                raise AssertionError("Author created a post outside the draft state")
        created_draft = request(ADMIN + "posts", author_token, author_draft)
        created_rows = request(ADMIN + "posts?q=author-created-draft", author_token)["items"]
        assert len(created_rows) == 1 and created_rows[0]["author_id"] == author_id_for_scope
        assert created_rows[0]["id"] == created_draft["post"]["id"]
        draft_route = f"{ADMIN}posts/{created_rows[0]['id']}"
        draft_edit = {**author_draft, "title": "Edited author draft", "expected_updated_at": created_rows[0]["updated_at"]}
        saved_author_draft = request(draft_route, author_token, draft_edit, "PATCH")["post"]
        assert request(draft_route, author_token)["post"]["title"] == draft_edit["title"]
        for path, payload, expected in (
            (draft_route, draft_edit, 409),
            (f"{ADMIN}posts/{owned['id']}", draft_edit, 404),
            (draft_route, {**draft_edit, "status": "published", "expected_updated_at": saved_author_draft["updated_at"]}, 403),
        ):
            try:
                request(path, author_token, payload, "PATCH")
            except HTTPError as error:
                assert error.code == expected
            else:
                raise AssertionError("Author draft edit exceeded allowed scope")
        review_version = saved_author_draft["updated_at"]
        review_payload = {"action": "submit", "expected_updated_at": review_version}
        assert request(draft_route + "/review", author_token, review_payload, "PATCH") == {"ok": True}
        for path, payload, expected in (
            (draft_route + "/review", {**review_payload, "action": "approve"}, 403),
            (f"{ADMIN}posts/{owned['id']}/review", review_payload, 409),
            (draft_route, {**draft_edit, "expected_updated_at": review_version}, 409),
        ):
            try:
                request(path, author_token, payload, "PATCH")
            except HTTPError as error:
                assert error.code == expected
            else:
                raise AssertionError("Author review exceeded allowed scope")
        request(draft_route + "/review", editor_access, {**review_payload, "action": "return"}, "PATCH")
        returned_edit = request(draft_route, author_token, {
            **draft_edit, "body_source": "# Revised draft", "expected_updated_at": review_version,
        }, "PATCH")["post"]
        assert returned_edit["updated_at"] != review_version
        preview = request(ADMIN + "content/preview", author_token, {"body_source": "# Author preview"})
        assert "<h1" in preview["body_html"] and "Author preview</h1>" in preview["body_html"]
        for path in ("pages", "users"):
            try:
                request(ADMIN + path, author_token)
            except HTTPError as error:
                assert error.code == 403
            else:
                raise AssertionError("Author inherited a publishing staff endpoint")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO wxr_redirects VALUES('/2020/old-editor-title','post',?)", (editor_row["id"],))
        redirect = "/api/legacy-redirect?path=%2F2020%2Fold-editor-title"
        assert request(redirect) == {"kind": "post", "slug": "batch-trash-99"}
        with sqlite3.connect(root / "data/vjblog.db") as db:
            draft_id = db.execute("INSERT INTO posts(title,slug,status,body_source) VALUES('Imported fixture','imported-fixture','draft','Body awaiting render')").lastrowid
            db.execute("INSERT INTO wxr_imports VALUES('migration-fixture','42','post',?,'publish','2000-01-01 00:00:00')", (draft_id,))
            db.execute("INSERT INTO wxr_redirects VALUES('/draft-import','post',?)", (draft_id,))
            draft_version = db.execute("SELECT updated_at FROM posts WHERE id=?", (draft_id,)).fetchone()[0]
        assert status("/api/legacy-redirect?path=%2Fdraft-import") == 404
        try:
            request(f"{ADMIN}posts/{draft_id}/quick-edit", token, {"mode": "status", "status": "published",
                                                                "expected_updated_at": draft_version}, method="PATCH")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "body_requires_editor"
        else:
            raise AssertionError("Quick Edit published an unrendered WXR body")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM posts WHERE id=?", (editor_row["id"],))
        assert status(redirect) == 404
        try:
            request(ADMIN + "settings", editor_access, {"site_title": "Unauthorized", "public_theme": "default"}, method="PATCH")
        except HTTPError as error:
            assert error.code == 403
        else:
            raise AssertionError("An editor changed site settings")
        for rejected_token, candidate, expected in (
            (token, account, 409),
            (token, {**account, "password_hash": "invalid"}, 400),
            (signed_in["access_token"], {**account, "username": "unauthorized"}, 403),
        ):
            try:
                request(ADMIN + "users", rejected_token, candidate)
            except HTTPError as error:
                assert error.code == expected
            else:
                raise AssertionError("Unexpected account provisioning result")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM posts WHERE id=?", (post_id,))
            db.execute("INSERT INTO posts(id,title,slug,status) VALUES(?, 'Reused post', 'reused-comment-post', 'published')", (post_id,))
        assert request("/api/posts/reused-comment-post/comments")["items"] == []
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO comments(id,post_id,author_name,author_email,body) VALUES(?,?, 'Replacement reader', '', 'Reused ID')", (comment_id, post_id))
        reused = request(ADMIN + "comments/moderate", token, {
            "status": "approved", "items": [{"id": comment_id, "expected_version": original_version}],
        }, method="PATCH")
        assert reused["results"][0]["outcome"]
        assert request("/api/posts/reused-comment-post/comments")["items"] == []

        # Portability runs against a fresh API process and the existing CMS data.
        server.terminate()
        server.wait(timeout=8)
        server = subprocess.Popen([runtime, "run", api], env=environment)
        wait_for(health_ready)
        token = request("/api/auth/login", data={"username": "admin", "password": "admin"})["access_token"]

        reviewed_files = root / "reviewed-files"
        reviewed_files.mkdir()
        preflight = root / "preflight.json"
        preflight.write_text(json.dumps({
            "format": "vjblog-wxr-preflight",
            "version": 1,
            "attachments": [
                {"source_id": "41", "url": "https://old.example/41.txt", "issues": [], "caption": "山" * 501},
                {"source_id": "42", "url": "https://old.example/42.txt", "issues": []},
            ],
        }))
        (reviewed_files / "41.txt").write_text("First WXR attachment")

        def transfer(*options):
            result = subprocess.run([
                "node", REPO / "vjblog/scripts/wxr-transfer-media.mjs",
                preflight, reviewed_files, "test-import", f"http://127.0.0.1:{port}", *options,
            ], env={**environment, "VJBLOG_ACCESS_TOKEN": token}, capture_output=True, text=True, timeout=20)
            return result.returncode, json.loads(result.stdout)["attachments"]

        status_code, (first, missing) = transfer()
        assert status_code == 1 and first["status"] == "uploaded" and missing["status"] == "failed"
        failed_transfers = listing("wordpress-attachment-transfers", status="failed", q="test-import")
        assert failed_transfers["total_items"] == "1"
        assert failed_transfers["items"][0]["source_id"] == "42"
        assert failed_transfers["items"][0]["failure_stage"] == "local_file"
        assert first["storage_provider"] == "local"
        assert first["warnings"] == ["caption_too_long"]
        assert listing("media", q="wxr-test-import-41")["items"][0]["caption"] == ""
        assert (root / first["storage_path"].lstrip("/")).read_bytes() == b"First WXR attachment"
        (reviewed_files / "41.txt").unlink()
        (reviewed_files / "42.txt").write_text("Second WXR attachment")
        status_code, (retried,) = transfer("--attachment", "42")
        assert status_code == 0 and retried["source_id"] == "42" and retried["status"] == "uploaded"
        status_code, (reused_media, retried) = transfer()
        assert status_code == 0 and reused_media["status"] == retried["status"] == "already_imported"
        assert reused_media["media_id"] == first["media_id"]
        assert listing("wordpress-attachment-transfers", status="failed", q="test-import")["total_items"] == "0"
        assert reused_media["warnings"] == first["warnings"]
        assert listing("media", q="wxr-test-import-")["total_items"] == "2"

        # Replay a stale lookup with a different extension, as two clients can do.
        replay_boundary = "wxr-transfer-replay"
        replay_body = (
            f"--{replay_boundary}\r\nContent-Disposition: form-data; name=\"wordpress_transfer\"\r\n\r\n1\r\n"
            f"--{replay_boundary}\r\nContent-Disposition: form-data; name=\"file\"; filename=\"wxr-test-import-41.csv\"\r\n"
            f"Content-Type: text/csv\r\n\r\nsecond,copy\r\n--{replay_boundary}--\r\n"
        ).encode()
        replay_request = Request(
            f"http://127.0.0.1:{port}{ADMIN}media", data=replay_body,
            headers={"Authorization": f"Bearer {token}",
                     "Content-Type": f"multipart/form-data; boundary={replay_boundary}"},
        )
        with opener.open(replay_request, timeout=10) as reply:
            replay = json.load(reply)
            assert reply.status == 200 and replay["reused"] is True
            assert replay["media"][0]["id"] == first["media_id"]
        assert listing("media", q="wxr-test-import-41")["total_items"] == "1"
        assert len(list((root / first["storage_path"].lstrip("/")).parent.glob("wxr-test-import-41*"))) == 1

        wxr = root / "featured.xml"
        wxr.write_text("""<rss xmlns:wp="http://wordpress.org/export/1.2/"
          xmlns:excerpt="http://wordpress.org/export/1.2/excerpt/"
          xmlns:dc="http://purl.org/dc/elements/1.1/"><channel>
          <wp:wxr_version>1.2</wp:wxr_version>
          <item><wp:post_type>attachment</wp:post_type><wp:post_id>43</wp:post_id>
            <wp:attachment_url>https://old.example/43.png?a=1&amp;b=2</wp:attachment_url>
            <excerpt:encoded>A WordPress photo caption.</excerpt:encoded>
            <wp:postmeta><wp:meta_key>_wp_attachment_image_alt</wp:meta_key>
              <wp:meta_value>Blue mountains at dusk</wp:meta_value></wp:postmeta></item>
          <item><title>Imported cover page</title><wp:post_type>page</wp:post_type>
            <link>https://old.example/2020/featured-page/</link>
            <wp:status>publish</wp:status><wp:post_id>44</wp:post_id><wp:post_name>imported-cover-page</wp:post_name>
            <wp:postmeta><wp:meta_key>_thumbnail_id</wp:meta_key><wp:meta_value>43</wp:meta_value></wp:postmeta>
          </item>
          <item><title>Imported plain page</title><wp:post_type>page</wp:post_type>
            <wp:status>publish</wp:status><wp:post_id>46</wp:post_id><wp:post_name>imported-plain-page</wp:post_name>
          </item>
          <item><title>Imported discussion post</title><wp:post_type>post</wp:post_type>
            <dc:creator>admin</dc:creator><wp:comment_status>open</wp:comment_status>
            <wp:status>publish</wp:status><wp:post_id>47</wp:post_id><wp:post_name>imported-discussion-post</wp:post_name>
            <wp:comment><wp:comment_id>2</wp:comment_id><wp:comment_parent>1</wp:comment_parent>
              <wp:comment_author>Reply writer</wp:comment_author><wp:comment_content>Imported reply</wp:comment_content>
              <wp:comment_approved>1</wp:comment_approved><wp:comment_date_gmt>2020-01-02 01:02:03</wp:comment_date_gmt></wp:comment>
            <wp:comment><wp:comment_id>1</wp:comment_id><wp:comment_parent>0</wp:comment_parent>
              <wp:comment_author>Root writer</wp:comment_author><wp:comment_content>Imported root</wp:comment_content>
              <wp:comment_author_email>private@example.test</wp:comment_author_email>
              <wp:comment_approved>1</wp:comment_approved><wp:comment_date_gmt>2020-01-01 01:02:03</wp:comment_date_gmt></wp:comment>
            <wp:comment><wp:comment_id>3</wp:comment_id><wp:comment_parent>0</wp:comment_parent>
              <wp:comment_author>Pending writer</wp:comment_author><wp:comment_content>Imported pending</wp:comment_content>
              <wp:comment_approved>0</wp:comment_approved><wp:comment_date_gmt>2020-01-03 01:02:03</wp:comment_date_gmt></wp:comment>
            <wp:comment><wp:comment_id>4</wp:comment_id><wp:comment_parent>2</wp:comment_parent>
              <wp:comment_author>Nested writer</wp:comment_author><wp:comment_content>Unsupported deeper reply</wp:comment_content>
              <wp:comment_approved>1</wp:comment_approved><wp:comment_date_gmt>2020-01-04 01:02:03</wp:comment_date_gmt></wp:comment>
          </item>
        </channel></rss>""")
        command = ["python3", REPO / "vjblog/scripts/wxr-preflight.py", wxr, root]
        preflight.write_bytes(subprocess.check_output(command))
        preflight_discussion, = [item for item in json.loads(preflight.read_bytes())["items"] if item["source_id"] == "47"]
        assert preflight_discussion["comment_count"] == 4 and preflight_discussion["eligible_comment_count"] == 3
        assert preflight_discussion["skipped_comments"] == [
            {"post_source_id": "47", "comment_source_id": "4", "reason": "parent_unavailable_or_nested"},
        ]
        assert "private@example.test" not in preflight.read_text()
        command += ["--apply", "--source", "test-import", "--comments"]
        importer_path = ADMIN + "plugins/wordpress-importer"
        assert request(importer_path, token, {"enabled": False}, method="PATCH") == {"enabled": False}
        plugins = request(ADMIN + "plugins", token)
        assert plugins["contract_version"] == "1"
        assert {item["id"]: item["capability"] for item in plugins["items"]} == {
            "local": "media-storage", "oss": "media-storage", "wordpress-importer": "content-import",
        }
        importer, = [item for item in plugins["items"] if item["id"] == "wordpress-importer"]
        assert importer["capability"] == "content-import" and importer["enabled"] is False
        disabled_import = subprocess.run(command, capture_output=True, text=True, timeout=10)
        assert disabled_import.returncode != 0 and "Enable the WordPress importer" in disabled_import.stderr
        try:
            with opener.open(replay_request, timeout=10):
                raise AssertionError("Disabled importer accepted an attachment transfer")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "plugin_disabled"
        assert listing("wordpress-attachment-transfers", q="test-import")["total_items"] == "2"
        assert request(importer_path, token, {"enabled": True}, method="PATCH") == {"enabled": True}
        initial_import = json.loads(subprocess.check_output(command))
        assert initial_import["imported"] == 2
        staged = listing("wordpress-imports", kind="post", status="publish", q="test-import", page_size=1)
        assert staged["total_items"] == "1"
        assert staged["items"][0]["source_id"] == "47" and staged["items"][0]["current_status"] == "draft"
        assert initial_import["comments_imported"] == 3 and initial_import["comments_skipped"] == 1
        assert initial_import["skipped_comments"] == preflight_discussion["skipped_comments"]
        assert initial_import["pending_covers"] == [
            {"source_id": "44", "cover_source_id": "43"},
        ]
        image = bytes.fromhex(
            "89504e470d0a1a0a0000000d49484452000000010000000108060000001f15c489"
            "0000000a49444154789c63000100000500010d0a2db40000000049454e44ae426082"
        )
        (reviewed_files / "43.png").write_bytes(image)
        oss_put_log = root / "oss-puts.log"
        oss_fixture = subprocess.Popen(
            ["node", REPO / "vjblog/tests/integration/oss-fixture.mjs", str(oss_port), oss_put_log], env=environment,
        )
        worker = subprocess.Popen(["node", REPO / "vjblog/scripts/oss-media-worker.mjs"], env=environment)

        def listens(port_number):
            with socket.socket() as connection:
                return connection.connect_ex(("127.0.0.1", port_number)) == 0

        wait_for(lambda: listens(oss_port) and listens(worker_port))
        plugins = request(ADMIN + "plugins", token, {
            "oss_enabled": True, "default_media_storage": "oss", "oss_upload_prefix": "wordpress",
        }, method="PATCH")
        assert plugins["default_media_storage"] == "oss"
        boundary = "vjblog-media-form"
        form = (
            f'--{boundary}\r\nContent-Disposition: form-data; name="alt_text"\r\n\r\nA trail marker\r\n'
            f'--{boundary}\r\nContent-Disposition: form-data; name="caption"\r\n\r\n  The north trail entrance.  \r\n'
            f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="trail-marker.png"\r\n'
            'Content-Type: image/png\r\n\r\n'
        ).encode() + image + f"\r\n--{boundary}--\r\n".encode()
        upload = Request(f"http://127.0.0.1:{port}{ADMIN}media", form, {
            "Authorization": f"Bearer {token}",
            "Content-Type": f"multipart/form-data; boundary={boundary}",
        }, method="POST")
        with opener.open(upload, timeout=5) as response:
            assert response.status == 201
            uploaded, = json.load(response)["media"]
        assert uploaded["alt_text"] == "A trail marker"
        assert uploaded["caption"] == "The north trail entrance."
        assert uploaded["storage_path"].startswith("/media/oss/wordpress/")
        assert listing("media", q="north trail entrance", provider="oss")["items"][0]["id"] == uploaded["id"]
        with opener.open(f"http://127.0.0.1:{worker_port}{uploaded['storage_path']}", timeout=5) as response:
            assert response.read() == image
        # Insert a valid sRGB chunk before IDAT to distinguish the two PNGs.
        replacement = image[:33] + bytes.fromhex("000000017352474200aece1ce9") + image[33:]
        replacement_form = (
            f'--{boundary}\r\nContent-Disposition: form-data; name="alt_text"\r\n\r\nA new trail marker\r\n'
            f'--{boundary}\r\nContent-Disposition: form-data; name="replacement_file"; filename="new-marker.png"\r\n'
            'Content-Type: image/png\r\n\r\n'
        ).encode() + replacement + f"\r\n--{boundary}--\r\n".encode()
        replace = Request(f"http://127.0.0.1:{port}{ADMIN}media/{uploaded['id']}", replacement_form, {
            "Authorization": f"Bearer {token}",
            "Content-Type": f"multipart/form-data; boundary={boundary}",
        }, method="PATCH")
        with opener.open(replace, timeout=5) as response:
            replaced = json.load(response)["media"]
        assert replaced["id"] == uploaded["id"]
        assert replaced["storage_path"] == uploaded["storage_path"]
        assert replaced["caption"] == uploaded["caption"]
        assert replaced["alt_text"] == "A new trail marker"
        with opener.open(f"http://127.0.0.1:{worker_port}{uploaded['storage_path']}", timeout=5) as response:
            assert response.read() == replacement
        request(importer_path, token, {"enabled": False}, method="PATCH")
        assert request(importer_path, token) == {"enabled": False}
        status_code, (disabled_transfer,) = transfer()
        assert status_code == 1 and disabled_transfer["retryable"] is True
        assert "Enable the WordPress importer" in disabled_transfer["error"]
        assert listing("wordpress-attachment-transfers", q="43")["total_items"] == "0"
        request(importer_path, token, {"enabled": True}, method="PATCH")
        # Model a second client reaching the upload while another owns the attachment.
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO wxr_attachment_upload_claims VALUES (?, ?, unixepoch() + 120)",
                       ("wxr-test-import-43.", "another-request"))
        blocked_upload = Request(
            replay_request.full_url, data=replay_body.replace(b"wxr-test-import-41.csv", b"wxr-test-import-43.csv"),
            headers=dict(replay_request.header_items()),
        )
        try:
            with opener.open(blocked_upload, timeout=10):
                raise AssertionError("A second upload bypassed the attachment claim")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "attachment_upload_in_progress"
        status_code, (pending,) = transfer()
        assert status_code == 1 and pending["retryable"] is True
        assert pending["failure_stage"] == "upload" and "in progress" in pending["error"]
        assert listing("wordpress-attachment-transfers", q="43")["total_items"] == "0"
        assert listing("media", q="wxr-test-import-43")["total_items"] == "0"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute("SELECT owner FROM wxr_attachment_upload_claims").fetchone() == ("another-request",)
            db.execute("UPDATE wxr_attachment_upload_claims SET expires_at = unixepoch() - 1")
        status_code, (cover,) = transfer()
        assert status_code == 0 and cover["status"] == "uploaded"
        assert cover["storage_provider"] == "oss"
        assert cover["storage_path"].startswith("/media/oss/wordpress/")
        oss_replay = Request(
            replay_request.full_url, data=replay_body.replace(b"wxr-test-import-41.csv", b"wxr-test-import-43.csv"),
            headers=dict(replay_request.header_items()),
        )
        with opener.open(oss_replay, timeout=10) as reply:
            replay = json.load(reply)
            assert reply.status == 200 and replay["reused"] is True
            assert replay["media"][0]["id"] == cover["media_id"]
            assert replay["media"][0]["storage_provider"] == "oss"
        assert listing("media", q="wxr-test-import-43")["total_items"] == "1"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute("SELECT COUNT(*) FROM media_upload_reservations").fetchone() == (0,)
            assert db.execute("SELECT COUNT(*) FROM wxr_attachment_upload_claims").fetchone() == (0,)
        transfer_history = f"{ADMIN}wordpress-attachment-transfers"
        successful_cover, = listing("wordpress-attachment-transfers", q="43")["items"]
        assert successful_cover["status"] == "uploaded"
        request(transfer_history, token, [
            {"source": "test-import", "source_id": "43", "status": "failed", "failure_stage": "upload"},
        ])
        assert listing("wordpress-attachment-transfers", q="43")["items"] == [successful_cover]
        cover_puts = [key for key in oss_put_log.read_text().splitlines() if "/wxr-test-import-43-" in key]
        assert len(cover_puts) == 1, cover_puts
        original_cover = listing("media", q="wxr-test-import-43")["items"][0]
        assert original_cover["caption"] == "A WordPress photo caption."
        updated_cover = request(f"{ADMIN}media/{cover['media_id']}", token, {
            "caption": "A view from the ridge.",
        }, method="PATCH")["media"]
        assert updated_cover["caption"] == "A view from the ridge."
        assert updated_cover["alt_text"] == "Blue mountains at dusk"
        assert updated_cover["storage_path"] == cover["storage_path"]
        assert listing("media", q="wxr-test-import-43")["items"][0]["caption"] == updated_cover["caption"]
        caption_matches = listing("media", q="FROM THE RIDGE", provider="oss", page_size=1)
        assert caption_matches["total_items"] == "1" and caption_matches["items"][0]["id"] == cover["media_id"]
        assert listing("media", q="FROM THE RIDGE", provider="local")["total_items"] == "0"
        with opener.open(f"http://127.0.0.1:{worker_port}{cover['storage_path']}", timeout=5) as response:
            assert response.read() == image
        transfer_report = root / "transfer.json"
        transfer_report.write_text(json.dumps({
            "format": "vjblog-wxr-media-transfer", "version": 1, "attachments": [cover],
        }))
        markdown = reviewed_files / "44.md"
        old_url = "https://old.example/43.png?a=1&amp;b=2"
        body = (f'\uFEFF![Cover](<{old_url}> "Caption")\n\n'
                f'[cover]: {old_url}\n\n'
                f'`![Example]({old_url})`\n')
        markdown.write_text(body)
        rewritten = subprocess.check_output([
            "node", REPO / "vjblog/client/scripts/wxr-rewrite-markdown.mjs", transfer_report, markdown,
        ], text=True)
        assert rewritten == body.replace(old_url, cover["storage_path"], 2)
        (reviewed_files / "45.md").write_text("No attachment links")
        output = root / "rewritten"
        failed_report = root / "failed-transfer.json"
        failed_report.write_text(json.dumps({
            "format": "vjblog-wxr-media-transfer", "version": 1,
            "attachments": [{**cover, "status": "failed"}],
        }))
        rewrite_script = REPO / "vjblog/client/scripts/wxr-rewrite-markdown.mjs"
        failed = subprocess.run(
            ["node", rewrite_script, failed_report, reviewed_files, output],
            capture_output=True, text=True, timeout=10,
        )
        assert failed.returncode == 1 and "44.md" in failed.stderr and not output.exists()
        subprocess.run(["node", rewrite_script, transfer_report, reviewed_files, output], check=True, timeout=10)
        assert (output / "44.md").read_text() == rewritten
        assert (output / "45.md").read_text() == "No attachment links"
        command += ["--markdown", output]
        assert json.loads(subprocess.check_output(command))["imported"] == 1
        assert json.loads(subprocess.check_output(command))["already_imported"] == 3
        imported_discussion, = listing("posts", q="imported discussion post")["items"]
        assert imported_discussion["status"] == "draft" and imported_discussion["accepting_comments"] == "1"
        assert status("/api/posts/imported-discussion-post/comments") == 404
        request(f"{ADMIN}posts/{imported_discussion['id']}/quick-edit", token, {
            "mode": "status", "status": "published", "expected_updated_at": imported_discussion["updated_at"],
        }, method="PATCH")
        migrated_thread, = request("/api/posts/imported-discussion-post/comments")["items"]
        assert migrated_thread["body"] == "Imported root"
        assert [reply["body"] for reply in migrated_thread["replies"]] == ["Imported reply"]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute(
                "SELECT COUNT(*), MAX(author_email) FROM comments WHERE post_id = ?",
                (imported_discussion["id"],),
            ).fetchone() == (3, "")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute(
                "SELECT cover_media_id, status FROM pages WHERE slug = 'imported-plain-page'"
            ).fetchone() == (0, "draft")
            page_id, cover_id, page_status, body_source = db.execute(
                "SELECT id, cover_media_id, status, body_source FROM pages WHERE slug = 'imported-cover-page'"
            ).fetchone()
            assert (cover_id, page_status, body_source) == (int(cover["media_id"]), "draft", rewritten)

        legacy_url = "/api/legacy-redirect?path=%2F2020%2Ffeatured-page"
        assert status(legacy_url) == 404
        page_endpoint = f"{ADMIN}pages/{page_id}"
        page = request(page_endpoint, token)["page"]
        request(page_endpoint, token, {**page, "status": "published", "expected_updated_at": page["updated_at"]},
                method="PATCH")
        activity = listing("activity", kind="page", status="published", q="Imported cover", page=9, page_size=1)
        assert activity["page"] == "1" and activity["total_items"] == "1"
        event, = activity["items"]
        assert event == {
            "kind": "page", "revision_id": event["revision_id"], "content_id": str(page_id),
            "title": "Imported cover page", "status": "published", "previous_status": "draft",
            "actor": "admin", "created_at": event["created_at"],
        }
        assert event["revision_id"] and event["created_at"]
        recorded_day = event["created_at"][:10]
        assert listing("activity", kind="page", q="Imported cover", recorded_from=recorded_day,
                       recorded_through=recorded_day)["items"] == [event]
        assert listing("activity", kind="page", q="Imported cover", recorded_through="2000-01-01")["total_items"] == "0"
        try:
            listing("activity", recorded_from="2026-02-30")
        except HTTPError as error:
            assert error.code == 400 and json.load(error)["error"] == "invalid_date_range"
        else:
            raise AssertionError("Activity accepted an invalid calendar date")
        published_page = request(page_endpoint, token)["page"]
        request(page_endpoint, token, {**published_page, "title": "Imported cover page revised",
                                      "expected_updated_at": published_page["updated_at"]}, method="PATCH")
        assert listing("activity", kind="page", status="published", q="Imported cover")["total_items"] == "1"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute(
                "INSERT INTO posts(title, slug, status, published_at) VALUES "
                "('Due worker fixture', 'due-worker-fixture', 'scheduled', '2001-01-01 00:00:00')"
            )
        worker_command = [runtime, "run", REPO / "vjblog/worker.vj"]
        for _ in range(2):
            subprocess.run(worker_command, env={**environment, "VJBLOG_WORKER_INTERVAL_MS": "0"},
                           check=True, timeout=15)
        worker_events = listing("activity", kind="post", status="published", q="Scheduled publisher")
        published, = worker_events["items"]
        assert published["title"] == "Due worker fixture"
        assert published["previous_status"] == "scheduled" and published["actor"] == "Scheduled publisher"
        assert request("/api/posts/due-worker-fixture")["post"]["title"] == "Due worker fixture"
        successful_runs = listing("publication-runs", status="ok", page_size=1)
        assert successful_runs["total_items"] == "1"
        assert successful_runs["items"][0]["published_count"] == "1"
        assert listing("publication-runs", status="error")["total_items"] == "0"
        for collection in ("activity", "publication-runs"):
            try:
                request(ADMIN + collection)
            except HTTPError as error:
                assert error.code == 401
            else:
                raise AssertionError(f"{collection} was exposed without authentication")

        content_export = ["node", REPO / "vjblog/scripts/content-export.mjs"]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO posts(title,slug,is_private) VALUES('Private export post','private-export-post',1)")
            db.execute("INSERT INTO pages(title,slug,is_private) VALUES('Private export page','private-export-page',1)")
        manifest = root / "export.json"
        manifest.write_bytes(subprocess.check_output([*content_export, "export", root], timeout=10))
        exported = json.loads(manifest.read_bytes())
        summary = json.loads(subprocess.check_output([*content_export, "validate", manifest], timeout=10))
        assert summary["version"] == exported["version"] == 2
        assert next(item for item in exported["posts"] if item["slug"] == "private-export-post")["is_private"] == 1
        assert next(item for item in exported["pages"] if item["slug"] == "private-export-page")["is_private"] == 1
        assert summary["counts"] == {
            name: len(items) for name, items in exported.items() if isinstance(items, list)
        }
        assert {"id": "17", "name": "Existing template", "body_source": "# Existing template"} in exported["templates"]
        legacy_manifest = root / "export-without-templates.json"
        legacy_content = {key: value for key, value in exported.items() if key != "templates"}
        for collection in ("posts", "pages"):
            legacy_content[collection] = [
                {key: value for key, value in entry.items() if key != "is_private"}
                for entry in exported[collection]
            ]
        legacy_manifest.write_text(json.dumps(legacy_content))
        invalid = subprocess.run([*content_export, "validate", legacy_manifest], capture_output=True, text=True, timeout=10)
        assert invalid.returncode != 0 and "Invalid visibility" in invalid.stderr
        legacy_content["version"] = 1
        legacy_manifest.write_text(json.dumps(legacy_content))
        legacy_summary = json.loads(subprocess.check_output([*content_export, "validate", legacy_manifest], timeout=10))
        assert legacy_summary["version"] == 1
        assert "templates" not in legacy_summary["counts"]
        exported_discussion, = [post for post in exported["posts"] if post["slug"] == "imported-discussion-post"]
        assert exported_discussion["accepting_comments"] == "1"
        exported_page, = [page for page in exported["pages"] if page["slug"] == "imported-cover-page"]
        assert exported_page["body_source"] == rewritten
        assert exported_page["cover_media_id"] == cover["media_id"]
        exported_cover, = [media for media in exported["media"] if media["id"] == cover["media_id"]]
        assert exported_cover["provider"] == "oss"
        assert exported_cover["caption"] == "A view from the ridge."
        assert exported_cover["storage_path"] == cover["storage_path"]
        assert exported_cover["object_key"] == cover["storage_path"].removeprefix("/media/oss/")

        backup_parent = root / "backups"
        restored_root = root / "restored"
        backup_script = REPO / "scripts/product/vjblog/vjblog_backup.sh"
        restore_script = REPO / "scripts/product/vjblog/vjblog_restore.sh"
        subprocess.run(["bash", backup_script, root, backup_parent], check=True, timeout=15)
        backup, = backup_parent.iterdir()
        subprocess.run(["bash", restore_script, backup, restored_root], check=True, timeout=15)
        restored = json.loads(subprocess.check_output([*content_export, "export", restored_root], timeout=10))
        assert restored == exported
        audit = subprocess.run([*content_export, "verify-oss", manifest], env=environment, capture_output=True, text=True, timeout=15)
        assert audit.returncode == 1, audit.stderr
        audited = json.loads(audit.stdout)
        assert audited["verified"] == 2
        assert [failure["reason"] for failure in audited["failures"]] == ["missing"]
        wrong_size = root / "export-wrong-media-size.json"
        exported_cover["size_bytes"] = "1"
        wrong_size.write_text(json.dumps(exported))
        audit = subprocess.run([*content_export, "verify-oss", wrong_size], env=environment, capture_output=True, text=True, timeout=15)
        assert audit.returncode == 1 and {failure["reason"] for failure in json.loads(audit.stdout)["failures"]} == {"missing", "size_mismatch"}
        assert (restored_root / first["storage_path"].lstrip("/")).read_bytes() == b"First WXR attachment"
        with socket.socket() as api_listener, socket.socket() as worker_listener, socket.socket() as ingress_listener:
            for listener in (api_listener, worker_listener, ingress_listener):
                listener.bind(("127.0.0.1", 0))
            restored_port, restored_worker_port, ingress_port = (
                listener.getsockname()[1] for listener in (api_listener, worker_listener, ingress_listener)
            )
        restored_environment = {
            **environment, "VJBLOG_ROOT": str(restored_root), "VJBLOG_PORT": str(restored_port),
            "VJBLOG_OSS_PORT": str(restored_worker_port),
        }
        restored_api = subprocess.Popen([runtime, "run", api], env=restored_environment)
        restored_worker = subprocess.Popen(
            ["node", REPO / "vjblog/scripts/oss-media-worker.mjs"], env=restored_environment,
        )
        client_dist = root / "client-dist"
        client_dist.mkdir()
        (client_dist / "index.html").write_text("<html><head><title>VJ Blog</title></head><body></body></html>")
        public_origin = f"http://127.0.0.1:{ingress_port}"
        ingress = subprocess.Popen(["node", REPO / "vjblog/client/scripts/serve-same-origin.mjs"], env={
            **restored_environment,
            "VJBLOG_CLIENT_DIST": str(client_dist),
            "VJBLOG_CLIENT_PORT": str(ingress_port),
            "VJBLOG_API_URL": f"http://127.0.0.1:{restored_port}",
            "VJBLOG_OSS_WORKER_URL": f"http://127.0.0.1:{restored_worker_port}",
            "VJBLOG_PUBLIC_ORIGIN": public_origin,
        })
        wait_for(lambda: all(listens(port) for port in (restored_port, restored_worker_port, ingress_port)))

        def restored_public(path):
            with opener.open(f"http://127.0.0.1:{restored_port}{path}", timeout=5) as response:
                return json.load(response)

        assert restored_public(legacy_url) == {"kind": "page", "slug": "imported-cover-page"}
        public_page = restored_public("/api/pages/imported-cover-page")["page"]
        assert public_page["cover_storage_path"] == cover["storage_path"]
        assert public_page["cover_alt_text"] == "Blue mountains at dusk"
        assert public_page["cover_caption"] == "A view from the ridge."
        assert f'src="{cover["storage_path"]}"' in public_page["body_html"]
        old_public_url = public_origin + "/2020/featured-page/"
        connection = HTTPConnection("127.0.0.1", ingress_port, timeout=5)
        try:
            for method in ("GET", "HEAD"):
                connection.request(method, "/2020/featured-page/")
                with connection.getresponse() as response:
                    assert response.status == 301
                    assert response.getheader("Location") == "/pages/imported-cover-page"
                    response.read()
        finally:
            connection.close()
        with opener.open(old_public_url, timeout=5) as response:
            assert response.url == public_origin + "/pages/imported-cover-page"
            html = response.read().decode()
            assert "<title>Imported cover page revised</title>" in html
            assert f'content="{public_origin}{cover["storage_path"]}"' in html
        with opener.open(public_origin + exported_cover["storage_path"], timeout=5) as response:
            assert response.read() == image

    finally:
        children = [
            process for process in (server, ingress, restored_api, restored_worker, worker, oss_fixture)
            if process is not None
        ]
        for process in children:
            process.terminate()
        for process in children:
            try:
                process.wait(timeout=8)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


if __name__ == "__main__":
    artifact_root = Path(subprocess.check_output(
        ["bash", str(REPO / "scripts/lib/artifacts/resolve_root.sh")], text=True
    ).strip())
    api_artifact = Path(os.environ.get("VJBLOG_API_BINARY", REPO / "vjblog/.vjbuild/api")).resolve()
    migration_artifact = Path(os.environ.get("VJBLOG_MIGRATE_BINARY", api_artifact.parent / "migrate")).resolve()
    with TemporaryDirectory(prefix="vjblog-admin-lists-") as directory:
        run_fixture(artifact_root / "bin/vj", api_artifact, migration_artifact, Path(directory))
    print("Verified admin pagination, filtered totals, stable ordering, limits, and legacy response shapes.")
