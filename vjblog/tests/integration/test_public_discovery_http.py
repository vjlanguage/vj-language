"""Verify the discovery documents served by a checked native VJ Blog."""

from email.utils import parsedate_to_datetime
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import monotonic, sleep
from urllib.error import HTTPError
from urllib.request import ProxyHandler, Request, build_opener
from xml.etree import ElementTree

ORIGIN = "https://discovery.example.test"
SITEMAP = "{http://www.sitemaps.org/schemas/sitemap/0.9}"
MEDIA = "{http://search.yahoo.com/mrss/}"


def seed(database):
    with sqlite3.connect(database) as connection:
        cover = connection.execute(
            "INSERT INTO media(storage_path, original_name, mime_type, intrinsic_width) VALUES (?, ?, ?, ?) RETURNING id",
            ("/media/oss/discovery.png", "discovery.png", "image/png", 901),
        ).fetchone()[0]
        connection.execute(
            "UPDATE site_settings SET value = ? WHERE key = 'site_title'", ("A & B <Blog>",)
        )
        connection.executemany(
            "INSERT INTO posts(title, slug, excerpt, status, published_at, cover_media_id, updated_at) "
            "VALUES (?, ?, ?, ?, ?, ?, ?)",
            [
                ("Escaped <Article>", "公开+url", "Text &\x0b examples", "published", "2026-11-19 02:00:00+02:00", cover, "2026-11-20 08:00:00.123"),
                ("Due", "discovery-due", "Discovery shared query", "scheduled", "2000-01-02 03:04:05", None, "2026-11-20 08:01:00"),
                ("Future", "discovery-future", "", "scheduled", "2999-01-02 03:04:05", None, "2026-11-20 08:01:00"),
                ("Draft", "discovery-draft", "", "draft", None, None, "2026-11-20 08:02:00"),
                ("Trash fixture", "discovery-trash", "", "published", "1999-07-01 00:00:00", None, "2026-11-20 08:03:00"),
            ],
        )
        connection.execute(
            "INSERT INTO post_trash(post_id, previous_status) SELECT id, 'published' FROM posts WHERE slug = 'discovery-trash'"
        )
        connection.executemany(
            "INSERT INTO pages(title, slug, status) VALUES (?, ?, ?)",
            [("Published page", "docs & notes", "published"), ("Draft page", "discovery-draft-page", "draft"),
             ("Trashed page", "discovery-trash-page", "published")],
        )
        connection.execute("INSERT INTO page_trash(page_id,previous_status) SELECT id,'published' FROM pages WHERE slug='discovery-trash-page'")
        connection.execute("UPDATE pages SET body_source='Discovery shared query, 100% and release_notes' WHERE slug IN ('docs & notes','discovery-trash-page')")
        body = '<p><img src="/media/oss/discovery.png" alt="Fixture"></p>'
        connection.execute("UPDATE posts SET body_html = ? WHERE cover_media_id = ?", (body, cover))
        connection.execute("UPDATE pages SET body_html = ? WHERE slug = 'docs & notes'", (body.replace('src="/media', f'src="{ORIGIN}/media'),))
        for terms, relations, key, slug in (
            ("categories", "post_categories", "category_id", "general"),
            ("tags", "post_tags", "tag_id", "foundation"),
        ):
            connection.execute(
                f"INSERT OR IGNORE INTO {relations}(post_id, {key}) "
                f"SELECT posts.id, {terms}.id FROM posts CROSS JOIN {terms} "
                f"WHERE posts.cover_media_id = ? AND {terms}.slug = ?",
                (cover, slug),
            )
        connection.execute("INSERT INTO tags(name,slug) VALUES('Empty tag','discovery-empty-tag')")
        connection.execute(
            "INSERT INTO posts(title,slug,status,is_private,published_at) "
            "VALUES('Private post','discovery-private-post','published',1,'1998-06-05 00:00:00')"
        )
        connection.execute(
            "INSERT INTO pages(title,slug,status,is_private,show_in_nav) VALUES('Private page','discovery-private-page','published',1,1)"
        )
        connection.execute(
            "INSERT INTO site_settings(key,value) SELECT 'home_page_id', id FROM pages "
            "WHERE slug='discovery-private-page' ON CONFLICT(key) DO UPDATE SET value=excluded.value"
        )
        destinations = [
            "/posts/discovery-due", "/pages/docs%20%26%20notes",
            "/posts/discovery-private-post", "/pages/discovery-private-page",
            "/posts/discovery-future", "/posts/discovery-draft", "/pages/discovery-draft-page",
            "/posts/discovery-trash", "/pages/discovery-trash-page", "/pages/missing",
            "https://example.test/about",
        ]
        connection.execute(
            "INSERT INTO site_settings(key,value) VALUES('navigation_links',?) "
            "ON CONFLICT(key) DO UPDATE SET value=excluded.value",
            (json.dumps([{"label": href, "href": href} for href in destinations]),),
        )


def verify(runtime, api, migration, root):
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        port = listener.getsockname()[1]
    environment = {
        **os.environ,
        "VJ_ENV_FILE": "/dev/null",
        "VJ_ENV": "development",
        "VJBLOG_ROOT": str(root),
        "VJBLOG_HOST": "127.0.0.1",
        "VJBLOG_PORT": str(port),
        "VJBLOG_PUBLIC_ORIGIN": "HTTPS://Discovery.Example.Test:443/",
    }
    opener = build_opener(ProxyHandler({}))

    def request(path, *, host=None):
        headers = {"Host": host} if host else {}
        call = Request(f"http://127.0.0.1:{port}{path}", headers=headers)
        try:
            response = opener.open(call, timeout=10)
        except HTTPError as error:
            response = error
        with response:
            return response.code, response.headers.get_content_type(), response.read()

    subprocess.run([runtime, "run", migration], env=environment, check=True)
    database = root / "data/vjblog.db"
    seed(database)
    server = subprocess.Popen([runtime, "run", api], env=environment)
    try:
        deadline = monotonic() + 10
        while True:
            try:
                if request("/health")[0] == 200:
                    break
            except OSError:
                pass
            if monotonic() >= deadline:
                raise AssertionError("Discovery fixture failed to become ready")
            sleep(0.04)

        status, mime, rss_text = request("/rss.xml", host="spoofed.example.test")
        assert (status, mime) == (200, "application/rss+xml")
        assert request("/feed.xml")[2] == rss_text
        feed = ElementTree.fromstring(rss_text)
        assert feed.attrib["version"] == "2.0"
        assert feed.findtext("./channel/title") == "A & B <Blog>"
        assert feed.findtext("./channel/link") == f"{ORIGIN}/"
        feed_items = {item.findtext("title"): item for item in feed.findall("./channel/item")}
        item = feed_items["Escaped <Article>"]
        assert item.findtext("description") == "Text & examples"
        assert item.findtext("link") == f"{ORIGIN}/posts/%E5%85%AC%E5%BC%80%2Burl"
        assert parsedate_to_datetime(item.findtext("pubDate")).isoformat() == "2026-11-19T00:00:00+00:00"
        assert item.find(f"{MEDIA}content").attrib["url"] == f"{ORIGIN}/media/oss/discovery.png"
        post = json.loads(request("/api/posts/%E5%85%AC%E5%BC%80%2Burl")[2])["post"]
        assert post["cover_intrinsic_width"] == "901"
        assert post["body_image_widths"] == {"/media/oss/discovery.png": 901}
        page = json.loads(request("/api/pages/docs%20%26%20notes")[2])["page"]
        assert page["cover_intrinsic_width"] == ""
        assert page["body_image_widths"] == post["body_image_widths"]
        for table, key, path in (
            ("posts", "post", "/api/posts/%E5%85%AC%E5%BC%80%2Burl"),
            ("pages", "page", "/api/pages/docs%20%26%20notes"),
        ):
            detail = json.loads(request(path)[2])[key]
            with sqlite3.connect(database) as connection:
                connection.execute(
                    f"UPDATE {table} SET body_html = ? WHERE slug = ?",
                    (detail["body_html"] + '<hr data-page-break="true"><p>Second segment</p>', detail["slug"]),
                )
            first = json.loads(request(path)[2])[key]
            assert (first["body_page"], first["body_total_pages"], first["body_html"]) == ("1", "2", detail["body_html"])
            second = json.loads(request(path + "?body_page=2")[2])[key]
            assert (second["body_page"], second["body_total_pages"], second["body_html"]) == ("2", "2", "<p>Second segment</p>")
            assert second["body_image_widths"] == {}
            for invalid in ("0", "3", "2&body_page=1", "abc"):
                assert request(path + "?body_page=" + invalid)[0] == 404
        posts = json.loads(request("/api/posts?limit=100")[2])
        assert next(item for item in posts["items"] if item["slug"] == "公开+url")["cover_intrinsic_width"] == "901"
        for path in ("/api/feed", "/api/search?q=Escaped", "/api/archive/2026/11", "/api/categories/general", "/api/tags/foundation"):
            status, _, payload = request(path)
            assert status == 200, path
            article = next(item for item in json.loads(payload)["items"] if item["slug"] == "公开+url")
            assert article["cover_intrinsic_width"] == "901", path
        assert "Due" in feed_items
        assert feed_items.keys().isdisjoint(("Draft", "Trash", "Future", "Private post"))
        assert request("/api/posts/discovery-private-post")[0] == 404
        assert request("/api/pages/discovery-private-page")[0] == 404
        assert json.loads(request("/api/metadata")[2])["home_page_slug"] == ""
        for path in ("/api/posts", "/api/feed", "/api/search?q=Private", "/api/archive", "/api/navigation"):
            code, _, payload = request(path)
            assert code == 200 and b"discovery-private-" not in payload, (path, code)
        links = json.loads(request("/api/navigation")[2])["links"]
        assert [link["href"] for link in links] == [
            "/posts/discovery-due", "/pages/docs%20%26%20notes", "https://example.test/about",
        ], links
        with sqlite3.connect(database) as connection:
            connection.execute("UPDATE pages SET is_private = 1 WHERE slug = 'docs & notes'")
        try:
            links = json.loads(request("/api/navigation")[2])["links"]
            assert all(link["href"] != "/pages/docs%20%26%20notes" for link in links)
            assert request("/api/pages/docs%20%26%20notes")[0] == 404
        finally:
            with sqlite3.connect(database) as connection:
                connection.execute("UPDATE pages SET is_private = 0 WHERE slug = 'docs & notes'")
        links = json.loads(request("/api/navigation")[2])["links"]
        assert any(link["href"] == "/pages/docs%20%26%20notes" for link in links)
        assert request("/api/archive/1998/06")[0] == 404
        assert request("/api/posts/discovery-private-post/comments")[0] == 404
        assert request("/api/posts/discovery-trash")[0] == 404
        assert request("/api/pages/discovery-trash-page")[0] == 404
        assert request("/api/archive/1999")[0] == 404
        assert json.loads(request("/api/search?q=Trash%20fixture")[2])["total_items"] == "0"
        assert all(item["slug"] != "discovery-trash" for item in json.loads(request("/api/posts?limit=100")[2])["items"])
        search_items = []
        for page in (1, 2):
            payload = json.loads(request(f"/api/search?q=Discovery%20shared%20query&limit=1&page={page}")[2])
            assert payload["total_items"] == "2" and payload["page"] == str(page)
            item, = payload["items"]
            search_items.append((item["kind"], item["slug"]))
        assert set(search_items) == {("page", "docs & notes"), ("post", "discovery-due")}, search_items
        for kind, slug in search_items:
            filtered = json.loads(request(f"/api/search?q=Discovery%20shared%20query&kind={kind}&page=2")[2])
            assert filtered["total_items"] == "1" and filtered["page"] == "1"
            assert [(item["kind"], item["slug"]) for item in filtered["items"]] == [(kind, slug)]
        assert request("/api/search?q=Discovery&kind=unknown")[0] == 400
        for query in ("%25", "_", "RELEASE_NOTES"):
            literal = json.loads(request(f"/api/search?q={query}")[2])
            assert literal["total_items"] == "1"
            assert literal["items"][0]["slug"] == "docs & notes"

        status, mime, data = request("/sitemap.xml")
        assert (status, mime) == (200, "application/xml")
        sitemap = ElementTree.fromstring(data)
        locations = {
            entry.findtext(f"{SITEMAP}loc"): entry.findtext(f"{SITEMAP}lastmod")
            for entry in sitemap.findall(f"{SITEMAP}url")
        }
        assert locations[f"{ORIGIN}/posts/%E5%85%AC%E5%BC%80%2Burl"] == "2026-11-20T08:00:00Z"
        assert f"{ORIGIN}/pages/docs%20%26%20notes" in locations
        assert f"{ORIGIN}/posts/discovery-due" in locations
        assert {f"{ORIGIN}{path}" for path in ("/categories/general", "/tags/foundation", "/archive/2000", "/archive/2000/01")} <= locations.keys()
        assert f"{ORIGIN}/tags/discovery-empty-tag" not in locations
        assert not any(ending in location for location in locations for ending in ("discovery-future", "discovery-draft", "discovery-trash"))
        assert all("discovery-private-" not in location for location in locations)
        assert request("/sitemap.xml?page=0")[0] == 400
        assert request("/sitemap.xml?page=2")[0] == 404
        status, mime, robots = request("/robots.txt")
        assert (status, mime) == (200, "text/plain")
        assert f"Sitemap: {ORIGIN}/sitemap.xml\n".encode() in robots
        assert b"Disallow: /admin" in robots

        with sqlite3.connect(database) as connection:
            connection.executemany(
                "INSERT INTO pages(title, slug, status) VALUES (?, ?, 'published')",
                ((f"Page {index}", f"sitemap-{index}") for index in range(5000)),
            )
        index = ElementTree.fromstring(request("/sitemap.xml")[2])
        assert index.tag == f"{SITEMAP}sitemapindex"
        assert [
            entry.findtext(f"{SITEMAP}loc") for entry in index.findall(f"{SITEMAP}sitemap")
        ] == [f"{ORIGIN}/sitemap.xml?page=1", f"{ORIGIN}/sitemap.xml?page=2"]
        page_one = ElementTree.fromstring(request("/sitemap.xml?page=1")[2])
        page_two = ElementTree.fromstring(request("/sitemap.xml?page=2")[2])
        first_urls = {item.text for item in page_one.findall(f".//{SITEMAP}loc")}
        second_urls = {item.text for item in page_two.findall(f".//{SITEMAP}loc")}
        assert len(first_urls) == 5000
        assert first_urls.isdisjoint(second_urls)
        assert len(first_urls | second_urls) == len(locations) + 5000
        with sqlite3.connect(database) as connection:
            for month in range(1, 12):
                slug = f"directory-probe-{month:02}"
                post_id = connection.execute(
                    "INSERT INTO posts(title,slug,status,published_at) VALUES (?,?,'published',?) RETURNING id",
                    (slug, slug, f"2000-{month:02}-01 00:00:00"),
                ).fetchone()[0]
                for table, link_table, column in (
                    ("categories", "post_categories", "category_id"), ("tags", "post_tags", "tag_id"),
                ):
                    term_id = connection.execute(f"INSERT INTO {table}(name,slug) VALUES (?,?) RETURNING id",
                                                 (slug, slug)).fetchone()[0]
                    connection.execute(f"INSERT INTO {link_table}(post_id,{column}) VALUES (?,?)", (post_id, term_id))
        for route in ("/api/categories", "/api/tags", "/api/archive"):
            code, _, data = request(route)
            assert code == 200, route
            first_batch = json.loads(data)
            assert first_batch["page"] == "1" and first_batch["page_size"] == "10"
            assert len(first_batch["items"]) == 10 and first_batch["total_pages"] == "2"
            exact_batch = json.loads(request(route + "?page=1&limit=10")[2])
            assert first_batch == exact_batch
            last_batch = json.loads(request(route + "?page=99")[2])
            assert last_batch["page"] == "2"
            assert len(first_batch["items"]) + len(last_batch["items"]) == int(first_batch["total_items"])

        category = "/categories/directory-probe-01"
        tag = "/tags/directory-probe-02"
        empty_tag = "/tags/discovery-empty-tag"
        with sqlite3.connect(database) as connection:
            connection.execute(
                "UPDATE site_settings SET value = ? WHERE key = 'navigation_links'",
                (json.dumps([{"label": href, "href": href} for href in (category, tag, empty_tag)]),),
            )
        assert request("/api" + category)[0] == 200
        assert request("/api" + tag)[0] == 200
        assert request("/api" + empty_tag)[0] == 404
        assert [link["href"] for link in json.loads(request("/api/navigation")[2])["links"]] == [category, tag]

        with sqlite3.connect(database) as connection:
            connection.execute("UPDATE posts SET is_private = 1 WHERE slug = 'directory-probe-01'")
            connection.execute("DELETE FROM post_tags WHERE tag_id = (SELECT id FROM tags WHERE slug = 'directory-probe-02')")
            connection.execute("DELETE FROM tags WHERE slug = 'directory-probe-02'")
        assert request("/api" + category)[0] == 404
        assert request("/api" + tag)[0] == 404
        assert json.loads(request("/api/navigation")[2]).get("links", []) == []
    finally:
        if server.poll() is None:
            server.terminate()
        try:
            server.wait(timeout=8)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait()


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit("usage: test_public_discovery_http.py VJ API MIGRATION")
    executable, artifact, migration_artifact = (Path(value).resolve() for value in sys.argv[1:])
    with TemporaryDirectory(prefix="vjblog-public-discovery-") as directory:
        verify(executable, artifact, migration_artifact, Path(directory))
    print("Native public discovery acceptance passed.")
