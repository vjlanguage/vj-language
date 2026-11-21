"""Verify post review and publication on an isolated API process."""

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


def run_fixture(runtime, api, migration, root):
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        port = listener.getsockname()[1]
    environment = {
        **os.environ, "VJ_ENV": "development", "VJ_ENV_FILE": os.devnull,
        "VJBLOG_ROOT": str(root), "VJBLOG_HOST": "127.0.0.1", "VJBLOG_PORT": str(port),
        "VJBLOG_ADMIN_USERNAME": "admin", "VJBLOG_ADMIN_PASSWORD": "admin", "VJBLOG_ADMIN_PASSWORD_HASH": "",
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
        db.executescript("""
            DROP TRIGGER delete_post_review_history;
            DROP TABLE post_review_history;
            INSERT INTO posts(title,slug,status) VALUES('Existing review','existing-review','draft');
            INSERT INTO post_reviews(post_id,post_version,state,actor,return_note)
              SELECT id,updated_at,'returned','admin','Retained review note.' FROM posts WHERE slug = 'existing-review';
        """)
        legacy_id = db.execute("SELECT id FROM posts WHERE slug = 'existing-review'").fetchone()[0]
    for _ in range(2):
        subprocess.run([runtime, "run", migration], env=environment, check=True)
    server = subprocess.Popen([runtime, "run", api], env=environment)
    try:
        wait_for(health_ready)
        token = request("/api/auth/login", data={"username": "admin", "password": "admin"})["access_token"]
        legacy_history = request(f"{ADMIN}posts/{legacy_id}/review/history", token)
        assert legacy_history["total_items"] == "1"
        legacy_event, = legacy_history["items"]
        assert legacy_event["state"] == "returned" and legacy_event["return_note"] == "Retained review note."
        def listing(collection, **query):
            suffix = f"?{urlencode(query)}" if query else ""
            return request(ADMIN + collection + suffix, token)

        def status(path):
            try:
                request(path, token)
            except HTTPError as error:
                return error.code
            return 200

        retry_path = ADMIN + "publication-runs/retry"
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute(
                "INSERT INTO posts(title,slug,status,published_at) "
                "VALUES ('Retry fixture','retry-fixture','scheduled','2000-01-01 00:00:00')"
            )
        try:
            request(retry_path, data={})
        except HTTPError as error:
            assert error.code == 401
        else:
            raise AssertionError("Anonymous publication retry was accepted")
        assert request(retry_path, token, {}) == {"status": "ok", "published_count": 1, "message": ""}
        assert request(retry_path, token, {})["published_count"] == 0
        publication_runs = listing("publication-runs", status="ok")
        assert publication_runs["total_items"] == "2"
        assert [(item["published_count"], item["message"]) for item in publication_runs["items"]] == [
            ("0", "No scheduled posts were due."),
            ("1", ""),
        ]
        assert status("/api/posts/retry-fixture") == 200
        settings_path = ADMIN + "settings"
        settings = request(settings_path, token)["settings"]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("INSERT INTO pages(title,slug,status,show_in_nav) VALUES('Resources','resources','published',1)")
        child = request(ADMIN + "pages", token, {"title": "Child", "slug": "resources-child", "status": "published"})["page"]
        nav_change = {"show_in_nav": "1", "nav_order": "1", "nav_label": "Child", "expected_updated_at": child["updated_at"]}
        child_nav = f"{ADMIN}pages/{child['id']}/navigation"
        try:
            request(child_nav, token, {**nav_change, "nav_parent_slug": "resources-child"}, "PATCH")
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Page was assigned to its own submenu")
        assert request(child_nav, token, {**nav_change, "nav_parent_slug": "resources"}, "PATCH") == {"id": child["id"]}
        assert next(item for item in request("/api/navigation")["items"] if item["slug"] == "resources-child")["parent_slug"] == "resources"
        links = [
            {"label": "Docs", "href": "https://example.org/docs", "order": "10", "parent_slug": "resources"},
            {"label": "Source", "href": "https://example.org/source", "order": "0"},
            {"label": "Topic", "href": "/categories/updates", "parent_slug": "resources"},
            {"label": "Tag", "href": "/tags/notes", "parent_slug": "resources"},
            {"label": "Unicode tag", "href": "/tags/%E6%9B%B4%E6%96%B0", "parent_slug": "resources"},

        ]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.executescript("""
                INSERT INTO categories(name,slug) VALUES('Updates','updates');
                INSERT INTO tags(name,slug) VALUES('Notes','notes'),('更新','更新');
                INSERT INTO post_categories(post_id,category_id)
                  SELECT posts.id,categories.id FROM posts,categories
                  WHERE posts.slug='retry-fixture' AND categories.slug='updates';
                INSERT INTO post_tags(post_id,tag_id)
                  SELECT posts.id,tags.id FROM posts,tags
                  WHERE posts.slug='retry-fixture' AND tags.slug IN ('notes','更新');
            """)
        saved = request(settings_path, token, {**settings, "navigation_links": json.dumps(links[::-1])}, "PATCH")
        assert json.loads(saved["settings"]["navigation_links"]) == links[::-1]
        assert request("/api/navigation")["links"] == links[::-1]
        for invalid_href in ("javascript:alert(1)", "//example.org/unsafe", "/categories/../admin", "/tags/%2fadmin", "/categories/%2e%2e", "/tags/%FF"):
            try:
                request(settings_path, token, {**settings, "navigation_links": json.dumps([{"label": "Bad", "href": invalid_href}])}, "PATCH")
            except HTTPError as error:
                assert error.code == 400
            else:
                raise AssertionError(f"Navigation accepted unsupported destination {invalid_href}")
        assert request("/api/navigation")["links"] == links[::-1]
        with sqlite3.connect(root / "data/vjblog.db") as db:
            db.execute("UPDATE pages SET is_private=1 WHERE slug='resources'")
        assert request("/api/navigation")["links"] == [links[1]]
        assert not any(item["slug"] == "resources-child" for item in request("/api/navigation")["items"])
        with sqlite3.connect(root / "data/vjblog.db") as db:
            parent_id = db.execute("SELECT id FROM pages WHERE slug='resources'").fetchone()[0]
            db.execute("DELETE FROM pages WHERE id=?", (parent_id,))
            db.execute("INSERT INTO pages(id,title,slug,status,show_in_nav) VALUES(?, 'Replacement','replacement-parent','published',1)", (parent_id,))
            assert db.execute("SELECT nav_parent_id, show_in_nav FROM pages WHERE slug='resources-child'").fetchone() == (None, 0)
        assert not any(item["slug"] == "resources-child" for item in request("/api/navigation")["items"])
        request(settings_path, token, {**settings, "navigation_links": "[]"}, "PATCH")
        assert "links" not in request("/api/navigation")

        for collection, singular in (("posts", "post"), ("pages", "page")):
            private_slug = f"review-private-{singular}"
            payload = {"title": "Private content", "slug": private_slug, "status": "published", "is_private": "1"}
            created = request(ADMIN + collection, token, payload)[singular]
            private_path = f"{ADMIN}{collection}/{created['id']}"
            assert request(private_path, token)[singular]["is_private"] == "1"
            assert status(f"/api/{collection}/{private_slug}") == 404
            private_list = listing(collection, q=private_slug, visibility="private", status_counts=1)
            assert private_list["status_counts"] == {"published": "1"}
            assert private_list["items"][0]["is_private"] == "1"
            assert listing(collection, q=private_slug, visibility="public")["total_items"] == "0"
            public_payload = {**payload, "is_private": "0", "expected_updated_at": created["updated_at"]}
            request(private_path, token, public_payload, method="PATCH")
            assert request(private_path, token)[singular]["is_private"] == "0"
            assert status(f"/api/{collection}/{private_slug}") == 200
            assert listing(collection, q=private_slug, visibility="public")["total_items"] == "1"

        draft = request(ADMIN + "posts", token, {"title": "Review fixture", "slug": "review-fixture"})["post"]
        review_post = f"{ADMIN}posts/{draft['id']}"

        def review_action(action, version, **fields):
            return request(review_post + "/review", token, {
                "action": action, "expected_updated_at": version, **fields,
            }, method="PATCH")

        assert review_action("submit", draft["updated_at"]) == {"ok": True}
        try:
            review_action("return", draft["updated_at"], return_note=False)
        except HTTPError as error:
            assert error.code == 400
        else:
            raise AssertionError("Review accepted non-text feedback")
        assert listing("posts", q="Review fixture")["items"][0]["review_state"] == "submitted"
        try:
            request(review_post + "/review/publish", token, {"expected_updated_at": draft["updated_at"]})
        except HTTPError as error:
            assert error.code == 409 and json.load(error)["error"] == "review_conflict"
        else:
            raise AssertionError("Published a submitted but unapproved draft")
        assert listing("reviews", status="submitted", q="Review fixture", page=9)["total_items"] == "1"
        assert review_action("return", draft["updated_at"], return_note="Clarify the deployment steps.") == {"ok": True}
        returned = listing("reviews", status="returned", q="Review fixture")["items"][0]
        assert returned["id"] == draft["id"] and returned["return_note"] == "Clarify the deployment steps."
        detail = request(review_post, token)["post"]
        saved_review = request(review_post, token, {**detail, "body_source": "Reviewed Markdown",
                               "expected_updated_at": detail["updated_at"]}, method="PATCH")["post"]
        assert listing("reviews", status="changed")["items"][0]["updated_at"] == saved_review["updated_at"]
        assert listing("reviews", status="changed")["items"][0]["return_note"] == returned["return_note"]
        assert review_action("submit", saved_review["updated_at"]) == {"ok": True}
        assert listing("reviews", status="submitted")["items"][0]["return_note"] == ""
        try:
            review_action("approve", draft["updated_at"])
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Review approved an earlier draft version")
        assert review_action("approve", saved_review["updated_at"]) == {"ok": True}
        assert listing("reviews", status="approved")["total_items"] == "1"
        assert status("/api/posts/review-fixture") == 404
        request(review_post + "/review/publish", token, {"expected_updated_at": saved_review["updated_at"]})
        assert request("/api/posts/review-fixture")["post"]["title"] == "Review fixture"
        assert listing("reviews", q="Review fixture")["total_items"] == "0"
        history = request(review_post + "/review/history?page_size=3", token)
        assert history["total_items"] == "5" and history["total_pages"] == "2"
        assert [item["state"] for item in history["items"]] == ["published", "approved", "submitted"]
        prior_history = request(review_post + "/review/history?page=2&page_size=3", token)["items"]
        assert [item["state"] for item in prior_history] == ["returned", "submitted"]
        assert prior_history[0]["return_note"] == returned["return_note"]
        assert prior_history[0]["post_version"] == draft["updated_at"]
        published = request(review_post, token)["post"]
        try:
            request(review_post, token, {"expected_updated_at": published["updated_at"]}, method="DELETE")
        except HTTPError as error:
            assert error.code == 409
        else:
            raise AssertionError("Deleted a published post outside Trash")
        request(review_post + "/trash", token, {"expected_updated_at": published["updated_at"]})
        in_trash, = listing("posts", status="trash", q="Review fixture")["items"]
        assert request(review_post, token, {"expected_updated_at": in_trash["updated_at"]}, method="DELETE")["ok"]
        assert request(review_post + "/review/history", token)["total_items"] == "0"
    finally:
        server.terminate()
        server.wait(timeout=8)


if __name__ == "__main__":
    artifact_root = Path(subprocess.check_output(
        ["bash", str(REPO / "scripts/lib/artifacts/resolve_root.sh")], text=True
    ).strip())
    api_artifact = Path(os.environ.get("VJBLOG_API_BINARY", REPO / "vjblog/.vjbuild/api")).resolve()
    migration_artifact = Path(os.environ.get("VJBLOG_MIGRATE_BINARY", api_artifact.parent / "migrate")).resolve()
    with TemporaryDirectory(prefix="vjblog-review-") as directory:
        run_fixture(artifact_root / "bin/vj", api_artifact, migration_artifact, Path(directory))
    print("Verified draft review lifecycle and publication isolation.")
