"""Exercise both release archives on Ubuntu 24.04 without Node.js or Go."""

import argparse
from base64 import b64decode
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing, contextmanager
import http.client
import json
from pathlib import Path
import shlex
import sqlite3
import ssl
import stat
import sys
import subprocess
import tarfile
import traceback
from tempfile import TemporaryDirectory
from threading import Barrier, Thread
from time import monotonic, sleep
from urllib.parse import parse_qs, urlsplit
from xml.etree import ElementTree

from oss_http_fixture import ACCESS_KEY, BUCKET, OssFixture, PREFIX, REGION, ROLE, SECRET, fixture_certificate

RUNTIME = "/release/runtime/bin/vj-run"
DIST = "/release/client/dist"
ORIGIN = "https://blog.example.test"
PUBLIC_MEDIA = "https://media.example.test"
MEDIA = "/api/v1/admin/media"
RUNTIME_ONLY = 'for program in vj vj-compiler vjc node nodejs npm go gofmt curl; do if command -v "$program"; then exit 1; fi; done; '
IMAGE = b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jK9sAAAAASUVORK5CYII=")


def release_command(entry, single):
    if single:
        return ("/release/vjblog", "serve" if entry == "api" else entry)
    return (RUNTIME, "--no-env", f"/release/.vjbuild/{entry}.vjp")


def docker(*arguments, capture=False, check=True):
    return subprocess.run(
        ["docker", *arguments], check=check, text=True,
        stdout=subprocess.PIPE if capture else None,
    ).stdout


def acceptance_image(base, architecture):
    with TemporaryDirectory(prefix="vjblog-ubuntu-image-") as directory:
        image_id = Path(directory) / "image-id"
        subprocess.run(
            ["docker", "build", "--provenance=false", "--iidfile", str(image_id), "--platform", f"linux/{architecture}",
             "--build-arg", f"BASE={base}", "-f", "-", directory],
            input="""ARG BASE=ubuntu:24.04
FROM ${BASE}
RUN apt-get update && apt-get install -y --no-install-recommends libcurl4t64 ca-certificates && rm -rf /var/lib/apt/lists/*
""", check=True, text=True,
        )
        return image_id.read_text().strip()


@contextmanager
def oss_fixture(tls_directory=None):
    with OssFixture(expect_role=tls_directory is not None) as server:
        if tls_directory is not None:
            cert, key = fixture_certificate(tls_directory)
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            context.load_cert_chain(cert, key)
            server.socket = context.wrap_socket(server.socket, server_side=True)
        thread = Thread(target=server.serve_forever)
        thread.start()
        try:
            yield server
        finally:
            server.shutdown()
            thread.join()


def seed(database):
    with sqlite3.connect(database) as connection:
        connection.execute(
            "INSERT OR REPLACE INTO media_plugin_settings "
            "(id, local_enabled, oss_enabled, default_provider) VALUES (1, 1, 0, 'local')"
        )
        connection.execute(
            "INSERT INTO permalink_redirects(path,kind,content_id) "
            "SELECT '/old-fixture', 'post', id FROM posts WHERE slug='hello-vjblog'"
        )
        return connection.execute(
            "INSERT INTO posts(title,slug,status,is_private) "
            "VALUES('Private fixture','private-fixture','draft',1) RETURNING id"
        ).fetchone()[0]


def check_scheduled_worker(setup, environment, gateway, image, database, fixture, single):
    orphan = "orphan-fixture.png"
    object_key = f"/{BUCKET}/{PREFIX}/{orphan}"
    fixture.objects[object_key] = (IMAGE, "image/png")
    with sqlite3.connect(database) as connection:
        connection.execute(
            "INSERT INTO posts(title,slug,status,published_at) "
            "VALUES('Due fixture','due-fixture','scheduled','2000-01-01 00:00:00')"
        )
        connection.execute("INSERT INTO media_upload_reservations VALUES (?, 0)", (orphan,))
    docker(
        "run", "--rm", *setup, *environment, *gateway, image,
        *release_command("worker", single),
    )
    with sqlite3.connect(database) as connection:
        assert connection.execute("SELECT status FROM posts WHERE slug = 'due-fixture'").fetchone() == ("published",)
        assert connection.execute("SELECT status FROM posts WHERE slug = 'scheduled-example'").fetchone() == ("scheduled",)
        assert connection.execute("SELECT 1 FROM media_upload_reservations WHERE object_key=?", (orphan,)).fetchone() is None
    assert object_key not in fixture.objects and not fixture.rejected, fixture.rejected


def request(port, path, method="GET", body=None, headers=None):
    with closing(http.client.HTTPConnection("127.0.0.1", port, timeout=12)) as connection:
        connection.request(method, path, body, headers or {})
        response = connection.getresponse()
        return response.status, dict((name.lower(), value) for name, value in response.getheaders()), response.read()


def ready(port):
    deadline = monotonic() + 30
    while monotonic() < deadline:
        try:
            if request(port, "/health")[0] == 200:
                return
        except (OSError, http.client.HTTPException):
            pass
        sleep(0.1)
    raise AssertionError("VJ Blog did not become ready")


def expect(port, path, status, **options):
    actual, headers, body = request(port, path, **options)
    assert status == actual, (path, status, actual, body[:500])
    return headers, body


def check_web(port, frontend):
    ready(port)
    for path in ("/health", "/api/navigation"):
        _, body = expect(port, path, 200)
        assert isinstance(json.loads(body), dict), path
    for path in ("/rss.xml", "/sitemap.xml"):
        _, body = expect(port, path, 200)
        assert ElementTree.fromstring(body).tag
    headers, index = expect(port, "/", 200)
    assert headers["content-type"].startswith("text/html") and b'<div id="root">' in index
    assets = frontend / "assets"
    assert any(assets.glob("*.js")) and any(assets.glob("*.css"))
    for asset in sorted(assets.iterdir()):
        path = "/assets/" + asset.name
        headers, body = expect(port, path, 200)
        assert body == asset.read_bytes(), path
        if asset.suffix == ".css":
            assert headers["content-type"].startswith("text/css"), headers
        elif asset.suffix == ".js":
            assert headers["content-type"].split(";", 1)[0] in {"text/javascript", "application/javascript"}, headers
    headers, body = expect(port, "/media/uploads/local-fixture.png", 200)
    assert body == IMAGE and headers["content-type"] == "image/png"
    _, article = expect(port, "/posts/hello-vjblog", 200)
    assert b'<meta property="og:title" content="Hello VJ Blog"' in article
    assert f'<link rel="canonical" href="{ORIGIN}/posts/hello-vjblog"'.encode() in article
    _, session_body = expect(port, "/api/engagement/session", 201, method="POST",
                             body=b"{}", headers={"Content-Type": "application/json"})
    visitor = json.loads(session_body)["visitor_token"]
    _, detail_body = expect(port, "/api/posts/hello-vjblog", 200)
    detail = json.loads(detail_body)["post"]
    assert detail["views"] == "0" and detail["likes"] == "0", detail
    interaction_headers = {"Content-Type": "application/json"}
    def engage(action, slug="hello-vjblog"):
        return expect(port, f"/api/posts/{slug}/engagement", 200, method="POST",
                      body=json.dumps({"action": action, "visitor_token": visitor}).encode(),
                      headers=interaction_headers)[1]
    assert json.loads(engage("view"))["views"] == "1"
    assert json.loads(engage("view"))["views"] == "1"
    assert json.loads(engage("like"))["likes"] == "1"
    assert json.loads(engage("like"))["likes"] == "1"
    assert json.loads(engage("unlike"))["likes"] == "0"
    assert expect(port, "/api/posts/private-fixture/engagement", 404, method="POST",
                  body=json.dumps({"action": "like", "visitor_token": visitor}).encode(),
                  headers=interaction_headers)[1]
    for path in ("/api/posts?page=1", "/api/feed"):
        _, listing_body = expect(port, path, 200)
        listed = json.loads(listing_body)
        if path == "/api/feed":
            listed = {"items": listed["items"]}
        item = next(item for item in listed["items"] if item["slug"] == "hello-vjblog")
        assert item["views"] == "1" and item["likes"] == "0", (path, item)
    expect(port, "/posts/no-such-post", 404)
    expect(port, "/posts/hello-vjblog?body_page=999", 404)
    expect(port, "/assets/no-such-file.js", 404)
    for path in ("/api/no-such-route", "/api/health"):
        _, missing = expect(port, path, 404)
        assert json.loads(missing)["error"] == "not_found"
    _, rejected = expect(port, "/api/metadata", 405, method="POST")
    assert json.loads(rejected)["error"] == "method_not_allowed"
    expect(port, "/admin/login", 200)
    headers, _ = expect(port, "/old-fixture?example=1", 301)
    assert headers["location"] == "/posts/hello-vjblog?example=1"
    _, missing_head = expect(port, "/posts/no-such-post", 404, method="HEAD")
    assert missing_head == b""


def check_tls_forwarding(container):
    script = (
        'exec 3<>/dev/tcp/127.0.0.1/3101; '
        'printf "GET /health HTTP/1.1\\r\\nHost: %s\\r\\n%sConnection: close\\r\\n\\r\\n" "$1" "$2" >&3; '
        'cat <&3'
    )
    host = urlsplit(ORIGIN).netloc
    for header, status in (("X-Forwarded-Proto: https\r\n", "200"), ("", "400")):
        result = docker("exec", container, "timeout", "5", "bash", "-ec", script, "vjblog", host, header, capture=True)
        assert result.splitlines()[0].split()[:2] == ["HTTP/1.1", status], (status, result[:500])


def upload(port, path, auth):
    data = (
        b'--fixture\r\nContent-Disposition: form-data; name="file"; filename="smoke.png"\r\n'
        b"Content-Type: image/png\r\n\r\n" + IMAGE + b"\r\n--fixture--\r\n"
    )
    _, body = expect(port, path, 201, method="POST", body=data, headers={
        **auth, "Content-Type": "multipart/form-data; boundary=fixture",
    })
    return json.loads(body)


def browser_session(port):
    browser_headers = {
        "Host": "127.0.0.1", "Origin": "https://127.0.0.1", "X-VJBlog-Auth": "browser",
        "X-Forwarded-Proto": "https", "Content-Type": "application/json",
    }
    headers, body = expect(
        port, "/api/auth/login", 200, method="POST", headers=browser_headers,
        body=b'{"username":"admin","password":"admin"}',
    )
    assert "refresh_token" not in json.loads(body)
    cookie = headers["set-cookie"]
    assert "HttpOnly" in cookie and "Secure" in cookie and "SameSite=Strict" in cookie
    _, body = expect(
        port, "/api/auth/restore", 200, method="POST",
        headers={**browser_headers, "Cookie": cookie.split(";", 1)[0]}, body=b"{}",
    )
    return {"Authorization": "Bearer " + json.loads(body)["access_token"]}


def check_sts_single_refresh(container, ports, fixture, cache, path, certificate):
    style_path = path + "?style=vjblog-cover-1280"
    client_count = 8

    def styled_url(port, start):
        if start is not None:
            start.wait(timeout=5)
        headers, _ = expect(port, style_path, 307)
        return urlsplit(headers["location"])

    for state in ("cold", "expired"):
        before = fixture.assumed_roles
        if state == "cold":
            docker("exec", container, "rm", "/state/.oss-media-requests/.credential.json")
        else:
            data = json.loads(cache.read_text())
            data["credentials"]["Expiration"] = "2000-01-01T00:00:00Z"
            docker("exec", container, "sh", "-ec", 'printf "%s" "$1" > /state/.oss-media-requests/.credential.json',
                   "expire-sts", json.dumps(data))

        start = Barrier(client_count)
        # Keep the first successful STS request open while both API processes
        # receive the rest of the concurrent requests.
        fixture.assume_role_delay = 0.75
        try:
            with ThreadPoolExecutor(max_workers=client_count) as clients:
                futures = [clients.submit(styled_url, ports[index % len(ports)], start)
                           for index in range(client_count)]
        finally:
            fixture.assume_role_delay = 0.0
        assert fixture.assumed_roles == before + 1, (state, before, fixture.assumed_roles)
        urls = [future.result() for future in futures]
        context = ssl.create_default_context(cafile=str(certificate))
        for url in urls:
            assert url.scheme + "://" + url.netloc == PUBLIC_MEDIA, url
            with closing(http.client.HTTPSConnection("localhost", fixture.server_port, timeout=12,
                                                     context=context)) as connection:
                connection.request("GET", url.path + "?" + url.query)
                response = connection.getresponse()
                assert response.status == 200 and response.read() == IMAGE, (state, response.status)
        assert stat.S_IMODE(cache.stat().st_mode) == 0o600
        for port in ports:
            styled_url(port, None)
        assert fixture.assumed_roles == before + 1, (state, before, fixture.assumed_roles)
        print(f"PASS {state} STS cache, {client_count} concurrent requests across two VJ processes, one AssumeRole",
              flush=True)


def check_media(port, fixture, private_post, certificate):
    auth = browser_session(port)
    settings_path = "/api/v1/admin/plugins"
    _, body = expect(port, settings_path, 200, headers=auth)
    settings = json.loads(body)
    assert settings["default_media_storage"] == "local"
    oss = next(item for item in settings["items"] if item["id"] == "oss")
    assert not oss["enabled"], oss
    expect(port, "/api/v1/admin/plugins/oss/test", 200, method="POST", headers=auth, body=b"")
    _, body = expect(
        port, settings_path, 200, method="PATCH",
        headers={**auth, "Content-Type": "application/json"},
        body=b'{"local_enabled":true,"oss_enabled":true,"default_media_storage":"oss"}',
    )
    assert json.loads(body)["default_media_storage"] == "oss"
    assert not fixture.objects
    item, = upload(port, MEDIA, auth)["media"]
    path = item["storage_path"]
    assert path.startswith("/media/oss/"), item
    prefix = f"/{BUCKET}/{PREFIX}/"
    object_key = prefix + path.removeprefix("/media/oss/")
    assert fixture.objects.get(object_key) == (IMAGE, "image/png"), fixture.rejected
    headers, _ = expect(port, path + "?style=vjblog-cover-1280", 307)
    location = urlsplit(headers["location"])
    assert location.scheme + "://" + location.netloc == PUBLIC_MEDIA, location
    assert parse_qs(location.query)["x-oss-process"] == ["style/vjblog-cover-1280"], location
    with closing(http.client.HTTPSConnection(
        "localhost", fixture.server_port, timeout=12,
        context=ssl.create_default_context(cafile=str(certificate)),
    )) as connection:
        connection.request("GET", location.path + "?" + location.query)
        response = connection.getresponse()
        assert response.status == 200 and response.read() == IMAGE, (location.path, response.status, fixture.rejected)
    expect(port, f"{MEDIA}/{item['id']}", 200, method="DELETE", headers=auth)
    expect(port, path, 404)
    expect(port, "/api/v1/admin/oss-cleanup", 200, method="POST", headers=auth, body=b"")
    assert object_key not in fixture.objects

    private = upload(port, f"/api/v1/admin/private-attachments/post/{private_post}", auth)
    status, headers, body = request(port, private["storage_path"])
    assert status in (401, 404) and not body.startswith(IMAGE), (status, headers)
    headers, body = expect(port, private["storage_path"], 200, headers=auth)
    assert body == IMAGE and headers["content-type"] == "image/png"
    assert headers["cache-control"] == "private, no-store"
    headers, body = expect(port, private["storage_path"], 200, method="HEAD", headers=auth)
    assert body == b"" and int(headers["content-length"]) == len(IMAGE)
    assert not fixture.rejected, fixture.rejected
    assert fixture.assumed_roles > 0


def published_port(container, internal):
    return int(docker("port", container, f"{internal}/tcp", capture=True).strip().rsplit(":", 1)[1])


def start_peer(container, single):
    docker("exec", "-d", "-e", "VJBLOG_PORT=3102", container, "sh", "-ec",
           "umask 077; exec " + shlex.join(release_command("api", single)))
    port = published_port(container, 3102)
    ready(port)
    return port


@contextmanager
def application(setup, env, gateway, image, *, single=False, peer=False):
    ports = ["-p", "127.0.0.1::3101"]
    if peer:
        ports += ["-p", "127.0.0.1::3102"]
    container = docker(
        "run", "--rm", "-d", *setup, *env, *gateway, *ports, image,
        "sh", "-ec", RUNTIME_ONLY + "umask 077; exec " + shlex.join(release_command("api", single)), capture=True,
    ).strip()
    try:
        port = published_port(container, 3101)
        ready(port)
        yield port, container
    except BaseException:
        docker("logs", container, check=False)
        raise
    finally:
        docker("stop", "-t", "5", container, check=False, capture=True)


def extract(archive, directory):
    with tarfile.open(archive, "r:gz") as bundle:
        bundle.extractall(directory, filter="data")


def trial(architecture, arch_archive, image, embedded_frontend=None):
    with TemporaryDirectory(prefix=f"vjblog-{architecture}-") as directory:
        work = Path(directory)
        with oss_fixture(work) as fixture:
            trial_with_fixture(architecture, arch_archive, image, work, fixture, embedded_frontend)


def trial_with_fixture(architecture, arch_archive, image, work, fixture, embedded_frontend):
    extract(arch_archive, work)
    release = work / "vjblog"
    if embedded_frontend is not None:
        assert (work / "DEPLOYMENT.md").is_file()
    state = work / "state"
    state.mkdir()
    assert (release / "ARCHITECTURE").read_text().strip() == architecture
    single = embedded_frontend is not None
    if single:
        assert {path.name for path in release.iterdir()} == {"vjblog", "deploy", "ARCHITECTURE", "LICENSE"}
        assert (release / "vjblog").stat().st_mode & stat.S_IXUSR
        assert not list(release.rglob("*.vjp"))
        frontend = embedded_frontend
    else:
        assert sorted(p.name for p in (release / "runtime/bin").iterdir()) == ["vj-run"]
        assert {path.name for path in (release / ".vjbuild").iterdir()} == {
            "api.vjp", "migrate.vjp", "worker.vjp",
        }
        frontend = release / "client/dist"
    assert not list(release.rglob("node_modules"))
    assert not list(release.rglob("*.mjs"))
    assert not list(release.rglob("*.vj"))
    setup = [
        "--platform", f"linux/{architecture}",
        "--user", f"{work.stat().st_uid}:{work.stat().st_gid}",
        "-v", f"{release}:/release:ro", "-v", f"{state}:/state",
        "-v", f"{work / 'cert.pem'}:/trial-oss-cert.pem:ro",
        "-w", "/release",
    ]
    environment = {
        "VJBLOG_ROOT": "/state", "VJ_ENV": "production",
        # RFC 8032 Ed25519 test vector 1, used only by this isolated fixture.
        "VJBLOG_JWT_PRIVATE_KEY_HEX": (
            "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60"
            "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a"
        ),
        "VJBLOG_JWT_PUBLIC_KEY_HEX": "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
        "SSL_CERT_FILE": "/trial-oss-cert.pem",
        "VJBLOG_PUBLIC_ORIGIN": ORIGIN,
        "VJBLOG_OSS_REGION": f"oss-{REGION}", "VJBLOG_OSS_BUCKET": BUCKET,
        "VJBLOG_OSS_PREFIX": PREFIX, "VJBLOG_OSS_PUBLIC_ORIGIN": PUBLIC_MEDIA,
        "VJBLOG_OSS_ENDPOINT": f"https://host.docker.internal:{fixture.server_port}",
        "VJBLOG_OSS_ACCESS_KEY_ID": ACCESS_KEY, "VJBLOG_OSS_ACCESS_KEY_SECRET": SECRET,
        "VJBLOG_OSS_ROLE_ARN": ROLE,
        "VJBLOG_OSS_STS_ENDPOINT": f"https://host.docker.internal:{fixture.server_port}",
    }
    if not single:
        environment.update(VJBLOG_CLIENT_DIST=DIST,
                           VJBLOG_OSS_IMAGE_STYLES_FILE="/release/config/oss-image-styles.json")
    env = [argument for key, value in environment.items() for argument in ("-e", f"{key}={value}")]
    if single:
        cli = ("run", "--rm", "--network", "none", *setup, *env, image, "/release/vjblog")
        assert "[serve | migrate | worker]" in docker(*cli, "--help", capture=True)
    docker(
        "run", "--rm", "--network", "none", *setup, *env, "-e", "VJ_ENV=development", image, "sh", "-ec",
        RUNTIME_ONLY + 'test "$(dpkg --print-architecture)" = "$1"; '
        "umask 077; exec " + shlex.join(release_command("migrate", single)), "vjblog", architecture,
    )
    database = state / "data/vjblog.db"
    private_post = seed(database)
    docker(
        "run", "--rm", "--network", "none", *setup, *env, image,
        *release_command("migrate", single),
    )
    gateway = ["--add-host", "host.docker.internal:host-gateway"] if sys.platform == "linux" else []
    untrusted_state = work / "untrusted-state"
    (untrusted_state / "data").mkdir(parents=True)
    with closing(sqlite3.connect(database)) as source, closing(
        sqlite3.connect(untrusted_state / "data/vjblog.db")
    ) as destination:
        source.backup(destination)
    untrusted = [*env, "-e", "VJBLOG_ROOT=/untrusted-state",
                 "-e", "SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt"]
    untrusted_setup = [*setup, "-v", f"{untrusted_state}:/untrusted-state"]
    with application(untrusted_setup, untrusted, gateway, image, single=single) as (port, _):
        auth = browser_session(port)
        expect(port, "/api/v1/admin/plugins/oss/test", 503, method="POST", headers=auth, body=b"")
        assert fixture.assumed_roles == 0 and not fixture.objects and not fixture.rejected

    check_scheduled_worker(setup, env, gateway, image, database, fixture, single)
    cache = state / ".oss-media-requests/.credential.json"
    assert stat.S_IMODE(cache.stat().st_mode) == 0o600
    issued = fixture.assumed_roles
    assert issued > 0
    uploads = state / "media/uploads"
    uploads.mkdir(parents=True, exist_ok=True)
    (uploads / "local-fixture.png").write_bytes(IMAGE)
    with application(setup, env, gateway, image, single=single, peer=True) as (port, container):
        check_web(port, frontend)
        check_tls_forwarding(container)
        check_media(port, fixture, private_post, work / "cert.pem")
        assert fixture.assumed_roles == issued, "The API did not reuse the worker STS credentials"
        auth = browser_session(port)
        item, = upload(port, MEDIA, auth)["media"]
        peer_port = start_peer(container, single)
        check_sts_single_refresh(container, (port, peer_port), fixture, cache, item["storage_path"], work / "cert.pem")
    layout = "single ELF" if single else "vj-run with checked programs"
    print(f"PASS linux/{architecture} {layout} deployment without Node or Go, native web/API, STS, OSS and private media", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("handoff", type=Path)
    parser.add_argument("--image", default="ubuntu:24.04")
    parser.add_argument("--embedded-frontend", type=Path)
    args = parser.parse_args()
    if args.embedded_frontend is not None:
        trial("amd64", args.handoff, acceptance_image(args.image, "amd64"), args.embedded_frontend)
        return False
    with TemporaryDirectory(prefix="vjblog-handoff-") as directory:
        extract(args.handoff, directory)
        handoff = Path(directory)
        assert (handoff / "DEPLOYMENT.md").is_file()
        failed = False
        for architecture in ("amd64", "arm64"):
            try:
                trial(architecture, handoff / f"linux-{architecture}.tar.gz", acceptance_image(args.image, architecture))
            except Exception:
                print(f"FAIL linux/{architecture}", flush=True)
                traceback.print_exc()
                failed = True
        return failed


if __name__ == "__main__":
    raise SystemExit(main())
