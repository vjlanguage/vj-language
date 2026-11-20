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
            "INSERT INTO media(storage_path, original_name, mime_type) VALUES (?, ?, ?) RETURNING id",
            ("/media/oss/discovery.png", "discovery.png", "image/png"),
        ).fetchone()[0]
        connection.execute(
            "UPDATE site_settings SET value = ? WHERE key = 'site_title'", ("A & B <Blog>",)
        )
        connection.executemany(
            "INSERT INTO posts(title, slug, excerpt, status, published_at, cover_media_id, updated_at) "
            "VALUES (?, ?, ?, ?, ?, ?, ?)",
            [
                ("Escaped <Article>", "公开+url", "Text &\x0b examples", "published", "2026-11-19 02:00:00+02:00", cover, "2026-11-20 08:00:00.123"),
                ("Due", "discovery-due", "", "scheduled", "2000-01-02 03:04:05", None, "2026-11-20 08:01:00"),
                ("Future", "discovery-future", "", "scheduled", "2999-01-02 03:04:05", None, "2026-11-20 08:01:00"),
                ("Draft", "discovery-draft", "", "draft", None, None, "2026-11-20 08:02:00"),
                ("Trash", "discovery-trash", "", "archived", None, None, "2026-11-20 08:03:00"),
            ],
        )
        connection.execute(
            "INSERT INTO post_trash(post_id, previous_status) SELECT id, 'published' FROM posts WHERE slug = 'discovery-trash'"
        )
        connection.executemany(
            "INSERT INTO pages(title, slug, status) VALUES (?, ?, ?)",
            [("Published page", "docs & notes", "published"), ("Draft page", "discovery-draft-page", "draft")],
        )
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
        assert "Due" in feed_items
        assert feed_items.keys().isdisjoint(("Draft", "Trash", "Future", "Private post"))
        assert request("/api/posts/discovery-private-post")[0] == 404
        assert request("/api/pages/discovery-private-page")[0] == 404
        assert json.loads(request("/api/metadata")[2])["home_page_slug"] == ""
        for path in ("/api/posts", "/api/feed", "/api/search?q=Private", "/api/archive", "/api/navigation"):
            code, _, payload = request(path)
            assert code == 200 and b"discovery-private-" not in payload, (path, code)
        assert request("/api/archive/1998/06")[0] == 404
        assert request("/api/posts/discovery-private-post/comments")[0] == 404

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
