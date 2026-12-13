#!/usr/bin/env python3
"""Exercise the website API over TCP in source and standalone VJP modes."""
import argparse
from base64 import b64decode
import contextlib
from copy import deepcopy
import http.client
import json
import os
from pathlib import Path
import secrets
import shutil
import signal
import socket
import sqlite3
import subprocess
import tempfile
import time

from types import SimpleNamespace
from urllib.parse import parse_qs, urlsplit

from oss_fixture import check_presign, endpoint

ENTRY = Path(__file__).resolve().parents[1] / "server.vj"
ADMIN = "/api/admin"
PUBLIC = "/api/public"
USERNAME = "editor"


def password_hash(password):
    if shutil.which("htpasswd"):
        output = subprocess.check_output(
            ["htpasswd", "-niBC", "10", USERNAME], input=password + "\n", text=True,
        )
        return output.strip().split(":", 1)[1]
    import crypt
    return crypt.crypt(password, crypt.mksalt(crypt.METHOD_BLOWFISH, rounds=2**10))


def available_port():
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        return listener.getsockname()[1]


class Client:
    def __init__(self, port):
        self.port = port
        self.cookie = ""

    def request(self, method, path, status, data=None, extra=None):
        headers = {}
        if self.cookie:
            headers["Cookie"] = self.cookie
        if data is not None:
            headers["Content-Type"] = "application/json"
        if extra:
            headers.update(extra)
        body = json.dumps(data, ensure_ascii=False) if data is not None else None
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=25)
        try:
            conn.request(method, path, body.encode() if body is not None else None, headers)
            reply = conn.getresponse()
            payload = reply.read()
            assert reply.status == status, (method, path, status, reply.status, len(payload))
            response_headers = dict(reply.getheaders())
            if method == "HEAD":
                return None, response_headers
            if status >= 400:
                assert set(json.loads(payload)) == {"error", "message"}, payload
            value = json.loads(payload) if payload and response_headers.get("content-type", "").startswith("application/json") else payload
            return value, response_headers
        finally:
            conn.close()

    def upload(self, path, data, filename, mime, kind, status=201):
        boundary = "vjwebsite-boundary"
        body = b"".join([
            f"--{boundary}\r\nContent-Disposition: form-data; name=\"kind\"\r\n\r\n{kind}\r\n".encode(),
            f"--{boundary}\r\nContent-Disposition: form-data; name=\"file\"; filename=\"{filename}\"\r\nContent-Type: {mime}\r\n\r\n".encode(),
            data, f"\r\n--{boundary}--\r\n".encode(),
        ])
        headers = {"Content-Type": f"multipart/form-data; boundary={boundary}"}
        if self.cookie:
            headers["Cookie"] = self.cookie
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=40)
        try:
            conn.request("POST", path, body, headers)
            reply = conn.getresponse()
            payload = reply.read()
            assert reply.status == status, ("POST", path, status, reply.status, payload[:500])
            if status >= 400:
                assert set(json.loads(payload)) == {"error", "message"}, payload
                return json.loads(payload), dict(reply.getheaders())
            return json.loads(payload), dict(reply.getheaders())
        finally:
            conn.close()

    def login(self, password, secure=False, origin=None):
        identity, headers = self.request(
            "POST", ADMIN + "/login", 200, {"username": USERNAME, "password": password},
            {"Origin": origin} if origin else None,
        )
        assert identity == {"id": "admin", "username": USERNAME}
        cookie = headers["set-cookie"]
        for attribute in ["Path=/api/admin", "HttpOnly", "SameSite=Strict", "Max-Age=28800"]:
            assert attribute in cookie, cookie
        assert ("; Secure" in cookie) == secure, cookie
        self.cookie = cookie.split(";", 1)[0]
        assert len(self.cookie.split("=", 1)[1]) == 43


@contextlib.contextmanager
def server(vj, entry, work, environment):
    log = work / "server.log"
    with log.open("w+") as output:
        process = subprocess.Popen(
            [vj, "run", "--no-env", str(entry)], cwd=ENTRY.parents[2], env=environment,
            stdout=output, stderr=subprocess.STDOUT,
        )
        client = Client(int(environment["WEBSITE_API_PORT"]))
        try:
            deadline = time.monotonic() + 15
            while True:
                try:
                    client.request("GET", "/api/health", 200)
                    break
                except OSError:
                    if time.monotonic() >= deadline or process.poll() is not None:
                        raise
                    time.sleep(0.05)
            yield client
        except BaseException:
            output.flush()
            if log.stat().st_size:
                print(log.read_text())
            raise
        finally:
            if process.poll() is None:
                process.send_signal(signal.SIGTERM)
                try:
                    process.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=8)
                    raise
            if process.returncode:
                output.flush()
                raise AssertionError((process.returncode, log.read_text()))


def legacy_database(db_path):
    with sqlite3.connect(db_path) as database:
        database.executescript("""
            CREATE TABLE publications (
                id TEXT PRIMARY KEY NOT NULL, kind TEXT NOT NULL, slug TEXT NOT NULL,
                version TEXT NOT NULL, title TEXT NOT NULL, summary TEXT NOT NULL, body TEXT NOT NULL,
                body_html TEXT NOT NULL, status TEXT NOT NULL, created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL, published_at TEXT, UNIQUE(kind, slug)
            );
            INSERT INTO publications VALUES (
                'legacy-entry', 'release', 'historical-note', '0.7 archive', 'Legacy title',
                'Previous editorial publication', '*Notes*', '<p><em>Notes</em></p>', 'published',
                '2025-01-01T00:00:00Z', '2025-01-01T00:00:00Z', '2025-01-01T00:00:00Z');
            CREATE TABLE site_settings (
                id INTEGER PRIMARY KEY CHECK (id = 1), site_name TEXT NOT NULL, description TEXT NOT NULL);
            INSERT INTO site_settings VALUES (1, 'Saved legacy site', 'Saved description');
        """)


def exercise_cms(api):
    index, _ = api.request("GET", ADMIN + "/pages", 200)
    pages = index["items"]
    assert len(pages) == 22, pages
    assert {(item["id"], item["locale"]) for item in pages} == {
        (name, locale) for locale in ["en", "zh"] for name in (
            "home", "getting-started", "download", "releases", "vscode-vj", "api",
            "blog", "roadmap", "contributing", "features", "examples",
        )
    }
    bootstrap = json.loads((ENTRY.parents[1] / "content/bootstrap.json").read_text())
    expected = {(page["id"], page["locale"]): page for page in bootstrap["pages"]}
    for entry in pages:
        suffix = f'/pages/{entry["id"]}/{entry["locale"]}'
        raw, _ = api.request("GET", ADMIN + suffix, 200)
        assert raw == expected[entry["id"], entry["locale"]], suffix
        try:
            assert api.request("PUT", ADMIN + suffix, 200, raw)[0] == raw
        except AssertionError as error:
            error.add_note(f"seed document: {suffix}")
            raise
        public, _ = api.request("GET", PUBLIC + suffix, 200)
        assert public["hero"]["title"] == entry["title"]
    for locale in ["en", "zh"]:
        suffix = "/site/" + locale
        site, _ = api.request("GET", ADMIN + suffix, 200)
        assert site["siteName"] == "Saved legacy site"
        assert site["securityDeclarationIconAssetId"] == ""
        if locale == "en":
            site["copyright"] = "© <strong>2026 VJ Language</strong>"
            site["securityDeclaration"] = '<a href="https://example.test/security">Security</a>'
        assert api.request("PUT", ADMIN + suffix, 200, site)[0] == site
        if locale == "en":
            public, _ = api.request("GET", PUBLIC + suffix, 200)
            assert public["copyright"] == site["copyright"]
            assert public["securityDeclaration"] == site["securityDeclaration"]
            site["securityDeclaration"] = ""
            assert api.request("PUT", ADMIN + suffix, 200, site)[0] == site
    api.request("GET", PUBLIC + "/pages/invalid/en", 404)
    api.request("GET", PUBLIC + "/site/ja", 404)
    en, _ = api.request("GET", ADMIN + "/pages/home/en", 200)
    zh, _ = api.request("GET", ADMIN + "/pages/home/zh", 200)
    bad = deepcopy(en)
    bad["sections"][0]["kind"] = "unknown"
    api.request("PUT", ADMIN + "/pages/home/en", 400, bad)
    bad = deepcopy(en)
    bad["hero"]["actions"] = [
        {"id": "illegal", "label": "Unsupported", "target": {"kind": "anchor", "anchorId": "owner-links"}}
    ]
    api.request("PUT", ADMIN + "/pages/home/en", 400, bad)
    api.request("PUT", ADMIN + "/pages/home/en", 400, zh)
    roadmap_path = ADMIN + "/pages/roadmap/en"
    roadmap, _ = api.request("GET", roadmap_path, 200)
    roadmap["sections"][0]["ordered"] = not roadmap["sections"][0]["ordered"]
    api.request("PUT", roadmap_path, 400, roadmap)
    destination = {"id": "fixtureLink", "url": "https://example.test/one", "enabled": True, "newTab": True}
    api.request("POST", ADMIN + "/destinations", 400, dict(destination, url="javascript:alert(1)"))
    api.request("POST", ADMIN + "/destinations", 400, dict(destination, url="https://example.test@elsewhere.test/"))
    assert api.request("POST", ADMIN + "/destinations", 201, destination)[0] == destination
    api.request("POST", ADMIN + "/destinations", 409, destination)
    for locale, doc in [("en", en), ("zh", zh)]:
        doc["hero"]["title"] = f"Changed {locale}"
        doc["hero"]["actions"].append(
            {"id": "fixtureReview", "label": f"Action {locale}",
             "target": {"kind": "external", "destinationId": "fixtureLink"}}
        )
        assert api.request("PUT", ADMIN + f"/pages/home/{locale}", 200, doc)[0] == doc
        value, _ = api.request("GET", PUBLIC + f"/pages/home/{locale}", 200)
        resolved = [act for act in value["hero"]["actions"] if act["id"] == "fixtureReview"][0]
        assert resolved["href"] == destination["url"] and resolved["newTab"] is True

    api.request("PUT", ADMIN + "/destinations/fixtureLink", 200, dict(destination, enabled=False))
    for locale in ["en", "zh"]:
        value, _ = api.request("GET", PUBLIC + f"/pages/home/{locale}", 200)
        assert "fixtureReview" not in {act["id"] for act in value["hero"]["actions"]}
    api.request("DELETE", ADMIN + "/destinations/fixtureLink", 204)
    api.request("GET", ADMIN + "/destinations/fixtureLink", 404)
    new = dict(destination, url="https://example.test/two", newTab=False)
    api.request("POST", ADMIN + "/destinations", 201, new)
    site, _ = api.request("GET", ADMIN + "/site/zh", 200)
    site["siteName"] = "问剑站点"
    api.request("PUT", ADMIN + "/site/zh", 200, site)
    assert api.request("GET", PUBLIC + "/site/zh", 200)[0]["siteName"] == "问剑站点"


def upload(api, fixture, certificate, data, filename, mime, kind, *, confirm=True):
    asset, _ = api.upload(ADMIN + "/assets", data, filename, mime, kind)
    assert asset["status"] == "ready" and asset["size"] == len(data)
    assert "stagingKey" not in asset and "objectKey" not in asset and "upload" not in asset
    assert fixture.private_puts[-1][1] == data
    assert fixture.private_puts[-1][2] == "private"
    return asset, None


def exercise_post_images(api, media_admin, media_public, expected, certificate):
    template, _ = api.request("POST", ADMIN + "/templates", 201, {
        "name": "Media reference template", "bodySource": f'![Cover]({media_public})',
    })
    api.request("DELETE", media_admin, 409)
    api.request("DELETE", ADMIN + f'/templates/{template["id"]}', 204, {
        "expectedName": template["name"], "expectedBodySource": template["bodySource"],
    })
    body = f'![Cover]({media_public} "Image title")'
    post = dict(slug="asset-reference", title="Image fixture", summary="", body=body, status="draft")
    preview, _ = api.request("POST", ADMIN + "/posts/preview", 200, {"body": body})
    assert f'<img src="{media_public}"' in preview["bodyHtml"]
    api.request("GET", media_public, 404)
    created, _ = api.request("POST", ADMIN + "/posts", 201, post)
    path = ADMIN + "/posts/" + created["id"]
    api.request("DELETE", media_admin, 409)
    api.request("GET", media_public, 404)
    assert api.request("GET", media_admin + "/download", 200)[0] == expected
    api.request("PUT", path, 200, dict(post, status="published"))
    assert api.request("GET", media_public, 200)[0] == expected
    api.request("HEAD", media_public, 200)
    api.request("DELETE", media_admin, 409)
    api.request("PUT", path, 200, post)
    api.request("GET", media_public, 404)
    api.request("DELETE", media_admin, 409)
    api.request("DELETE", path, 204)
    api.request("GET", media_public, 404)
    examples = f'`{body}`\n\n[link]({media_public})\n\n![Other]({media_public}suffix)'
    decoy, _ = api.request("POST", ADMIN + "/posts", 201, dict(post, body=examples, status="published"))
    api.request("GET", media_public, 404)
    api.request("DELETE", media_admin, 204)
    api.request("DELETE", ADMIN + "/posts/" + decoy["id"], 204)


def exercise_releases(api, fixture, certificate):
    legacy, _ = api.request("GET", PUBLIC + "/releases/historical-note?locale=zh", 200)
    assert legacy["id"] == "legacy-entry" and legacy["legacy"] is True
    assert legacy["version"] == "0.7 archive" and legacy["locale"] == "en" and not legacy["assets"]
    assert api.request("GET", PUBLIC + "/downloads/toolchain", 200)[0]["items"] == []
    zero = b"VJ fixture block\x00" * 4096
    version = "v1.0.0-rc.1"
    filename = f"vj-{version}-linux-musl-aarch64.tar.gz"
    mime = "application/octet-stream"
    asset, _ = upload(api, fixture, certificate, zero, filename, mime, "bundle")
    aid = asset["id"]

    translations = [
        {"locale": "en", "title": "Candidate test notes", "summary": "", "notes": "# Candidate\n\nArtifact fixture"},
        {"locale": "zh", "title": "候选版本", "summary": "仅用于验证", "notes": "**测试**"},
    ]
    association = {"assetId": aid, "kind": "bundle", "target": "linux-musl-aarch64"}
    release = {
        "product": "toolchain", "version": version, "channel": "candidate", "slug": "fixture-candidate",
        "translations": translations, "assets": [association], "issuerEvidence": "Private operator evidence",
    }
    api.request("POST", ADMIN + "/releases", 400, dict(release, version="v1.0.0"))
    api.request("POST", ADMIN + f"/assets/{aid}/complete", 404)
    release_path = PUBLIC + "/releases/fixture-candidate"
    asset_path = release_path + f"/assets/{aid}"
    api.request("GET", asset_path, 404)
    api.request("GET", PUBLIC + f"/assets/{aid}", 404)
    api.request("POST", ADMIN + "/releases", 400, dict(release, assets=[dict(association, target="linux-aarch64")]))
    created, _ = api.request("POST", ADMIN + "/releases", 201, release)
    assert created["status"] == "draft" and created["publishedAt"] is None
    path = ADMIN + f'/releases/{created["id"]}'
    note_draft, _ = api.request("POST", ADMIN + "/releases", 201,
                               dict(release, slug="remove-draft", version="v1.0.0-rc.2", assets=[]))
    api.request("DELETE", ADMIN + f'/releases/{note_draft["id"]}', 204)
    api.request("DELETE", ADMIN + f'/releases/{note_draft["id"]}', 404)
    api.request("GET", release_path, 404)
    api.request("GET", asset_path, 404)
    api.request("POST", ADMIN + "/releases", 409, dict(release, assets=[]))
    api.request("POST", ADMIN + "/releases", 400, dict(release, slug="other-release", assets=[association]))
    api.request("DELETE", ADMIN + f"/assets/{aid}", 409)
    published, _ = api.request("POST", path + "/publish", 200)
    assert published["status"] == "published" and published["publishedAt"]
    api.request("PUT", path, 409, dict(release, assets=[]))
    api.request("DELETE", path, 409)
    detail, _ = api.request("GET", release_path + "?locale=zh", 200)
    assert detail["locale"] == "zh" and detail["title"] == "候选版本"
    assert "<strong>测试</strong>" in detail["bodyHtml"] and "issuerEvidence" not in detail
    files = detail["assets"]
    assert files == [{"id": aid, "kind": "bundle", "target": "linux-musl-aarch64", "filename": filename,
                      "contentType": mime, "size": len(zero), "href": asset_path}]
    listings, _ = api.request("GET", PUBLIC + "/downloads/toolchain?locale=en", 200)
    assert [entry["assets"] for entry in listings["items"]] == [files]
    assert api.request("GET", PUBLIC + "/downloads/vscode", 200)[0]["items"] == []
    api.request("GET", PUBLIC + f"/releases/historical-note/assets/{aid}", 404)
    _, head = api.request("HEAD", asset_path, 200)
    assert head["content-length"] == str(len(zero))
    downloaded, headers = api.request("GET", asset_path, 200)
    assert headers.get("content-disposition") == f'attachment; filename="{filename}"', headers
    assert downloaded == zero
    assert api.request("POST", path + "/withdraw", 200)[0]["status"] == "withdrawn"
    api.request("GET", release_path, 404)
    api.request("GET", asset_path, 404)
    api.request("HEAD", asset_path, 404)
    assert api.request("GET", PUBLIC + "/downloads/toolchain", 200)[0]["items"] == []

    small = b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jq1sAAAAASUVORK5CYII=")
    media_name = "截图 2026.png"
    media_request = {"filename": media_name, "contentType": "image/png", "size": len(small), "kind": "media"}
    for invalid in [".", "..", "nested/file.png", "nested" + chr(92) + "file.png", "line" + chr(10) + "break.png"]:
        api.request("POST", ADMIN + "/assets", 400, dict(media_request, filename=invalid))
    api.request("POST", ADMIN + "/assets", 400, dict(media_request, kind="bundle"))
    media, _ = upload(api, fixture, certificate, small, media_name, "image/png", "media")
    assert media["filename"] == media_name
    mid = media["id"]
    media_admin = ADMIN + f"/assets/{mid}"
    media_public = PUBLIC + f"/assets/{mid}"
    downloaded, download_headers = api.request("GET", media_admin + "/download", 200)
    assert downloaded == small
    disposition = "attachment; filename*=UTF-8''%E6%88%AA%E5%9B%BE%202026.png"
    assert download_headers["content-disposition"] == disposition
    api.request("GET", media_public, 404)
    site_path = ADMIN + "/site/en"
    site, _ = api.request("GET", site_path, 200)
    api.request("PUT", site_path, 400, dict(site, securityDeclarationIconAssetId="missing-media"))
    site["securityDeclaration"] = '<a href="https://example.test/security">Security</a>'
    site["securityDeclarationIconAssetId"] = mid
    api.request("PUT", site_path, 200, site)
    public_site, _ = api.request("GET", PUBLIC + "/site/en", 200)
    assert public_site["securityDeclarationIconAssetId"] == mid
    assert public_site["securityDeclaration"] == site["securityDeclaration"]
    zh_site, _ = api.request("GET", ADMIN + "/site/zh", 200)
    assert zh_site["securityDeclaration"] == zh_site["securityDeclarationIconAssetId"] == ""
    zh_public, _ = api.request("GET", PUBLIC + "/site/zh", 200)
    assert zh_public["securityDeclaration"] == site["securityDeclaration"]
    assert zh_public["securityDeclarationIconAssetId"] == mid
    assert zh_public["siteName"] == zh_site["siteName"]
    api.request("PUT", ADMIN + "/site/zh", 200, dict(zh_site, securityDeclaration="安全声明"))
    zh_public, _ = api.request("GET", PUBLIC + "/site/zh", 200)
    assert zh_public["securityDeclaration"] == "安全声明"
    assert zh_public["securityDeclarationIconAssetId"] == mid
    api.request("PUT", ADMIN + "/site/en", 200, dict(site, securityDeclaration=""))
    assert api.request("GET", PUBLIC + "/site/en", 200)[0]["securityDeclaration"] == "安全声明"
    api.request("PUT", ADMIN + "/site/zh", 200, zh_site)
    assert api.request("GET", PUBLIC + "/site/en", 200)[0]["securityDeclaration"] == ""
    assert api.request("GET", media_public, 200)[0] == small
    api.request("DELETE", media_admin, 409)
    site["securityDeclarationIconAssetId"] = ""
    api.request("PUT", site_path, 200, site)
    api.request("GET", media_public, 404)
    page_path = ADMIN + "/pages/home/en"
    page, _ = api.request("GET", page_path, 200)
    page["hero"]["actions"].append(
        {"id": "fixtureMedia", "label": "Download sample", "target": {"kind": "asset", "assetId": mid}}
    )
    api.request("PUT", page_path, 200, page)
    downloaded, public_headers = api.request("GET", media_public, 200)
    assert downloaded == small and public_headers["content-disposition"] == "inline"
    api.request("DELETE", media_admin, 409)
    page["hero"]["actions"].pop()
    api.request("PUT", page_path, 200, page)
    api.request("GET", media_public, 404)
    exercise_post_images(api, media_admin, media_public, small, certificate)
    vsix_bytes = b"PK fixture extension"
    vsix, _ = upload(api, fixture, certificate, vsix_bytes,
                     "vj-language-0.2.156.vsix", "application/zip", "vsix")
    vsix_id = vsix["id"]

    vsix_release, _ = api.request("POST", ADMIN + "/releases", 201, dict(
        release, product="vscode", version="0.2.156", channel="production", slug="fixture-vsix",
        translations=translations[:1], assets=[{"assetId": vsix_id, "kind": "vsix"}]))
    api.request("POST", ADMIN + f'/releases/{vsix_release["id"]}/publish', 200)
    vsix_records = api.request("GET", PUBLIC + "/downloads/vscode?locale=zh", 200)[0]["items"]
    assert len(vsix_records) == 1
    record = vsix_records[0]
    assert record["version"] == "0.2.156" and record["locale"] == "en"
    assert record["assets"][0]["filename"] == "vj-language-0.2.156.vsix"
    assert api.request("GET", record["assets"][0]["href"], 200)[0] == vsix_bytes
    assert not fixture.copies and not fixture.presigned_requests
    return path, asset_path, len(zero)


def exercise(vj, entry, work, password, hash_value, replacement_password, replacement_hash, fixture, oss_environment):
    db_path = work / "website.sqlite3"
    legacy_database(db_path)
    environment = {key: value for key, value in os.environ.items()
                   if not key.startswith(("WEBSITE_", "VJBLOG_"))}
    environment.update(oss_environment)
    env = dict(environment, WEBSITE_API_DB=str(db_path),
               WEBSITE_API_ADMIN_USERNAME=USERNAME, WEBSITE_API_ADMIN_PASSWORD_HASH=hash_value,
               WEBSITE_API_PORT=str(available_port()), WEBSITE_API_SECURE_COOKIE="0", WEBSITE_API_ORIGIN="")
    post = dict(slug="hello-vj", title="Hello, 问剑", summary="", status="draft",
                body="# Welcome\n\n**Markdown**\n\n<script>alert(1)</script>\n\n[bad](javascript:alert%281%29)")
    with server(vj, entry, work, env) as api:
        for path in ("/session", "/posts", "/releases", "/site/en", "/pages", "/assets", "/destinations", "/templates"):
            api.request("GET", ADMIN + path, 401)
        api.request("POST", ADMIN + "/posts", 401, post)
        api.request("POST", ADMIN + "/posts/preview", 401, post)
        api.request("POST", ADMIN + "/templates", 401, {"name": "Unauthorized", "bodySource": "# Private"})
        api.upload(ADMIN + "/assets", b"private", "private.txt", "text/plain", "media", 401)
        api.request("PUT", ADMIN + "/site/en", 401, {})
        api.request("POST", ADMIN + "/login", 400, ["not", "an", "object"])
        api.request("POST", ADMIN + "/login", 401, {"username": USERNAME, "password": "incorrect"})
        api.request("POST", ADMIN + "/login", 403,
                    {"username": USERNAME, "password": password}, {"Sec-Fetch-Site": "same-site"})
        credentials = {"username": USERNAME, "password": password}
        api.request("POST", ADMIN + "/login", 403, credentials, {"Origin": "http://other.test"})
        api.request("POST", ADMIN + "/login", 400, credentials, {"Content-Type": "text/plain"})
        origin = f"http://127.0.0.1:{api.port}"
        api.login(password, origin=origin)
        assert api.request("GET", ADMIN + "/assets", 200)[0]["maxUploadMiB"] == 4096
        assert api.request("GET", ADMIN + "/assets/policy", 200)[0]["maxUploadMiB"] == 4096
        api.request("POST", ADMIN + "/templates", 400, {"name": "", "bodySource": "# Empty name"})
        template, _ = api.request("POST", ADMIN + "/templates", 201, {
            "name": "Reusable article intro", "bodySource": "## Background\n\nShared text.",
        })
        template_path = ADMIN + f'/templates/{template["id"]}'
        assert api.request("GET", ADMIN + "/templates", 200)[0] == {"items": [template]}
        api.request("POST", ADMIN + "/templates", 409, {"name": "reusable ARTICLE intro", "bodySource": "# Duplicate"})
        edited_template, _ = api.request("PUT", template_path, 200, {
            "name": "Reusable article intro", "bodySource": "## Context\n\nUpdated shared text.",
            "expectedName": template["name"], "expectedBodySource": template["bodySource"],
        })
        api.request("PUT", template_path, 409, {
            "name": "Stale edit", "bodySource": "# Stale", "expectedName": template["name"],
            "expectedBodySource": template["bodySource"],
        })
        api.request("DELETE", template_path, 409, {
            "expectedName": template["name"], "expectedBodySource": template["bodySource"],
        })
        api.request("DELETE", template_path, 204, {
            "expectedName": edited_template["name"], "expectedBodySource": edited_template["bodySource"],
        })
        assert api.request("GET", ADMIN + "/templates", 200)[0] == {"items": []}
        api.request("POST", ADMIN + "/posts", 400, dict(post, slug="wrong--slug"))
        api.request("POST", ADMIN + "/posts", 400, dict(post, summary=None))
        api.request("POST", ADMIN + "/releases", 400, post)
        for body in [None, "  ", "a" * 100001]:
            api.request("POST", ADMIN + "/posts/preview", 400, {"body": body})
        preview, _ = api.request("POST", ADMIN + "/posts/preview", 200, {"body": post["body"]})
        assert api.request("GET", ADMIN + "/posts", 200)[0] == {"items": []}
        created, _ = api.request("POST", ADMIN + "/posts", 201, post)
        assert created["publishedAt"] is None and created["body"] == post["body"]
        post_path = ADMIN + "/posts/" + created["id"]
        assert api.request("GET", post_path, 200)[0] == created
        summary = {key: value for key, value in created.items() if key != "body"}
        assert api.request("GET", ADMIN + "/posts", 200)[0] == {"items": [summary]}
        assert api.request("GET", PUBLIC + "/posts", 200)[0] == {"items": []}
        api.request("GET", PUBLIC + "/posts/hello-vj", 404)
        api.request("POST", ADMIN + "/posts", 409, post)
        second, _ = api.request("POST", ADMIN + "/posts", 201, dict(post, slug="second"))
        api.request("PUT", ADMIN + "/posts/" + second["id"], 409, post)
        api.request("PUT", ADMIN + "/posts/missing", 404, post)
        api.request("PUT", post_path, 403, dict(post, status="published"),
                    {"Origin": "http://other.test"})
        api.request("PUT", post_path, 400, dict(post, status="published"),
                    {"Content-Type": "text/plain"})
        published, _ = api.request("PUT", post_path, 200, dict(post, status="published"))
        assert published["publishedAt"] and published["status"] == "published"
        detail, _ = api.request("GET", PUBLIC + "/posts/hello-vj", 200)
        assert preview == {"bodyHtml": detail["bodyHtml"]}
        assert "<h1" in detail["bodyHtml"] and "<strong>Markdown</strong>" in detail["bodyHtml"], detail
        assert "body" not in detail and "<script" not in detail["bodyHtml"] and "javascript:" not in detail["bodyHtml"]
        listing = api.request("GET", PUBLIC + "/posts", 200)[0]["items"]
        assert len(listing) == 1 and listing[0]["id"] == created["id"]
        assert "body" not in listing[0] and "bodyHtml" not in listing[0]
        changed, _ = api.request("PUT", post_path, 200, dict(post, status="published", title="Edited"))
        assert changed["publishedAt"] == published["publishedAt"] and changed["title"] == "Edited"
        assert api.request("GET", PUBLIC + "/posts/hello-vj?locale=zh", 200)[0]["locale"] == "en"
        exercise_cms(api)
        release_path, asset_path, transferred = exercise_releases(api, fixture, env["SSL_CERT_FILE"])
        original_cookie = api.cookie
        with sqlite3.connect(db_path) as database:
            stored = database.execute("SELECT kind, slug, status FROM publications ORDER BY kind, slug").fetchall()
            assert stored == [("post", "hello-vj", "published"), ("post", "second", "draft")], stored
            assert database.execute("SELECT status FROM website_releases WHERE slug = 'fixture-candidate'").fetchone() == ("withdrawn",)
            assert database.execute("SELECT count(*) FROM website_asset_cleanup WHERE after_seconds <= ?", (int(time.time()),)).fetchone() == (0,)

    env.update(WEBSITE_MAX_UPLOAD_MB="1", WEBSITE_MAX_REQUEST_BODY_MB="2")
    if entry != ENTRY:
        env["WEBSITE_OSS_SIGN_EXPIRES"] = "600"
    env["WEBSITE_OSS_PUBLIC_ORIGIN"] = "https://oss.example.test"
    env["WEBSITE_API_SECURE_COOKIE"] = "1"
    env["WEBSITE_API_ORIGIN"] = "https://website.example.test"
    with server(vj, entry, work, env) as api:
        api.cookie = original_cookie
        api.request("GET", ADMIN + "/session", 200)
        assert api.request("GET", post_path, 200)[0] == changed
        assert api.request("GET", ADMIN + "/site/zh", 200)[0]["siteName"] == "问剑站点"
        for locale in ["en", "zh"]:
            page, _ = api.request("GET", PUBLIC + f"/pages/home/{locale}", 200)
            assert page["hero"]["title"] == f"Changed {locale}"
            resolved = [act for act in page["hero"]["actions"] if act["id"] == "fixtureReview"][0]
            assert resolved["href"] == "https://example.test/two" and resolved["newTab"] is False
        draft, _ = api.request("PUT", post_path, 200, post)
        assert draft["publishedAt"] is None
        api.request("GET", PUBLIC + "/posts/hello-vj", 404)
        assert api.request("GET", release_path, 200)[0]["status"] == "withdrawn"
        api.request("GET", PUBLIC + "/releases/fixture-candidate", 404)
        api.request("GET", asset_path, 404)
        assert api.request("GET", ADMIN + "/assets", 200)[0]["maxUploadMiB"] == 1
        assert api.request("GET", ADMIN + "/assets/policy", 200)[0]["maxUploadMiB"] == 1
        api.upload(ADMIN + "/assets", b"z" * 1048577, "big.txt", "text/plain", "media", 400)
        extension = api.request("GET", PUBLIC + "/downloads/vscode", 200)[0]["items"][0]["assets"][0]
        for method in ("GET", "HEAD"):
            _, headers = api.request(method, extension["href"], 307)
            assert headers["cache-control"] == "private, no-store"
            location = urlsplit(headers["location"])
            assert location.scheme == "https" and location.netloc == "oss.example.test"
            assert location.path.startswith("/" + env["WEBSITE_OSS_PREFIX"] + "/objects/")
            query = parse_qs(location.query)
            assert query["x-oss-expires"] == [env.get("WEBSITE_OSS_SIGN_EXPIRES", "1800")]
            assert query["response-content-disposition"] == [f'attachment; filename="{extension["filename"]}"']
            canonical = location._replace(path="/" + env["WEBSITE_OSS_BUCKET"] + location.path)
            assert check_presign(SimpleNamespace(command=method, headers={}), canonical, bool(env.get("WEBSITE_OSS_ROLE_ARN")))
        api.request("POST", ADMIN + "/logout", 403, extra={"Origin": origin})
        api.request("GET", ADMIN + "/session", 200)
        _, logout_headers = api.request("POST", ADMIN + "/logout", 204,
                                        extra={"Origin": env["WEBSITE_API_ORIGIN"]})
        expired_cookie = logout_headers["set-cookie"]
        assert expired_cookie.startswith("vj_website_session=;"), expired_cookie
        for attribute in ("Path=/api/admin;", "HttpOnly", "SameSite=Strict", "Max-Age=0", "; Secure"):
            assert attribute in expired_cookie, expired_cookie
        api.request("GET", ADMIN + "/session", 401)
        with sqlite3.connect(db_path) as database:
            assert database.execute("SELECT count(*) FROM admin_sessions").fetchone() == (0,)
        api.login(password, secure=True, origin=env["WEBSITE_API_ORIGIN"])
        new_cookie = api.cookie
        with sqlite3.connect(db_path) as database:
            database.execute("UPDATE admin_sessions SET expires_at = 0")
        api.request("GET", ADMIN + "/session", 401)
        api.login(password, secure=True, origin=env["WEBSITE_API_ORIGIN"])
        assert api.cookie != new_cookie
        new_cookie = api.cookie

    env["WEBSITE_API_ADMIN_PASSWORD_HASH"] = replacement_hash
    with server(vj, entry, work, env) as api:
        api.cookie = new_cookie
        api.request("GET", ADMIN + "/session", 401)
        api.request("POST", ADMIN + "/login", 401, {"username": USERNAME, "password": password})
        assert api.request("GET", PUBLIC + "/site/zh", 200)[0]["siteName"] == "问剑站点"
        api.login(replacement_password, secure=True, origin=env["WEBSITE_API_ORIGIN"])
        for _ in range(6):
            api.request("POST", ADMIN + "/login", 401, {"username": USERNAME, "password": password})
        _, headers = api.request("POST", ADMIN + "/login", 429,
                                 {"username": USERNAME, "password": password})
        assert 0 < int(headers["retry-after"]) <= 60
        identity, _ = api.request("POST", ADMIN + "/login", 200,
                                  {"username": USERNAME, "password": replacement_password},
                                  {"X-Real-IP": "192.0.2.1"})
        assert identity == {"id": "admin", "username": USERNAME}
    return transferred


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vj", type=Path)
    args = parser.parse_args()
    vj = str(args.vj.resolve())
    password = secrets.token_urlsafe(24)
    hash_value = password_hash(password)
    replacement_password = secrets.token_urlsafe(24)
    replacement_hash = password_hash(replacement_password)
    with tempfile.TemporaryDirectory(prefix="vj-website-api-") as directory:
        root = Path(directory)
        program = root / "website.vjp"
        subprocess.run([vj, "build", "--no-env", str(ENTRY), "--emit", "program", "-o", str(program)],
                       cwd=ENTRY.parents[2], check=True, timeout=90)
        for name, entry in (("source", ENTRY), ("program", program)):
            work = root / name
            work.mkdir()
            with endpoint(work, expect_role=name == "program") as (fixture, environment):
                try:
                    transferred = exercise(vj, entry, work, password, hash_value, replacement_password,
                                           replacement_hash, fixture, environment)
                except BaseException:
                    print(f"Fixture requests: {fixture.requests}")
                    raise
                assert fixture.assumed_roles == (1 if name == "program" else 0)
            print(f"{name}: auth, posts, 22 localized pages, site, releases, OSS, restart passed ({transferred:,} direct bytes)")


if __name__ == "__main__":
    main()
