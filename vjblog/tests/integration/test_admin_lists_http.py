"""Verify admin collection defaults, filters, and pagination."""

from http.client import HTTPConnection
import json
import os
from pathlib import Path
import socket
import sqlite3
import ssl
import subprocess
from tempfile import TemporaryDirectory
from urllib.error import HTTPError
from urllib.parse import urlencode
from urllib.request import HTTPSHandler, ProxyHandler, Request, build_opener

from oss_http_fixture import fixture_certificate
from test_media_plugin_control_http import wait_for

REPO = Path(__file__).resolve().parents[3]
ADMIN = "/api/v1/admin/"


def seed(database):
    with sqlite3.connect(database) as db:
        db.execute("INSERT OR IGNORE INTO media_plugin_settings (id,local_enabled,oss_enabled,default_provider) VALUES (1,1,0,'local')")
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
                f"INSERT INTO {singular}_revisions({singular}_id,title,body_source,slug,status) VALUES(?,?,?,?,'draft')",
                [(parent, f"Revision {index}", f"Body {index}", f"list-fixture-{singular}-0") for index in range(35)],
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
    with socket.socket() as api_listener, socket.socket() as oss_listener:
        for listener in (api_listener, oss_listener):
            listener.bind(("127.0.0.1", 0))
        port, oss_port = (listener.getsockname()[1] for listener in (api_listener, oss_listener))
    bucket_host = "fixture-vjblog.oss-cn-hangzhou.aliyuncs.com"
    cert, key = fixture_certificate(root, extra_dns_name=bucket_host)
    environment = {
        **os.environ,
        "VJ_ENV": "development",
        "VJBLOG_MAX_UPLOAD_MB": "128",
        "VJ_ENV_FILE": os.devnull,
        "VJBLOG_ROOT": str(root),
        "VJBLOG_HOST": "127.0.0.1",
        "VJBLOG_PORT": str(port),
        "VJBLOG_PUBLIC_ORIGIN": "https://cms.example.test",
        "VJBLOG_RATE_LIMIT_ENABLED": "0",
        "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "0",
        "VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS": "0",
        "VJBLOG_ADMIN_USERNAME": "admin",
        "VJBLOG_ADMIN_PASSWORD": "admin",
        "VJBLOG_ADMIN_PASSWORD_HASH": "",
        "VJBLOG_OSS_ENDPOINT": f"https://127.0.0.1:{oss_port}",
        "VJBLOG_OSS_REGION": "oss-cn-hangzhou",
        "VJBLOG_OSS_BUCKET": "fixture-vjblog",
        "VJBLOG_OSS_PREFIX": "vjblog",
        "SSL_CERT_FILE": str(cert),
        "NODE_EXTRA_CA_CERTS": str(cert),
        "VJBLOG_OSS_IMAGE_STYLES_FILE": str(REPO / "vjblog/config/oss-image-styles.json"),
        "VJBLOG_OSS_ACCESS_KEY_ID": "fixture-key",
        "VJBLOG_OSS_ACCESS_KEY_SECRET": "fixture-secret",
        "VJBLOG_OSS_PUBLIC_ORIGIN": "",
        "VJBLOG_OSS_ROLE_ARN": "",
        "VJBLOG_OSS_STS_TOKEN": "",
    }
    opener = build_opener(ProxyHandler({}), HTTPSHandler(context=ssl.create_default_context(cafile=str(cert))))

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
    oss_fixture = restored_api = None
    try:
        wait_for(health_ready)
        token = request("/api/auth/login", data={"username": "admin", "password": "admin"})["access_token"]
        assert request(ADMIN + "preferences/posts", token) == {"page_size": "100"}
        columns_endpoint = ADMIN + "preferences/posts/columns"
        assert request(columns_endpoint, token) == {"hidden_columns": ""}
        hidden = {"hidden_columns": "Status,Updated"}
        assert request(columns_endpoint, token, hidden, method="PATCH") == hidden
        view_endpoint = ADMIN + "preferences/media/view"
        assert request(view_endpoint, token) == {"media_view": "grid"}
        assert request(view_endpoint, token, {"media_view": "list"}, method="PATCH") == {"media_view": "list"}
        media_preferences = ADMIN + "preferences/media"
        assert request(media_preferences, token, {"page_size": "50"}, method="PATCH") == {"page_size": "50"}
        assert request(view_endpoint, token) == {"media_view": "list"}
        assert request(media_preferences + "/columns", token) == {"hidden_columns": ""}
        assert request(columns_endpoint, token) == hidden
        assert request(ADMIN + "preferences/pages/columns", token) == {"hidden_columns": ""}
        assert request(ADMIN + "preferences/posts", token) == {"page_size": "100"}
        for invalid in ("Status,Status", "Title"):
            try:
                request(columns_endpoint, token, {"hidden_columns": invalid}, method="PATCH")
            except HTTPError as error:
                assert error.code == 400
            else:
                raise AssertionError(f"Accepted invalid column preference: {invalid}")
        assert request(columns_endpoint, token) == hidden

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
            defaults = listing(collection)
            assert defaults["page"] == "1" and defaults["page_size"] == "20", collection
            assert len(defaults["items"]) <= 20
            assert set(defaults) == {"items", "page", "page_size", "total_items", "total_pages"}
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
        default_pages = listing("pages")
        assert default_pages["page"] == "1" and default_pages["page_size"] == "20"
        assert default_pages["items"] and len(default_pages["items"]) <= 20
        assert all("body_source" not in item and "body_html" not in item for item in default_pages["items"])
        assert request(f"{ADMIN}pages/{pages['items'][0]['id']}", token)["page"]["body_source"] == "body"

        for collection in ("categories", "tags"):
            assert listing(collection) == listing(collection, page=1, page_size=20)
            terms = listing(collection, q="fixture term", page=1, page_size=2, sort="name_desc")
            assert [item["slug"] for item in terms["items"]] == ["list-fixture-term-4", "list-fixture-term-3"]
            assert terms["total_items"] == "5"
            selected = listing(collection, ids=terms["items"][1]["id"], page_size=100)
            assert selected["items"] == [terms["items"][1]]
            assert status(ADMIN + collection + "?ids=0") == 400

        for collection, singular in (("posts", "post"), ("pages", "page")):
            content = listing(collection, q=f"list-fixture-{singular}-0")["items"][0]
            endpoint = f"{ADMIN}{collection}/{content['id']}/revisions"
            first_revisions = request(endpoint, token)
            assert first_revisions == request(endpoint + "?page=1&page_size=20", token)
            assert first_revisions["total_items"] == "35" and len(first_revisions["items"]) == 20
            assert first_revisions["items"][0]["title"] == "Revision 34"
            assert all("body_source" not in revision for revision in first_revisions["items"])
            older = request(endpoint + "?page=2&page_size=20", token)
            assert older["total_items"] == "35" and len(older["items"]) == 15
            oldest = older["items"][-1]
            assert oldest["title"] == "Revision 0" and "body_source" not in oldest
            detail = request(f"{endpoint}/{oldest['id']}", token)["item"]
            assert detail == {**oldest, "body_source": "Body 0"}
            assert status(f"{ADMIN}{collection}/999999/revisions?page=1") == 404
            assert status(f"{ADMIN}{collection}/999999/revisions/{oldest['id']}") == 404

        default_media = listing("media")
        assert default_media == listing("media", page=1, page_size=20)
        assert len(default_media["items"]) == 20 and int(default_media["total_items"]) >= 106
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
            db.execute(
                "UPDATE posts SET body_html=? WHERE slug='list-fixture-post-1'",
                ('<p><img src="https://cms.example.test/media/uploads/1.png?size=1">'
                 '<img src="https://elsewhere.example.test/media/uploads/2.png"></p>',),
            )
        references = listing("media", q="List fixture media", sort="name", page_size=3, references=1)
        assert [item["reference_status"] for item in references["items"]] == [
            "referenced", "referenced", "no_current_reference",
        ]
        used = listing("media", q="List fixture media", provider="local", reference="referenced", sort="name", page=2, page_size=1)
        assert used["total_items"] == "2" and used["page"] == "2" and used["total_pages"] == "2"
        assert used["items"][0]["storage_path"] == "/media/uploads/1.png"
        assert used["items"][0]["reference_status"] == "referenced"
        unused = listing("media", q="List fixture media", provider="local", reference="no_current_reference", sort="name")
        assert unused["total_items"] == "103"
        assert unused["items"][0]["storage_path"] == "/media/uploads/2.png"
        assert listing("media", provider="oss", reference="referenced")["total_items"] == "0"
        assert status(ADMIN + "media?reference=unknown") == 400
        with sqlite3.connect(root / "data/vjblog.db") as db:
            owner_id, = db.execute("SELECT id FROM users WHERE username='admin'").fetchone()
            draft_id, template_id, cover_id = [
                db.execute("SELECT id FROM media WHERE storage_path = ?", (f"/media/uploads/{index}.png",)).fetchone()[0]
                for index in (2, 3, 4)
            ]
            db.execute("INSERT INTO working_copies(user_id,document_kind,document_key,content,version) VALUES (?,'posts','new',?,'fixture')",
                       (owner_id, json.dumps({"body_source": "[asset]: https://cms.example.test/media/uploads/2.png", "cover_media_id": str(cover_id)})))
            db.execute("INSERT INTO markdown_templates(name,body_source) VALUES ('Fixture reference template','![Asset](</media/uploads/3.png>)')")
        for target_id, kind in ((draft_id, "working_copy"), (template_id, "template"), (cover_id, "working_copy")):
            related, = request(f"{ADMIN}media/{target_id}/references", token)["items"]
            assert related["kind"] == kind
        assert listing("media", q="List fixture media", reference="referenced")["total_items"] == "5"
        guarded = request(ADMIN + "media/bulk", token, {"operation": "delete", "ids": [draft_id, template_id, cover_id]})
        assert all(item["status"] == "referenced" for item in guarded["results"])
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM working_copies WHERE user_id=? AND document_kind='posts' AND document_key='new'", (owner_id,))
            db.execute("DELETE FROM markdown_templates WHERE name='Fixture reference template'")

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
        revision = settings["settings_revision"]
        updated = request(ADMIN + "settings", token, {
            **settings, "public_article_page_size": "2", "expected_settings_revision": revision,
        }, method="PATCH")
        assert int(updated["settings"]["settings_revision"]) == int(revision) + 1
        try:
            request(ADMIN + "settings", token, {
                **settings, "site_title": "Stale overwrite", "expected_settings_revision": revision,
            }, method="PATCH")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "settings_conflict"
        else:
            raise AssertionError("Accepted a stale settings publication")
        assert request(ADMIN + "settings", token)["settings"] == updated["settings"]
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
        with sqlite3.connect(root / "data/vjblog.db") as db:
            child_id = db.execute("INSERT INTO pages(title,slug,status) VALUES('Fixture submenu', 'fixture-submenu', 'published')").lastrowid
        child_endpoint = f"{ADMIN}pages/{child_id}"
        child = request(child_endpoint, token)["page"]
        assert request(child_endpoint + "/navigation", token, {
            "show_in_nav": "1", "nav_order": "3", "nav_label": "", "nav_parent_slug": "navigation-fixture",
            "expected_updated_at": child["updated_at"],
        }, method="PATCH") == {"id": str(child_id)}
        assert listing("pages", navigation="visible", q="fixture-submenu")["total_items"] == "1"
        assert any(item["slug"] == "fixture-submenu" for item in request("/api/navigation")["items"])
        assert request(f"{ADMIN}pages/{nav_page_id}/navigation", token, {
            "show_in_nav": "0", "nav_order": "1", "nav_label": "", "expected_updated_at": managed[0]["updated_at"],
        }, method="PATCH") == {"id": str(nav_page_id)}
        assert not any(item["slug"] == "navigation-fixture" for item in request("/api/navigation")["items"])
        assert not any(item["slug"] == "fixture-submenu" for item in request("/api/navigation")["items"])
        assert listing("pages", navigation="visible", q="fixture-submenu")["total_items"] == "0"
        hidden_child, = listing("pages", q="fixture-submenu")["items"]
        assert hidden_child["show_in_nav"] == "1" and hidden_child["nav_parent_slug"] == "navigation-fixture"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM pages WHERE id=?", (child_id,))

        selected_home = request(ADMIN + "settings", token, {**site_only, "home_page_id": page_id, "public_theme": "classic"}, method="PATCH")["settings"]
        assert selected_home["home_page_id"] == page_id and selected_home["author_bio"] == "Saved bio"
        metadata = request("/api/metadata")
        assert metadata["home_page_slug"] == "list-fixture-page-0" and metadata["public_theme"] == "classic"
        home_endpoint = f"{ADMIN}pages/{page_id}"
        home = request(home_endpoint, token)["page"]
        request(home_endpoint, token, {**home, "is_private": "1", "expected_updated_at": home["updated_at"]}, method="PATCH")
        assert request("/api/metadata")["home_page_slug"] == ""
        assert request(ADMIN + "settings", token)["settings"]["home_page_id"] == "0"
        try:
            request(ADMIN + "settings", token, {**site_only, "home_page_id": page_id}, method="PATCH")
        except HTTPError as error:
            assert error.code == 400
        else:
            raise AssertionError("Accepted a private homepage")
        home = request(home_endpoint, token)["page"]
        request(home_endpoint, token, {**home, "is_private": "0", "expected_updated_at": home["updated_at"]}, method="PATCH")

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
        reply_id = root_comment["replies"][0]["id"]
        assert request(comments + f"?page=1&focus={reply_id}") == last
        assert request(comments + f"?page=1&focus={oldest}") == last
        assert request(comments + f"?page=1&focus={pending}") == first
        comment_settings = request(ADMIN + "settings", token)["settings"]
        assert comment_settings["public_comment_page_size"] == "20"
        assert comment_settings["default_accepting_comments"] == "1"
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
        for candidate, expected_status in (
            (submission, 409),
            ({**submission, "body": "Honeypot fixture", "website": "filled"}, 422),
        ):
            try:
                request(comments, data=candidate)
            except HTTPError as error:
                assert error.code == expected_status
            else:
                raise AssertionError("Accepted duplicate or honeypot comment submission")
        assert request(comments + "?page=2")["items"][0]["replies"] == root_comment["replies"]
        try:
            request(comments, data={**submission, "parent_id": str(pending)})
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Accepted a reply to a pending thread")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute("SELECT status, author_email, author_ip FROM comments WHERE body='Awaiting moderation'").fetchone() == ("pending", "", "127.0.0.1")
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
        assert request(columns_endpoint, editor_token) == {"hidden_columns": ""}
        assert request(view_endpoint, editor_token) == {"media_view": "grid"}
        assert request(columns_endpoint, token) == hidden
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
        submitted_before = int(request(ADMIN + "overview", editor_access)["submitted_reviews"])
        assert request(draft_route + "/review", author_token, review_payload, "PATCH") == {"ok": True}
        assert int(request(ADMIN + "overview", editor_access)["submitted_reviews"]) == submitted_before + 1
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
        assert int(request(ADMIN + "overview", editor_access)["submitted_reviews"]) == submitted_before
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
        # Portability runs against a fresh API process and the existing CMS data.
        server.terminate()
        server.wait(timeout=8)
        server = subprocess.Popen([runtime, "run", api], env=environment)
        wait_for(health_ready)
        token = request("/api/auth/login", data={"username": "admin", "password": "admin"})["access_token"]
        editor_access = request("/api/auth/login", data={
            "username": account["username"], "password": "fixture-only-password",
        })["access_token"]
        author_token = request("/api/auth/login", data={
            "username": author_account["username"], "password": "fixture-only-password",
        })["access_token"]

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

        def run_transfer(*options):
            return subprocess.run([
                "node", REPO / "vjblog/scripts/wxr-transfer-media.mjs",
                preflight, reviewed_files, "test-import", f"http://127.0.0.1:{port}", *options,
            ], env={**environment, "VJBLOG_ACCESS_TOKEN": token}, capture_output=True, text=True, timeout=20)

        def transfer(*options):
            result = run_transfer(*options)
            return result.returncode, json.loads(result.stdout)["attachments"]

        status_code, (first, missing) = transfer()
        assert status_code == 1 and first["status"] == "uploaded" and missing["status"] == "failed"
        failed_transfers = listing("wordpress-attachment-transfers", status="failed", q="test-import")
        assert failed_transfers["total_items"] == "1"
        assert request(ADMIN + "overview", token)["failed_attachment_transfers"] == "1"
        assert failed_transfers["items"][0]["source_id"] == "42"
        assert failed_transfers["items"][0]["failure_stage"] == "local_file"
        assert listing("wordpress-attachment-transfers", q="test-import", failure_stage="local_file",
                       page=99, page_size=1)["items"] == failed_transfers["items"]
        assert listing("wordpress-attachment-transfers", q="test-import",
                       failure_stage="upload")["total_items"] == "0"
        assert first["storage_provider"] == "local"
        assert first["warnings"] == ["caption_too_long"]
        assert listing("media", q="wxr-test-import-41")["items"][0]["caption"] == ""
        assert (root / first["storage_path"].lstrip("/")).read_bytes() == b"First WXR attachment"
        first_media_id = int(first["media_id"])
        with sqlite3.connect(root / "data/vjblog.db") as connection:
            connection.execute(
                "CREATE TRIGGER reject_fixture_media_delete BEFORE DELETE ON media "
                f"WHEN OLD.id = {first_media_id} BEGIN SELECT RAISE(ABORT, 'fixture write failure'); END"
            )
        try:
            request(f"{ADMIN}media/{first_media_id}", token, method="DELETE")
            raise AssertionError("Media deletion succeeded despite a database write failure")
        except HTTPError as error:
            assert error.code == 500
        finally:
            with sqlite3.connect(root / "data/vjblog.db") as connection:
                connection.execute("DROP TRIGGER reject_fixture_media_delete")
        preserved_media, = listing("media", q="wxr-test-import-41")["items"]
        assert preserved_media["id"] == str(first_media_id)
        assert (root / first["storage_path"].lstrip("/")).read_bytes() == b"First WXR attachment"
        (reviewed_files / "41.txt").unlink()
        (reviewed_files / "42.txt").write_text("Second WXR attachment")
        status_code, (retried,) = transfer("--attachment", "42")
        assert status_code == 0 and retried["source_id"] == "42" and retried["status"] == "uploaded"
        status_code, (reused_media, retried) = transfer()
        assert status_code == 0 and reused_media["status"] == retried["status"] == "already_imported"
        assert reused_media["media_id"] == first["media_id"]
        assert listing("wordpress-attachment-transfers", status="failed", q="test-import")["total_items"] == "0"
        assert request(ADMIN + "overview", token)["failed_attachment_transfers"] == "0"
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
          <wp:category><wp:term_id>83</wp:term_id><wp:category_nicename>wxr-region-east</wp:category_nicename></wp:category>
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
            <wp:post_parent>44</wp:post_parent>
          </item>
          <item><title>Cover navigation label</title><wp:post_type>nav_menu_item</wp:post_type>
            <wp:post_id>48</wp:post_id><wp:menu_order>3</wp:menu_order>
            <category domain="nav_menu" nicename="main">Main</category>
            <wp:postmeta><wp:meta_key>_menu_item_type</wp:meta_key><wp:meta_value>post_type</wp:meta_value></wp:postmeta>
            <wp:postmeta><wp:meta_key>_menu_item_object</wp:meta_key><wp:meta_value>page</wp:meta_value></wp:postmeta>
            <wp:postmeta><wp:meta_key>_menu_item_object_id</wp:meta_key><wp:meta_value>44</wp:meta_value></wp:postmeta>
            <wp:postmeta><wp:meta_key>_menu_item_menu_item_parent</wp:meta_key><wp:meta_value>12</wp:meta_value></wp:postmeta>
          </item>
          <item><title>East category</title><wp:post_type>nav_menu_item</wp:post_type>
            <wp:post_id>49</wp:post_id><wp:menu_order>4</wp:menu_order>
            <category domain="nav_menu" nicename="main">Main</category>
            <wp:postmeta><wp:meta_key>_menu_item_type</wp:meta_key><wp:meta_value>taxonomy</wp:meta_value></wp:postmeta>
            <wp:postmeta><wp:meta_key>_menu_item_object</wp:meta_key><wp:meta_value>category</wp:meta_value></wp:postmeta>
            <wp:postmeta><wp:meta_key>_menu_item_object_id</wp:meta_key><wp:meta_value>83</wp:meta_value></wp:postmeta>
          </item>
          <item><title>Discussion navigation</title><wp:post_type>nav_menu_item</wp:post_type>
            <wp:post_id>50</wp:post_id><wp:menu_order>5</wp:menu_order>
            <wp:postmeta><wp:meta_key>_menu_item_type</wp:meta_key><wp:meta_value>post_type</wp:meta_value></wp:postmeta>
            <wp:postmeta><wp:meta_key>_menu_item_object</wp:meta_key><wp:meta_value>post</wp:meta_value></wp:postmeta>
            <wp:postmeta><wp:meta_key>_menu_item_object_id</wp:meta_key><wp:meta_value>47</wp:meta_value></wp:postmeta>
          </item>
          <item><title>Imported discussion post</title><wp:post_type>post</wp:post_type>
            <dc:creator>admin</dc:creator><wp:comment_status>open</wp:comment_status>
            <wp:status>publish</wp:status><wp:post_id>47</wp:post_id><wp:post_name>imported-discussion-post</wp:post_name>
            <category domain="category" nicename="wxr-region-east">Region</category>
            <category domain="category" nicename="wxr-region-west">Region</category>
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
        source_pages = {item["source_id"]: item for item in json.loads(preflight.read_bytes())["items"]}
        assert source_pages["46"]["parent_source_id"] == "44"
        assert source_pages["46"]["parent_slug"] == "imported-cover-page"
        assert source_pages["46"]["navigation_review"] == "source_parent_requires_review"
        menu_entry, menu_category, menu_post = json.loads(preflight.read_bytes())["menu_review"]
        assert menu_post["target_kind"] == "post" and menu_post["target_slug"] == "imported-discussion-post"
        assert menu_category["target_kind"] == "category"
        assert menu_category["target_href"] == "/categories/wxr-region-east"
        assert menu_entry == {
            "source_id": "48", "menus": ["main"], "label": "Cover navigation label", "order": "3",
            "parent_menu_item_id": "12", "target_kind": "page", "target_source_id": "44",
            "target_slug": "imported-cover-page", "url": "",
        }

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
        assert [item["id"] for item in plugins["items"] if item["toggle_enabled"]] == ["wordpress-importer"]
        try:
            request(ADMIN + "plugins/oss", token, {"enabled": False}, method="PATCH")
        except HTTPError as error:
            assert error.code == 404
        else:
            raise AssertionError("An independent toggle bypassed storage default validation")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO media_upload_reservations VALUES ('queued-fixture.png', 0), ('expired-fixture.png', unixepoch() - 1), ('active-fixture.png', unixepoch() + 120)")
            db.execute("INSERT INTO media_cleanup_failures VALUES ('queued-fixture.png', 1)")
        cleanup_plugin, = [item for item in request(ADMIN + "plugins", token)["items"] if item["id"] == "oss"]
        assert cleanup_plugin["pending_cleanup"] == "2"
        assert cleanup_plugin["failed_cleanup"] == "1"
        expired = listing("oss-cleanup", page_size=1)
        assert expired["total_items"] == "2" and expired["items"][0]["state"] == "expired"
        queued = listing("oss-cleanup", page=2, page_size=1)
        assert queued["items"] == [{"object_key": "queued-fixture.png", "state": "queued", "expired_at": "", "failed_at": "1970-01-01 00:00:01"}]
        assert listing("oss-cleanup", q="QUEUED", status="queued")["items"] == queued["items"]
        assert listing("oss-cleanup", q="QUEUED", status="expired")["total_items"] == "0"
        newest_failure = listing("oss-cleanup", sort="recent_failure", page_size=1)
        assert newest_failure["total_items"] == "2" and newest_failure["items"] == queued["items"]
        remaining_cleanup = listing("oss-cleanup", sort="recent_failure", page_size=1, page=2)
        assert remaining_cleanup["items"] == expired["items"]
        cleanup_preference = ADMIN + "preferences/oss-cleanup"
        assert request(cleanup_preference, token, {"page_size": "50"}, method="PATCH") == {"page_size": "50"}
        assert request(cleanup_preference, token) == {"page_size": "50"}
        try:
            request(ADMIN + "oss-cleanup", editor_access)
        except HTTPError as error:
            assert error.code == 403
        else:
            raise AssertionError("An editor could inspect the OSS cleanup queue")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM media_upload_reservations WHERE object_key IN ('queued-fixture.png', 'expired-fixture.png', 'active-fixture.png')")
            assert db.execute("SELECT COUNT(*) FROM media_cleanup_failures").fetchone() == (0,)
        importer, = [item for item in plugins["items"] if item["id"] == "wordpress-importer"]
        assert importer["capability"] == "content-import" and importer["enabled"] is False
        disabled_import = subprocess.run(command, capture_output=True, text=True, timeout=10)
        assert disabled_import.returncode != 0 and "Enable the WordPress importer" in disabled_import.stderr
        disabled_transfer = run_transfer()
        assert disabled_transfer.returncode == 1 and disabled_transfer.stdout == ""
        assert "Enable the WordPress importer" in disabled_transfer.stderr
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
        assert {item["source_id"]: item["status"] for item in initial_import["items"]} == {
            "44": "pending_cover", "46": "imported", "47": "imported",
            "48": "unsupported", "49": "unsupported", "50": "unsupported",
        }
        wxr.write_text(wxr.read_text().replace(
            '<rss xmlns:wp=', '<rss xmlns:content="http://purl.org/rss/1.0/modules/content/" xmlns:wp='
        ).replace(
            '<item><title>Imported cover page</title>',
            '<item><title>Imported cover page</title><content:encoded><![CDATA[<p>Classic HTML</p>]]></content:encoded>',
        ))
        classic_report = json.loads(subprocess.check_output(command[:4]))
        classic_page, = [item for item in classic_report["items"] if item["source_id"] == "44"]
        assert classic_page["requires_markdown"] is True and classic_page["blocks"] == []
        html_dir = root / "source-html"
        extracted = json.loads(subprocess.check_output([*command[:4], "--extract-html", html_dir]))
        assert extracted["items"][0] == {**classic_page, "html_file": "44.html"}
        assert {file.name: file.read_text() for file in html_dir.iterdir()} == {"44.html": "<p>Classic HTML</p>"}
        classic_apply = json.loads(subprocess.check_output(command))
        assert classic_apply["needs_markdown"] == 1
        assert classic_apply["items"][0] == {
            "source_id": "44", "kind": "page", "slug": "imported-cover-page",
            "status": "needs_markdown", "blocks": [],
        }
        image = bytes.fromhex(
            "89504e470d0a1a0a0000000d49484452000000010000000108060000001f15c489"
            "0000000a49444154789c63000100000500010d0a2db40000000049454e44ae426082"
        )
        (reviewed_files / "43.png").write_bytes(image)
        oss_put_log = root / "oss-puts.log"
        oss_fixture = subprocess.Popen(
            ["node", REPO / "vjblog/tests/integration/oss-fixture.mjs", str(oss_port), oss_put_log, cert, key, bucket_host],
            env=environment,
        )

        def listens(port_number):
            with socket.socket() as connection:
                return connection.connect_ex(("127.0.0.1", port_number)) == 0

        wait_for(lambda: listens(oss_port))

        def oversized_media(file_size, wordpress_transfer=False):
            boundary = "vjblog-size-boundary"
            parts = []
            if wordpress_transfer:
                parts.append(f'--{boundary}\r\nContent-Disposition: form-data; name="wordpress_transfer"\r\n\r\n1\r\n')
            parts.append(f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="wxr-size-boundary-99.txt"\r\n'
                         "Content-Type: text/plain\r\n\r\n")
            body = "".join(parts).encode() + b"x" * file_size + f"\r\n--{boundary}--\r\n".encode()
            upload_request = Request(f"http://127.0.0.1:{port}{ADMIN}media", body, {
                "Authorization": f"Bearer {token}", "Content-Type": f"multipart/form-data; boundary={boundary}",
            }, method="POST")
            try:
                with opener.open(upload_request, timeout=15):
                    raise AssertionError("Accepted an oversized upload")
            except HTTPError as error:
                assert error.code == 413
                payload = json.load(error)
                assert payload["error"] == "payload_too_large"
                return payload["message"]

        assert "10 MB" in oversized_media(10 * 1024 * 1024 + 1, wordpress_transfer=True)
        assert request(importer_path, token)["max_upload_bytes"] == 10 * 1024 * 1024
        plugins = request(ADMIN + "plugins", token, {
            "oss_enabled": True, "default_media_storage": "oss", "oss_upload_prefix": "wordpress",
        }, method="PATCH")
        assert plugins["default_media_storage"] == "oss"
        assert request(importer_path, token)["max_upload_bytes"] == 32 * 1024 * 1024
        assert "128 MiB" in oversized_media(128 * 1024 * 1024 + 1)
        assert "32 MiB" in oversized_media(32 * 1024 * 1024 + 1, wordpress_transfer=True)
        assert not any("/wxr-size-boundary-99-" in key for key in oss_put_log.read_text().splitlines())
        with opener.open(replay_request, timeout=10) as reply:
            replayed_local = json.load(reply)
            assert reply.status == 200 and replayed_local["reused"] is True
            reused_local, = replayed_local["media"]
            assert reused_local["id"] == first["media_id"]
            assert reused_local["storage_provider"] == "local"
            assert reused_local["storage_path"] == first["storage_path"]
        assert not any("/wxr-test-import-41-" in key for key in oss_put_log.read_text().splitlines())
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
        failure_upload = Request(upload.full_url,
                                 data=form.replace(b"trail-marker.png", b"fixture-write-failure.png"),
                                 headers={"Authorization": f"Bearer {token}",
                                          "Content-Type": f"multipart/form-data; boundary={boundary}"},
                                 method="POST")
        try:
            with opener.open(failure_upload, timeout=10):
                raise AssertionError("OSS fixture unexpectedly accepted the failing upload")
        except HTTPError as error:
            assert error.code == 503 and json.load(error)["error"] == "storage_unavailable"
        failed_upload, = listing("media-upload-history", q="fixture-write-failure", status="storage_failed")["items"]
        assert failed_upload["provider"] == "oss" and failed_upload["media_id"] == "0"
        upload_day = failed_upload["created_at"].split(" ")[0]
        assert listing("media-upload-history", q="fixture-write-failure", status="storage_failed",
                       provider="oss", recorded_from=upload_day, recorded_through=upload_day,
                       page=99, page_size=1)["items"] == [failed_upload]
        assert listing("media-upload-history", provider="oss", status="storage_failed",
                       recorded_through="1999-12-31")["total_items"] == "0"
        assert listing("media-upload-history", q="fixture-write-failure", status="storage_failed",
                       provider="oss", page_size=1)["items"] == [failed_upload]
        assert listing("media-upload-history", q="fixture-write-failure", status="storage_failed",
                       provider="local")["total_items"] == "0"
        successful_upload, = listing("media-upload-history", q="trail-marker", status="uploaded")["items"]
        assert successful_upload["provider"] == "oss" and successful_upload["media_id"] == uploaded["id"]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute(
                "CREATE TRIGGER reject_fixture_media_insert BEFORE INSERT ON media "
                "WHEN NEW.original_name IN ('fixture-metadata-failure.png','fixture-rollback-failure.png') "
                "BEGIN SELECT RAISE(ABORT, 'fixture metadata failure'); END"
            )
        rejected_metadata_upload = Request(
            upload.full_url, data=form.replace(b"trail-marker.png", b"fixture-metadata-failure.png"),
            headers=upload.headers, method="POST",
        )
        try:
            opener.open(rejected_metadata_upload, timeout=10)
        except HTTPError as error:
            assert error.code == 500 and json.load(error)["error"] == "internal_error"
        else:
            raise AssertionError("Upload succeeded despite the injected metadata failure")
        metadata_failure, = listing("media-upload-history", q="fixture-metadata-failure", status="needs_review")["items"]
        assert metadata_failure["outcome"] == "metadata_failed" and metadata_failure["media_id"] == "0"
        assert listing("media", q="fixture-metadata-failure")["total_items"] == "0"
        failed_object, = [key for key in oss_put_log.read_text().splitlines() if "/fixture-metadata-failure-" in key]
        probe = Request(f"https://127.0.0.1:{oss_port}{failed_object}", method="HEAD",
                        headers={"Authorization": "OSS4-HMAC-SHA256 fixture"})
        try:
            opener.open(probe, timeout=5)
        except HTTPError as error:
            assert error.code == 404
        else:
            raise AssertionError("The OSS object was left behind after metadata failed")
        rejected_rollback_upload = Request(
            upload.full_url, data=form.replace(b"trail-marker.png", b"fixture-rollback-failure.png"),
            headers=upload.headers, method="POST",
        )
        try:
            opener.open(rejected_rollback_upload, timeout=10)
        except HTTPError as error:
            assert error.code == 500
        else:
            raise AssertionError("Upload succeeded despite the injected metadata failure")
        finally:
            with sqlite3.connect(root / "data/vjblog.db") as db:
                db.execute("DROP TRIGGER reject_fixture_media_insert")
        queued, = listing("oss-cleanup", q="fixture-rollback-failure")["items"]
        assert queued["state"] == "queued"
        request(ADMIN + "oss-cleanup/retry", token, {"object_key": queued["object_key"]})
        assert listing("oss-cleanup", q="fixture-rollback-failure")["total_items"] == "0"
        assert uploaded["alt_text"] == "A trail marker"
        assert uploaded["caption"] == "The north trail entrance."
        assert uploaded["storage_path"].startswith("/media/oss/wordpress/")
        assert listing("media", q="north trail entrance", provider="oss")["items"][0]["id"] == uploaded["id"]
        with opener.open(f"http://127.0.0.1:{port}{uploaded['storage_path']}", timeout=5) as response:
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
        with opener.open(f"http://127.0.0.1:{port}{uploaded['storage_path']}", timeout=5) as response:
            assert response.read() == replacement
        retirement_upload = Request(upload.full_url, data=form.replace(b"trail-marker.png", b"fixture-retire-failure.png"),
                                    headers={"Authorization": f"Bearer {token}",
                                             "Content-Type": f"multipart/form-data; boundary={boundary}"}, method="POST")
        with opener.open(retirement_upload, timeout=5) as response:
            disposable, = json.load(response)["media"]
        retire_path = f"{ADMIN}media/{disposable['id']}"
        object_key = disposable["storage_path"].removeprefix("/media/oss/")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute(
                "CREATE TRIGGER reject_fixture_retirement BEFORE INSERT ON media_upload_reservations "
                "WHEN NEW.expires_at = 0 BEGIN SELECT RAISE(ABORT, 'fixture queue failure'); END"
            )
        try:
            request(retire_path, token, method="DELETE")
        except HTTPError as error:
            assert error.code == 500
        else:
            raise AssertionError("Media retirement succeeded despite a cleanup queue write failure")
        finally:
            with sqlite3.connect(root / "data/vjblog.db") as db:
                db.execute("DROP TRIGGER reject_fixture_retirement")
        preserved, = listing("media", q="fixture-retire-failure", provider="oss")["items"]
        assert preserved["id"] == disposable["id"]
        with opener.open(f"http://127.0.0.1:{port}{disposable['storage_path']}", timeout=5) as response:
            assert response.read() == image
        assert request(retire_path, token, method="DELETE") == {"ok": True, "id": disposable["id"]}
        assert listing("media", q="fixture-retire-failure")["total_items"] == "0"
        retired_upload, = listing("media-upload-history", q="fixture-retire-failure")["items"]
        assert retired_upload["outcome"] == "uploaded" and retired_upload["media_id"] == "0"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute("SELECT expires_at FROM media_upload_reservations WHERE object_key=?", (object_key,)).fetchone() == (0,)
        try:
            request(ADMIN + "oss-cleanup/retry", token, {"object_key": object_key})
        except HTTPError as error:
            assert error.code == 503
        else:
            raise AssertionError("Expected the fixture to fail this OSS deletion")
        assert listing("oss-cleanup", q=object_key, status="failed")["total_items"] == "1"
        try:
            opener.open(f"http://127.0.0.1:{port}{disposable['storage_path']}", timeout=5)
        except HTTPError as error:
            assert error.code == 404 and error.headers["Cache-Control"] == "no-store"
        else:
            raise AssertionError("The public media route served a retired object pending cleanup")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM media_upload_reservations WHERE object_key=?", (object_key,))

        request(importer_path, token, {"enabled": False}, method="PATCH")
        assert request(importer_path, token) == {"enabled": False, "max_upload_bytes": 32 * 1024 * 1024}
        disabled_transfer = run_transfer("--attachment", "43")
        assert disabled_transfer.returncode == 1 and disabled_transfer.stdout == ""
        assert "Enable the WordPress importer" in disabled_transfer.stderr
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
            assert db.execute("SELECT COUNT(*) FROM media_upload_reservations WHERE object_key LIKE ?",
                              ("%/wxr-test-import-43-%",)).fetchone() == (0,)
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
        with opener.open(f"http://127.0.0.1:{port}{cover['storage_path']}", timeout=5) as response:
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
        wordpress_original = "https://example.files.wordpress.com/2020/cover.png"
        wordpress_sized = wordpress_original + "?w=604"
        unrelated_query = wordpress_sized + "&crop=1"
        sized_report = root / "sized-transfer.json"
        sized_report.write_text(json.dumps({
            "format": "vjblog-wxr-media-transfer", "version": 1,
            "attachments": [{**cover, "source_url": wordpress_original}],
        }))
        sized_markdown = root / "width-test.md"
        sized_body = (f"![WordPress cover]({wordpress_sized})\n\n"
                      f"![Different transform]({unrelated_query})\n\n"
                      f"`![Example]({wordpress_sized})`\n")
        sized_markdown.write_text(sized_body)
        sized_rewrite = subprocess.check_output([
            "node", REPO / "vjblog/client/scripts/wxr-rewrite-markdown.mjs", sized_report, sized_markdown,
        ], text=True)
        assert sized_rewrite == sized_body.replace(wordpress_sized, cover["storage_path"], 1)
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
        missing_report = root / "partial-transfer.json"
        missing_report.write_text(json.dumps({
            "format": "vjblog-wxr-media-transfer", "version": 1, "attachments": [],
        }))
        omitted = subprocess.run(
            ["node", rewrite_script, missing_report, reviewed_files, output, "--preflight", preflight],
            capture_output=True, text=True, timeout=10,
        )
        assert omitted.returncode == 1 and "44.md" in omitted.stderr
        assert "https://old.example/43.png?a=1&b=2" in omitted.stderr and not output.exists()
        subprocess.run(
            ["node", rewrite_script, transfer_report, reviewed_files, output, "--preflight", preflight],
            check=True, timeout=10,
        )
        assert (output / "44.md").read_text() == rewritten
        assert (output / "45.md").read_text() == "No attachment links"
        command += ["--markdown", output]
        assert json.loads(subprocess.check_output(command))["imported"] == 1
        replayed_import = json.loads(subprocess.check_output(command))
        assert replayed_import["already_imported"] == 3
        imported_page_ids = {item["source_id"]: item["content_id"] for item in replayed_import["items"] if item["kind"] == "page"}
        assert replayed_import["navigation_review"] == [{
            "source_id": "46", "slug": "imported-plain-page", "parent_source_id": "44",
            "parent_slug": "imported-cover-page", "navigation_review": "source_parent_requires_review",
            "content_id": imported_page_ids["46"], "parent_content_id": imported_page_ids["44"],
        }]
        assert replayed_import["menu_review"][0] == {
            **menu_entry, "target_content_id": imported_page_ids["44"],
            "target_state": "draft", "target_href": "/pages/imported-cover-page",
        }
        with sqlite3.connect(root / "data/vjblog.db") as db:
            east_id, = db.execute("SELECT id FROM categories WHERE slug='wxr-region-east'").fetchone()
        assert replayed_import["menu_review"][1] == {**menu_category, "target_content_id": None, "target_term_id": east_id}
        imported_discussion, = listing("posts", q="imported discussion post")["items"]
        assert replayed_import["menu_review"][2] == {
            **menu_post, "target_content_id": int(imported_discussion["id"]),
            "target_state": "draft", "target_href": "/posts/imported-discussion-post",
        }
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
                "SELECT c.slug, c.name FROM categories c JOIN post_categories pc ON c.id = pc.category_id "
                "WHERE pc.post_id = ? ORDER BY c.slug", (imported_discussion["id"],),
            ).fetchall() == [("wxr-region-east", "Region"), ("wxr-region-west", "Region (wxr-region-west)")]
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
        assert request(legacy_url) == {"kind": "page", "slug": "imported-cover-page"}
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO page_trash(page_id,previous_status) VALUES(?,'published')", (page_id,))
        assert status(legacy_url) == 404
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM page_trash WHERE page_id=?", (page_id,))
        assert request(legacy_url) == {"kind": "page", "slug": "imported-cover-page"}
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

        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE pages SET body_source=?, body_html='' WHERE slug='imported-plain-page'",
                       (f"[Attachment](<{first['storage_path']}>)",))
        markdown_refs = request(f"{ADMIN}media/{first['media_id']}/references", token)
        assert markdown_refs["total_items"] == "1" and markdown_refs["items"][0]["state"] == "draft"
        markdown_protected = request(ADMIN + "media/bulk", token, {
            "operation": "delete", "ids": [first["media_id"]],
        })
        assert markdown_protected["results"][0]["status"] == "referenced"
        assert (root / first["storage_path"].lstrip("/")).read_bytes() == b"First WXR attachment"
        references = request(f"{ADMIN}media/{cover['media_id']}/references?page=1&page_size=1", token)
        assert references["total_items"] == "2"
        assert references["items"] == [{
            "kind": "page", "id": str(page_id), "label": "Imported cover page revised", "state": "published",
        }]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            page_media = db.execute(
                "SELECT cover_media_id, body_source, body_html FROM pages WHERE id=?", (page_id,),
            ).fetchone()
            db.execute("UPDATE pages SET cover_media_id=0, body_source='', body_html='' WHERE id=?", (page_id,))
        history_refs = request(f"{ADMIN}media/{cover['media_id']}/references", token)
        assert history_refs["items"] == [{
            "kind": "page_history", "id": str(page_id), "label": "Imported cover page revised", "state": "",
        }], history_refs
        history_media = listing("media", q="wxr-test-import-43", reference="revision_only")
        assert [item["reference_status"] for item in history_media["items"]] == ["revision_only"]
        assert listing("media", q="wxr-test-import-43", reference="no_current_reference")["total_items"] == "0"
        try:
            request(f"{ADMIN}media/{cover['media_id']}", token, method="DELETE")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "media_referenced"
        else:
            raise AssertionError("Single delete accepted an attachment used only by page revisions")
        protected = request(ADMIN + "media/bulk", token, {
            "operation": "delete", "ids": [cover["media_id"], "99999999"],
        })
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE pages SET cover_media_id=?, body_source=?, body_html=? WHERE id=?", (*page_media, page_id))
        assert protected["ok"] is False and protected["deleted"] == "0"
        assert [item["status"] for item in protected["results"]] == ["referenced", "not_found"]
        with opener.open(f"http://127.0.0.1:{port}{cover['storage_path']}", timeout=5) as response:
            assert response.read() == image

        content_export = ["node", REPO / "vjblog/scripts/content-export.mjs"]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO posts(title,slug,is_private) VALUES('Private export post','private-export-post',1)")
            db.execute("INSERT INTO pages(title,slug,is_private) VALUES('Private export page','private-export-page',1)")
            private_page_id = db.execute("SELECT id FROM pages WHERE slug='private-export-page'").fetchone()[0]
        private_upload_url = f"http://127.0.0.1:{port}{ADMIN}private-attachments/page/{private_page_id}"
        with opener.open(Request(private_upload_url, form, {
            "Authorization": f"Bearer {token}",
            "Content-Type": f"multipart/form-data; boundary={boundary}",
        }), timeout=10) as result:
            assert result.status == 201
            attachment = json.load(result)
        attachment_id = attachment["id"]
        assert attachment["storage_path"] == f"/media/private/{attachment_id}"
        attachment_list = f"{ADMIN}private-attachments/page/{private_page_id}?page=2&page_size=1"
        attachment_page = request(attachment_list, token)
        assert attachment_page["page"] == "1" and attachment_page["total_items"] == "1"
        assert attachment_page["items"][0]["id"] == attachment_id
        assert attachment_page["items"][0]["storage_path"] == attachment["storage_path"]
        assert request(attachment_list + "&q=" + attachment_page["items"][0]["original_name"], token) == attachment_page
        assert request(attachment_list + "&q=no-such-attachment", token)["total_items"] == "0"
        private_download = f"http://127.0.0.1:{port}{attachment['storage_path']}"
        with opener.open(Request(private_download, headers={"Authorization": f"Bearer {token}"}), timeout=10) as result:
            assert result.headers["Cache-Control"] == "private, no-store"
            assert result.read() == image
        with opener.open(Request(private_download, headers={"Authorization": f"Bearer {editor_access}"}), timeout=10) as result:
            assert result.read() == image
        for headers in ({}, {"Authorization": f"Bearer {author_token}"}):
            try:
                opener.open(Request(private_download, headers=headers), timeout=5)
            except HTTPError as error:
                assert error.code == 404
            else:
                raise AssertionError("A download without publishing staff access returned private bytes")
        attachment_access = f"{ADMIN}private-attachments/{attachment_id}/access"
        try:
            request(attachment_access)
        except HTTPError as error:
            assert error.code == 401
        else:
            raise AssertionError("An unauthenticated request passed private authorization")
        assert request(attachment_access, token)["object_key"].startswith(".private/")
        for path, method in ((attachment_access, "GET"), (attachment_list, "GET"),
                             (f"{ADMIN}private-attachments/{attachment_id}", "DELETE")):
            try:
                request(path, author_token, method=method)
            except HTTPError as error:
                assert error.code == 403
            else:
                raise AssertionError("An author gained access to private attachment administration")
        try:
            opener.open(Request(private_upload_url, form, {
                "Authorization": f"Bearer {author_token}",
                "Content-Type": f"multipart/form-data; boundary={boundary}",
            }), timeout=5)
        except HTTPError as error:
            assert error.code == 403
        else:
            raise AssertionError("An author uploaded a private attachment")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO page_trash(page_id,previous_status) VALUES (?, 'draft')", (private_page_id,))
        assert status(attachment_access) == 404
        assert request(attachment_list, token)["total_items"] == "0"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM page_trash WHERE page_id = ?", (private_page_id,))
        page_endpoint = f"{ADMIN}pages/{private_page_id}"
        private_page = request(page_endpoint, token)["page"]
        with_private_image = {**private_page, "status": "published",
                              "body_source": f"![Restricted](<{attachment['storage_path']}>)"}
        try:
            request(page_endpoint, token, {**with_private_image, "is_private": "0"}, method="PATCH")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "private_attachment_reference"
        else:
            raise AssertionError("A page with a private attachment was published publicly")
        request(page_endpoint, token, with_private_image, method="PATCH")
        assert f'src="{attachment["storage_path"]}"' in request(page_endpoint, token)["page"]["body_html"]
        quick_fixture = request(f"{ADMIN}pages", token, {
            "title": "Private attachment publication fixture", "slug": "private-attachment-publication",
            "body_source": with_private_image["body_source"], "status": "draft",
        })["page"]
        try:
            request(f"{ADMIN}pages/{quick_fixture['id']}/quick-edit", token, {
                "mode": "status", "status": "published", "expected_updated_at": quick_fixture["updated_at"],
            }, method="PATCH")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "private_attachment_reference"
        else:
            raise AssertionError("Quick Edit published a public draft with a private attachment")
        batch = request(f"{ADMIN}pages/batch-status", token, {
            "status": "published", "items": [{"id": quick_fixture["id"], "expected_updated_at": quick_fixture["updated_at"]}],
        }, method="PATCH")
        assert "remove private attachment links" in batch["results"][0]["outcome"]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("DELETE FROM pages WHERE id = ?", (quick_fixture["id"],))
        try:
            request(f"{ADMIN}private-attachments/{attachment_id}", token, method="DELETE")
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "media_referenced"
        else:
            raise AssertionError("A referenced private attachment was retired")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            try:
                db.execute("UPDATE pages SET is_private=0 WHERE slug='private-export-page'")
            except sqlite3.IntegrityError as error:
                assert str(error) == "private_attachment_reference"
            else:
                raise AssertionError("A direct status change bypassed the private attachment restriction")
            db.execute("UPDATE pages SET body_html='', body_source='' WHERE slug='private-export-page'")
            db.execute("UPDATE pages SET is_private=0 WHERE slug='private-export-page'")
        try:
            request(attachment_access, token)
        except HTTPError as error:
            assert error.code == 404
        else:
            raise AssertionError("An attachment belonging to a public page passed private authorization")
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("PRAGMA foreign_keys = ON")
            db.execute("UPDATE pages SET is_private=1 WHERE slug='private-export-page'")
            db.execute("SAVEPOINT private_retirement")
            db.execute("DELETE FROM pages WHERE id = ?", (private_page_id,))
            assert db.execute("SELECT COUNT(*) FROM private_attachments WHERE id = ?", (attachment_id,)).fetchone() == (0,)
            assert db.execute("SELECT expires_at FROM media_upload_reservations WHERE object_key LIKE '.private/%'").fetchone() == (0,)
            db.execute("ROLLBACK TO private_retirement")
            db.execute("RELEASE private_retirement")
        with opener.open(Request(private_upload_url, form, {
            "Authorization": f"Bearer {token}",
            "Content-Type": f"multipart/form-data; boundary={boundary}",
        }), timeout=10) as result:
            disposable_attachment = json.load(result)
        disposable_id = disposable_attachment["id"]
        disposable_access = f"{ADMIN}private-attachments/{disposable_id}/access"
        disposable_key = request(disposable_access, token)["object_key"]
        assert request(f"{ADMIN}private-attachments/{disposable_id}", token, method="DELETE") == {"ok": True}
        assert status(disposable_access) == 404
        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute("SELECT expires_at FROM media_upload_reservations WHERE object_key = ?", (disposable_key,)).fetchone() == (0,)
            db.execute("INSERT INTO media_upload_reservations VALUES ('fixture-delete-failure.png', 0)")
        assert request(ADMIN + "oss-cleanup", token, {}) == {
            "ok": True, "queue_remaining": "1", "queue_failed": "1",
        }
        failed_cleanup, = listing("oss-cleanup", status="failed", q="fixture-delete")["items"]
        assert failed_cleanup["object_key"] == "fixture-delete-failure.png" and failed_cleanup["failed_at"]
        assert listing("oss-cleanup", status="failed", q="not-the-object")["total_items"] == "0"
        retry_cleanup = ADMIN + "oss-cleanup/retry"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO media_upload_reservations VALUES ('retry-target.png', 0)")
        assert request(retry_cleanup, token, {"object_key": "retry-target.png"}) == {"ok": True}
        assert listing("oss-cleanup", q="retry-target")["total_items"] == "0"
        assert listing("oss-cleanup", status="failed", q="fixture-delete")["total_items"] == "1"

        for key, response_code in [(disposable_key, 404), ("fixture-delete-failure.png", 503)]:
            try:
                request(retry_cleanup, token, {"object_key": key})
            except HTTPError as error:
                assert error.code == response_code
            else:
                raise AssertionError(f"Unexpected cleanup success for {key}")

        with sqlite3.connect(root / "data/vjblog.db") as db:
            assert db.execute("SELECT 1 FROM media_upload_reservations WHERE object_key = ?", (disposable_key,)).fetchone() is None
            db.execute("DELETE FROM media_upload_reservations WHERE object_key = 'fixture-delete-failure.png'")

        manifest = root / "export.json"
        private_wxr = root / "private.xml"
        private_wxr.write_text("""
        <rss xmlns:wp="http://wordpress.org/export/1.2/" xmlns:dc="http://purl.org/dc/elements/1.1/">
          <channel><wp:wxr_version>1.2</wp:wxr_version>
            <item><title>Restricted WordPress post</title><dc:creator>admin</dc:creator>
              <wp:post_type>post</wp:post_type><wp:post_id>71</wp:post_id>
              <wp:post_name>restricted-wordpress-post</wp:post_name><wp:status>private</wp:status></item>
            <item><title>Restricted WordPress page</title><wp:post_type>page</wp:post_type>
              <wp:post_id>72</wp:post_id><wp:post_name>restricted-wordpress-page</wp:post_name>
              <wp:status>private</wp:status>
              <wp:postmeta><wp:meta_key>_thumbnail_id</wp:meta_key><wp:meta_value>74</wp:meta_value></wp:postmeta></item>
            <item><title>Password WordPress page</title><wp:post_type>page</wp:post_type>
              <wp:post_id>73</wp:post_id><wp:post_name>password-wordpress-page</wp:post_name>
              <wp:status>publish</wp:status><wp:post_password>fixture</wp:post_password></item>
            <item><wp:post_type>attachment</wp:post_type><wp:post_id>74</wp:post_id><wp:post_parent>72</wp:post_parent>
              <wp:attachment_url>https://old.example/restricted.png</wp:attachment_url></item>
          </channel>
        </rss>""")
        private_import = ["python3", REPO / "vjblog/scripts/wxr-preflight.py", private_wxr, root]
        private_preflight = json.loads(subprocess.check_output(private_import))
        preview_rows = private_preflight["items"]
        assert [item["target_visibility"] for item in preview_rows] == ["private", "private", None]
        assert private_preflight["attachments"][0]["issues"] == ["restricted_attachment_parent"]
        private_report = root / "private-preflight.json"
        private_report.write_text(json.dumps(private_preflight))
        (reviewed_files / "74.png").write_bytes(image)
        blocked_transfer = subprocess.run([
            "node", REPO / "vjblog/scripts/wxr-transfer-media.mjs",
            private_report, reviewed_files, "private-fixture", f"http://127.0.0.1:{port}",
        ], env={**environment, "VJBLOG_ACCESS_TOKEN": token}, capture_output=True, text=True, timeout=10)
        assert blocked_transfer.returncode == 1
        assert json.loads(blocked_transfer.stdout)["attachments"][0]["failure_stage"] == "preflight"
        assert listing("media", q="wxr-private-fixture-74")["total_items"] == "0"
        private_import += ["--apply", "--source", "private-fixture"]
        private_result = json.loads(subprocess.check_output(private_import))
        assert private_result["imported"] == 2 and private_result["needs_review"] == 1
        assert private_result["pending_covers"] == [
            {"source_id": "72", "cover_source_id": "74", "reason": "restricted_attachment_parent"},
        ]
        assert json.loads(subprocess.check_output(private_import))["already_imported"] == 2
        for collection, noun in (("posts", "post"), ("pages", "page")):
            slug = f"restricted-wordpress-{noun}"
            row, = listing(collection, q=slug, visibility="private")["items"]
            assert row["status"] == "draft"
            request(f"{ADMIN}{collection}/{row['id']}/quick-edit", token, {
                "mode": "status", "status": "published", "expected_updated_at": row["updated_at"],
            }, method="PATCH")
            assert status(f"/api/{collection}/{slug}") == 404
        permalink_ids = {}
        native_links = [
            {"label": "Article", "href": "/posts/permalink-original"},
            {"label": "Page", "href": "/pages/permalink-original"},
        ]
        nav_settings = request(ADMIN + "settings", token)["settings"]
        request(ADMIN + "settings", token, {
            **nav_settings, "navigation_links": json.dumps(native_links),
            "expected_settings_revision": nav_settings["settings_revision"],
        }, method="PATCH")
        assert json.loads(request(ADMIN + "settings", token)["settings"]["navigation_links"]) == native_links
        assert request("/api/navigation").get("links", []) == []
        for collection in ("posts", "pages"):
            with sqlite3.connect(root / "data/vjblog.db") as db:
                content_id = db.execute(
                    f"INSERT INTO {collection}(title,slug,status) VALUES('Permalink fixture','permalink-original','published')"
                ).lastrowid
                permalink_ids[collection] = content_id
                if collection == "pages":
                    db.execute("UPDATE pages SET show_in_nav=1 WHERE id=?", (content_id,))
                    navigation_link = {"label": "Nested link", "href": "https://example.com/", "parent_slug": "permalink-original"}
                    db.execute("INSERT OR REPLACE INTO site_settings(key,value) VALUES('navigation_links',?)",
                               (json.dumps([navigation_link]),))
                    settings_revision = int(db.execute("SELECT value FROM site_settings WHERE key='settings_revision'").fetchone()[0])
                for slug in ("permalink-intermediate", "permalink-final"):
                    db.execute(f"UPDATE {collection} SET slug=? WHERE id=?", (slug, content_id))
                if collection == "pages":
                    assert int(db.execute("SELECT value FROM site_settings WHERE key='settings_revision'").fetchone()[0]) == settings_revision + 2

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
        assert exported_cover["intrinsic_width"] == 1
        assert exported_cover["storage_path"] == cover["storage_path"]
        assert exported_cover["object_key"] == cover["storage_path"].removeprefix("/media/oss/")

        try:
            request(ADMIN + "overview")
        except HTTPError as error:
            assert error.code == 401
        else:
            raise AssertionError("Administration overview was exposed without authentication")
        with sqlite3.connect(root / "data/vjblog.db") as connection:
            connection.executemany(
                "INSERT INTO media_upload_history(original_name,provider,outcome) VALUES(?,'oss',?)",
                [("review-metadata.png", "metadata_failed"), ("review-confirmation.png", "confirmation_failed")],
            )
            connection.execute(
                "INSERT INTO media_upload_history(original_name,provider,outcome,media_id) "
                "SELECT original_name,'local','confirmation_failed',id FROM media WHERE id=?",
                (first["media_id"],),
            )
        review_uploads = listing("media-upload-history", q="review-", provider="oss", status="needs_review", page=2, page_size=1)
        assert review_uploads["total_items"] == "2" and review_uploads["page"] == "2"
        assert [item["outcome"] for item in review_uploads["items"]] == ["metadata_failed"]
        committed_upload, = listing("media-upload-history", status="needs_review", provider="local")["items"]
        assert committed_upload["outcome"] == "confirmation_failed" and committed_upload["media_id"] == first["media_id"]
        overview = request(ADMIN + "overview", token)
        assert overview == {
            "draft_posts": listing("posts", status="draft", page_size=1)["total_items"],
            "scheduled_posts": listing("posts", status="scheduled", page_size=1)["total_items"],
            "pending_comments": listing("comments", status="pending", page_size=1)["total_items"],
            "failed_uploads": listing("media-upload-history", status="storage_failed", page_size=1)["total_items"],
            "uploads_needing_review": listing("media-upload-history", status="needs_review", page_size=1)["total_items"],
            "failed_publication_runs": listing("publication-runs", status="error", page_size=1)["total_items"],
            "failed_attachment_transfers": listing("wordpress-attachment-transfers", status="failed", page_size=1)["total_items"],
            "submitted_reviews": listing("reviews", status="submitted", page_size=1)["total_items"],
            "approved_reviews": listing("reviews", status="approved", page_size=1)["total_items"],
        }
        assert int(overview["failed_uploads"]) > 0

        backup_parent = root / "backups"
        restored_root = root / "restored"
        backup_script = REPO / "scripts/product/vjblog/vjblog_backup.sh"
        restore_script = REPO / "scripts/product/vjblog/vjblog_restore.sh"
        subprocess.run(["bash", backup_script, root, backup_parent], check=True, timeout=15)
        backup, = backup_parent.iterdir()
        subprocess.run(["bash", restore_script, backup, restored_root], check=True, timeout=15)
        restored_manifest = root / "restored-export.json"
        restored_manifest.write_bytes(subprocess.check_output([*content_export, "export", restored_root], timeout=10))
        assert json.loads(restored_manifest.read_bytes()) == exported
        audit = subprocess.run([*content_export, "verify-oss", restored_manifest],
                               env=environment, capture_output=True, text=True, timeout=15)
        assert audit.returncode == 1, audit.stderr
        audited = json.loads(audit.stdout)
        assert audited["verified"] == 3, audited
        assert [failure["reason"] for failure in audited["failures"]] == ["missing"]
        wrong_size = root / "export-wrong-media-size.json"
        exported_cover["size_bytes"] = "1"
        wrong_size.write_text(json.dumps(exported))
        audit = subprocess.run([*content_export, "verify-oss", wrong_size], env=environment, capture_output=True, text=True, timeout=15)
        assert audit.returncode == 1 and {failure["reason"] for failure in json.loads(audit.stdout)["failures"]} == {"missing", "size_mismatch"}
        assert (restored_root / first["storage_path"].lstrip("/")).read_bytes() == b"First WXR attachment"
        with socket.socket() as api_listener:
            api_listener.bind(("127.0.0.1", 0))
            restored_port = api_listener.getsockname()[1]
        client_dist = root / "client-dist"
        client_dist.mkdir()
        (client_dist / "index.html").write_text("<html><head><title>VJ Blog</title></head><body></body></html>")
        public_origin = f"http://127.0.0.1:{restored_port}"
        restored_environment = {
            **environment, "VJBLOG_ROOT": str(restored_root), "VJBLOG_PORT": str(restored_port),
            "VJBLOG_CLIENT_DIST": str(client_dist), "VJBLOG_PUBLIC_ORIGIN": public_origin,
        }
        restored_api = subprocess.Popen([runtime, "run", api], env=restored_environment)
        wait_for(lambda: listens(restored_port))

        def restored_public(path):
            with opener.open(f"http://127.0.0.1:{restored_port}{path}", timeout=5) as response:
                return json.load(response)

        def restored_admin(path, token=None, data=None):
            headers = {"Authorization": f"Bearer {token}"} if token else {}
            if data is not None:
                headers["Content-Type"] = "application/json"
            restored_request = Request(
                public_origin + path, headers=headers,
                data=json.dumps(data).encode() if data is not None else None,
            )
            with opener.open(restored_request, timeout=5) as response:
                return json.load(response)

        restored_token = restored_admin("/api/auth/login", data={"username": "admin", "password": "admin"})["access_token"]
        restored_comment = next(item for item in restored_admin(export_path, restored_token)["items"] if item["id"] == str(oldest))
        assert restored_comment["author_name"] == "Removed" and restored_comment["body"] == "[Comment removed]"
        assert all(restored_comment[field] == "" for field in ("author_email", "author_url", "author_ip"))
        restored_thread = next(item for item in restored_public(comments + "?page=2")["items"] if item["id"] == str(oldest))
        assert restored_thread["replies"][-1] == moderator_public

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

        historical_references = f"{ADMIN}media/{cover['media_id']}/references"
        restored_references = restored_admin(historical_references, restored_token)
        assert restored_references == request(historical_references, token)
        assert any(item["kind"] == "page_history" for item in restored_references["items"])
        restored_private_url = public_origin + attachment["storage_path"]
        with opener.open(Request(restored_private_url, headers={"Authorization": f"Bearer {restored_token}"}), timeout=5) as response:
            assert response.headers["Cache-Control"] == "private, no-store"
            assert response.read() == image
        try:
            opener.open(restored_private_url, timeout=5)
        except HTTPError as error:
            assert error.code == 404
        else:
            raise AssertionError("Restored private attachment was accessible without authorization")
        restored_uploads = restored_admin(ADMIN + "media-upload-history?q=fixture-write-failure", restored_token)
        assert restored_uploads["total_items"] == "1" and restored_uploads["items"] == [failed_upload]
        assert restored_admin(ADMIN + "media-upload-history?q=trail-marker", restored_token)["items"] == [successful_upload]
        restored_runs = restored_admin(ADMIN + "publication-runs?status=ok&page_size=1", restored_token)
        assert restored_runs["items"] == successful_runs["items"]
        assert restored_admin(ADMIN + "publication-runs/retry", restored_token, data={})["published_count"] == 0
        manual_runs = restored_admin(ADMIN + "publication-runs?status=ok&page_size=1", restored_token)
        assert int(manual_runs["total_items"]) == int(restored_runs["total_items"]) + 1
        manual_run, = manual_runs["items"]
        assert manual_run["published_count"] == "0"
        assert manual_run["message"] == "No scheduled posts were due."
        oldest_run = restored_admin(ADMIN + "publication-runs?status=ok&sort=oldest&page_size=1", restored_token)
        assert oldest_run["items"] == restored_runs["items"]
        second_oldest_run = restored_admin(ADMIN + "publication-runs?status=ok&sort=oldest&page_size=1&page=2", restored_token)
        assert second_oldest_run["items"] == [manual_run]
        publication_retry_path = ADMIN + "publication-runs/retry"
        with sqlite3.connect(restored_root / "data/vjblog.db") as db:
            due_post = db.execute(
                "INSERT INTO posts(title,slug,status,published_at) "
                "VALUES('Retry publication','retry-publication','scheduled','2000-01-01 00:00:00')"
            ).lastrowid
            db.execute(
                "CREATE TRIGGER reject_fixture_publication BEFORE UPDATE OF status ON posts "
                "WHEN OLD.slug = 'retry-publication' AND NEW.status = 'published' "
                "BEGIN SELECT RAISE(ABORT, 'fixture write failure'); END"
            )
        failed_run = restored_admin(publication_retry_path, restored_token, data={})
        assert failed_run == {"status": "error", "published_count": 0, "message": "Failed to publish due scheduled posts."}
        failures = restored_admin(ADMIN + "publication-runs?status=error", restored_token)
        failure_row, = failures["items"]
        assert restored_admin(ADMIN + "overview", restored_token)["failed_publication_runs"] == failures["total_items"] == "1"
        assert failure_row["message"] == failed_run["message"]
        recorded_day = failure_row["created_at"].split(" ")[0]
        matched_runs = restored_admin(
            ADMIN + f"publication-runs?status=error&q=FAILED+TO+PUBLISH&recorded_from={recorded_day}&recorded_through={recorded_day}&page=99&page_size=1",
            restored_token,
        )
        assert matched_runs["page"] == "1" and matched_runs["items"] == [failure_row]
        excluded_runs = restored_admin(ADMIN + "publication-runs?status=error&recorded_through=1999-12-31", restored_token)
        assert excluded_runs["total_items"] == "0"
        with sqlite3.connect(restored_root / "data/vjblog.db") as db:
            assert db.execute("SELECT status FROM posts WHERE id=?", (due_post,)).fetchone() == ("scheduled",)
            assert db.execute("SELECT COUNT(*) FROM post_revisions WHERE post_id=?", (due_post,)).fetchone() == (0,)
            db.execute("DROP TRIGGER reject_fixture_publication")
        assert restored_admin(publication_retry_path, restored_token, data={})["published_count"] == 1
        assert restored_admin(publication_retry_path, restored_token, data={})["published_count"] == 0
        with sqlite3.connect(restored_root / "data/vjblog.db") as db:
            assert db.execute("SELECT status FROM posts WHERE id=?", (due_post,)).fetchone() == ("published",)
            assert db.execute("SELECT COUNT(*) FROM post_revisions WHERE post_id=?", (due_post,)).fetchone() == (1,)
        assert restored_public("/api/posts/due-worker-fixture")["post"]["title"] == "Due worker fixture"
        with opener.open(public_origin + first["storage_path"], timeout=5) as response:
            assert response.read() == b"First WXR attachment"

        assert restored_public(legacy_url) == {"kind": "page", "slug": "imported-cover-page"}
        public_page = restored_public("/api/pages/imported-cover-page")["page"]
        assert public_page["cover_storage_path"] == cover["storage_path"]
        assert public_page["cover_alt_text"] == "Blue mountains at dusk"
        assert public_page["cover_caption"] == "A view from the ridge."
        assert public_page["cover_intrinsic_width"] == "1"
        assert public_page["body_image_widths"] == {cover["storage_path"]: 1}
        assert f'src="{cover["storage_path"]}"' in public_page["body_html"]
        old_public_url = public_origin + "/2020/featured-page/"
        connection = HTTPConnection("127.0.0.1", restored_port, timeout=5)
        try:
            for method in ("GET", "HEAD"):
                connection.request(method, "/2020/featured-page/?utm_source=archive")
                with connection.getresponse() as response:
                    assert response.status == 301
                    assert response.getheader("Location") == "/pages/imported-cover-page?utm_source=archive"
                    response.read()
        finally:
            connection.close()
        with opener.open(old_public_url, timeout=5) as response:
            assert response.url == public_origin + "/pages/imported-cover-page"
            html = response.read().decode()
            assert "<title>Imported cover page revised</title>" in html
            assert f'property="og:image" content="{public_origin}{cover["storage_path"]}?style=vjblog-cover-1280"' in html
            assert 'property="og:image:alt" content="Blue mountains at dusk"' in html
            assert 'name="twitter:card" content="summary_large_image"' in html
        with opener.open(public_origin + exported_cover["storage_path"], timeout=5) as response:
            assert response.read() == image
        with opener.open(public_origin + exported_cover["storage_path"] + "?style=vjblog-cover-1280", timeout=5) as response:
            assert response.read() == image

        restored_database = restored_root / "data/vjblog.db"
        with sqlite3.connect(restored_database) as db:
            category_id = db.execute("INSERT INTO categories(name,slug,description) VALUES('Fixture category','metadata-fixture','Category description')").lastrowid
            tag_id = db.execute("INSERT INTO tags(name,slug) VALUES('Fixture tag','metadata-fixture')").lastrowid
            for index in range(11):
                published_id = db.execute(
                    "INSERT INTO posts(title,slug,status,published_at) VALUES('Metadata fixture',?,'published','2012-03-01 00:00:00')",
                    (f"metadata-fixture-{index}",),
                ).lastrowid
                db.execute("INSERT INTO post_categories VALUES(?,?)", (published_id, category_id))
                db.execute("INSERT INTO post_tags VALUES(?,?)", (published_id, tag_id))
        for collection, title in (("categories", "Fixture category"), ("tags", "Fixture tag")):
            term_path = f"/{collection}/metadata-fixture"
            last_page = restored_public(f"/api{term_path}?page=99")["page"]
            assert int(last_page) > 1
            with opener.open(public_origin + term_path + "?page=99&utm_source=fixture", timeout=5) as response:
                term_html = response.read().decode()
                assert f"<title>{title}</title>" in term_html
                assert f'<link rel="canonical" href="{public_origin}{term_path}?page={last_page}"' in term_html
            try:
                opener.open(public_origin + f"/{collection}/missing-metadata-fixture", timeout=5)
            except HTTPError as error:
                assert error.code == 404
            else:
                raise AssertionError("Missing taxonomy term returned a successful HTML response")

        for path, title in (("/archive", "Archive"), ("/categories", "Categories"), ("/tags", "Tags")):
            last_page = restored_public(f"/api{path}?page=99")["page"]
            canonical = path if last_page == "1" else f"{path}?page={last_page}"
            with opener.open(public_origin + path + "/?page=99&utm_source=fixture", timeout=5) as response:
                directory_html = response.read().decode()
                assert f"<title>{title}</title>" in directory_html
                assert f'<link rel="canonical" href="{public_origin}{canonical}"' in directory_html
        for path, canonical_path, title in (
            ("/archive/2012", "/archive/2012", "2012 archive"),
            ("/archive/2012/3", "/archive/2012/03", "2012-03 archive"),
        ):
            last_page = restored_public(f"/api{path}?page=99")["page"]
            assert int(last_page) > 1
            with opener.open(public_origin + path + "?page=99&utm_source=fixture", timeout=5) as response:
                archive_html = response.read().decode()
                assert f"<title>{title}</title>" in archive_html
                assert f'<link rel="canonical" href="{public_origin}{canonical_path}?page={last_page}"' in archive_html
        for path, expected in (("/archive/2012/13", 400), ("/archive/2012/04", 404)):
            try:
                opener.open(public_origin + path, timeout=5)
            except HTTPError as error:
                assert error.code == expected
            else:
                raise AssertionError(f"Invalid or missing archive returned a successful HTML response: {path}")

        for collection, content_id in permalink_ids.items():
            canonical = f"/{collection}/permalink-original"
            if collection == "pages":
                assert restored_public("/api/navigation")["links"] == [{**navigation_link, "parent_slug": "permalink-final"}]
            connection = HTTPConnection("127.0.0.1", restored_port, timeout=5)
            try:
                for method in ("GET", "HEAD"):
                    for slug in ("permalink-original", "permalink-intermediate"):
                        connection.request(method, f"/{collection}/{slug}?comments_page=2&utm_source=old%20link")
                        with connection.getresponse() as response:
                            assert response.status == 301
                            assert response.getheader("Location") == f"/{collection}/permalink-final?comments_page=2&utm_source=old%20link"
                            response.read()
                with sqlite3.connect(restored_database) as db:
                    db.execute(
                        f"INSERT INTO {collection}(title,slug,status) VALUES('Reused permalink','permalink-original','published')"
                    )
                connection.request("GET", canonical)
                with connection.getresponse() as response:
                    assert response.status == 200 and b"Reused permalink" in response.read()
                with sqlite3.connect(restored_database) as db:
                    db.execute(f"UPDATE {collection} SET status='draft' WHERE id=?", (content_id,))
                connection.request("GET", f"/{collection}/permalink-intermediate")
                with connection.getresponse() as response:
                    assert response.status == 404 and response.getheader("Location") is None
                    response.read()
            finally:
                connection.close()

        oss_fixture.terminate()
        oss_fixture.wait(timeout=8)
        try:
            opener.open(Request(public_origin + attachment["storage_path"], headers={
                "Authorization": f"Bearer {restored_token}",
            }), timeout=5)
        except HTTPError as error:
            assert error.code == 503
            assert error.headers["Cache-Control"] == "private, no-store"
            assert error.read() == b""
        else:
            raise AssertionError("Private ingress returned success after OSS became unavailable")
        try:
            opener.open(public_origin + exported_cover["storage_path"] + "?style=vjblog-cover-1280", timeout=5)
        except HTTPError as error:
            assert error.code == 503
            assert error.headers["Cache-Control"] == "no-store"
            assert error.read() == b""
        else:
            raise AssertionError("Public media ingress returned success after OSS became unavailable")

        for collection, singular in (("posts", "post"), ("pages", "page")):
            with sqlite3.connect(root / "data/vjblog.db") as db:
                slug = f"revision-restore-{singular}"
                content_id = db.execute(
                    f"INSERT INTO {collection}(title,slug,status,body_source) VALUES(?,?,'draft','Current body')",
                    ("Current title", slug),
                ).lastrowid
                db.executemany(
                    f"INSERT INTO {singular}_revisions({singular}_id,title,body_source,slug,status) VALUES(?,?,?,?,'draft')",
                    [(content_id, f"Revision {index}", f"Body {index}", slug) for index in range(35)],
                )
            endpoint = f"{ADMIN}{collection}/{content_id}"
            older = request(endpoint + "/revisions?page=2", token)
            oldest = older["items"][-1]
            assert oldest["title"] == "Revision 0"
            request(f"{endpoint}/revisions/{oldest['id']}/restore", token, {
                "expected_updated_at": request(endpoint, token)[singular]["updated_at"],
            }, method="POST")
            current = request(endpoint, token)[singular]
            assert current["title"] == "Revision 0" and current["body_source"] == "Body 0"
            history = request(endpoint + "/revisions", token)
            assert int(history["total_items"]) == int(older["total_items"]) + 1
            assert history["items"][0]["title"] == current["title"]

    finally:
        children = [
            process for process in (server, restored_api, oss_fixture)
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
    print("Verified admin pagination, filtered totals, stable ordering, and collection limits.")
