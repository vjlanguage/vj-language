"""Loopback TLS OSS protocol fixture for server-mediated private asset transfers."""
from contextlib import contextmanager
from hashlib import md5
import hmac
from http.client import HTTPSConnection
from http.server import ThreadingHTTPServer
import ipaddress
from pathlib import Path
import ssl
import sys
from threading import BrokenBarrierError, Lock, Thread
from urllib.parse import parse_qs, quote, unquote, urlsplit

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "vjblog/tests/integration"))
from oss_http_fixture import (  # noqa: E402
    ACCESS_KEY, ALGORITHM, BUCKET, OssRequest, PREFIX, REGION, ROLE, SECRET,
    TEMP_KEY, TEMP_SECRET, TEMP_TOKEN, check_signature, fixture_certificate,
    oss_digest, sorted_query,
)


def check_presign(request, url, expect_role):
    values = {name: items[0] for name, items in parse_qs(url.query).items()}
    date = values.get("x-oss-date", "")
    scope = f"{date[:8]}/{REGION}/oss/aliyun_v4_request"
    key, secret = (TEMP_KEY, TEMP_SECRET) if expect_role else (ACCESS_KEY, SECRET)
    token = TEMP_TOKEN if expect_role else ""
    if (not date or values.get("x-oss-credential") != f"{key}/{scope}"
            or values.get("x-oss-security-token", "") != token
            or values.get("x-oss-signature-version") != ALGORITHM):
        return False
    names = sorted(key.lower() for key in request.headers
                   if key.lower() in {"content-type", "content-md5"} or key.lower().startswith("x-oss-"))
    headers = "".join(f"{name}:{request.headers[name].strip()}\n" for name in names)
    unsigned = sorted_query("&".join(item for item in url.query.split("&") if not item.startswith("x-oss-signature=")))
    canonical = "\n".join((request.command, quote(unquote(url.path), safe="/"), unsigned,
                           headers, "", "UNSIGNED-PAYLOAD"))
    return hmac.compare_digest(values.get("x-oss-signature", ""), oss_digest(date, scope, secret, canonical))


def etag(data):
    return '"' + md5(data, usedforsecurity=False).hexdigest().upper() + '"'


class Request(OssRequest):
    def send_response(self, code, message=None):
        self.server.requests.append((self.command, urlsplit(self.path).path, code))
        super().send_response(code, message)
        if self.server.browser_origin and self.headers.get("Origin") == self.server.browser_origin:
            self.send_header("Access-Control-Allow-Origin", self.server.browser_origin)
            self.send_header("Vary", "Origin")

    def do_OPTIONS(self):
        headers = {item.strip().lower() for item in self.headers.get("Access-Control-Request-Headers", "").split(",") if item}
        if (not self.server.browser_origin or self.headers.get("Origin") != self.server.browser_origin
                or self.headers.get("Access-Control-Request-Method") != "PUT"
                or headers - {"content-type", "x-oss-object-acl"}):
            self.send_reply(403)
            return
        self.send_response(204)
        self.send_header("Access-Control-Allow-Methods", "PUT")
        self.send_header("Access-Control-Allow-Headers", "content-type, x-oss-object-acl")
        self.end_headers()

    def request_body(self):
        if self.headers.get("Transfer-Encoding", "").lower() == "chunked":
            chunks = []
            while True:
                size = int(self.rfile.readline().split(b";", 1)[0].strip(), 16)
                if size == 0:
                    while self.rfile.readline() not in (b"\r\n", b"\n", b""):
                        pass
                    return b"".join(chunks)
                chunks.append(self.rfile.read(size))
                self.rfile.read(2)
        return self.rfile.read(int(self.headers.get("Content-Length", "0")))

    def serve(self):
        url = urlsplit(self.path)
        presigned = "x-oss-signature=" in url.query
        if presigned:
            self.server.presigned_requests.append((self.command, url.path))
        checker = check_presign if presigned else check_signature
        if not checker(self, url, self.server.expect_role):
            self.server.rejected.append((self.command, url.path))
            self.send_error(403)
            return
        key = unquote(url.path)
        if not key.startswith(f"/{BUCKET}/{PREFIX}/"):
            self.send_error(404)
            return
        staging = key.startswith(f"/{BUCKET}/{PREFIX}/staging/")
        objects = self.server.objects
        if self.command == "PUT" and staging and presigned:
            mime = self.headers["Content-Type"]
            assert self.headers["x-oss-object-acl"] == "private"
            objects[key] = (self.request_body(), mime)
            self.send_reply(200)
        elif self.command == "PUT" and not staging and not presigned and "x-oss-copy-source" not in self.headers:
            data = self.request_body()
            mime = self.headers["Content-Type"]
            assert self.headers["x-oss-object-acl"] == "private"
            objects[key] = (data, mime)
            self.server.private_puts.append((key, data, self.headers["x-oss-object-acl"]))
            self.send_reply(200)
        elif self.command == "PUT" and not staging and not presigned:
            source = unquote(self.headers["x-oss-copy-source"])
            assert self.headers["x-oss-object-acl"] == "private"
            assert self.headers["x-oss-storage-class"] == "Standard"
            assert self.headers["x-oss-server-side-encryption"] == "AES256"
            if source not in objects:
                self.send_reply(404)
                return
            if self.server.replace_before_copy is not None:
                objects[source] = (self.server.replace_before_copy, objects[source][1])
                self.server.replace_before_copy = None
            data, mime = objects[source]
            if self.headers["x-oss-copy-source-if-match"].strip('"') != etag(data).strip('"'):
                self.send_reply(412)
                return
            pending = self.server.parallel_copy
            if pending is not None and pending[0] in key:
                try:
                    pending[1].wait(timeout=10)
                except BrokenBarrierError:
                    self.send_reply(500)
                    return
            objects[key] = (data, mime)
            self.server.copies.append((source, key))
            self.send_reply(200, f"<CopyObjectResult><ETag>{etag(data)}</ETag></CopyObjectResult>".encode())
        elif self.command == "DELETE" and not presigned:
            objects.pop(key, None)
            self.send_reply(204)
        elif self.command in {"GET", "HEAD"} and key in objects:
            data, mime = objects[key]
            disposition = parse_qs(url.query).get("response-content-disposition", [])
            self.send_response(200)
            self.send_header("content-type", mime)
            self.send_header("content-length", str(len(data)))
            self.send_header("etag", etag(data))
            self.send_header("x-oss-storage-class", "Standard")
            self.send_header("x-oss-server-side-encryption", "AES256")
            if disposition:
                self.send_header("content-disposition", disposition[0])
            self.end_headers()
            if self.command == "GET":
                self.wfile.write(data)
        else:
            self.send_reply(404)

    do_GET = do_HEAD = do_PUT = do_DELETE = serve


@contextmanager
def endpoint(directory, expect_role=False, *, browser_origin=None, bind_host="127.0.0.1", advertised_host="127.0.0.1", port=0):
    origin = ThreadingHTTPServer((bind_host, port), Request)
    origin.browser_origin = browser_origin
    origin.objects = {}
    origin.rejected = []
    origin.copies = []
    origin.private_puts = []
    origin.presigned_requests = []
    origin.requests = []
    origin.replace_before_copy = None
    origin.parallel_copy = None
    origin.expect_role = expect_role
    origin.assumed_roles = 0
    origin.assume_role_delay = 0
    origin.assume_role_lock = Lock()
    if advertised_host in {"127.0.0.1", "host.docker.internal", "localhost"}:
        cert, key = fixture_certificate(directory)
    else:
        try:
            ipaddress.ip_address(advertised_host)
        except ValueError:
            cert, key = fixture_certificate(directory, extra_dns_name=advertised_host)
        else:
            cert, key = fixture_certificate(directory, extra_ip=advertised_host)
    tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    tls.load_cert_chain(cert, key)
    origin.socket = tls.wrap_socket(origin.socket, server_side=True)
    thread = Thread(target=origin.serve_forever, daemon=True)
    thread.start()
    try:
        host = f"{advertised_host}:{origin.server_port}"
        environment = {
            "SSL_CERT_FILE": str(cert),
            "WEBSITE_OSS_ENDPOINT": f"https://{host}",
            "WEBSITE_OSS_BUCKET": BUCKET,
            "WEBSITE_OSS_PREFIX": PREFIX,
            "WEBSITE_OSS_REGION": REGION,
            "WEBSITE_OSS_ACCESS_KEY_ID": ACCESS_KEY,
            "WEBSITE_OSS_ACCESS_KEY_SECRET": SECRET,
            "WEBSITE_OSS_SCRATCH_DIR": str(directory / "scratch"),
        }
        if expect_role:
            environment.update(WEBSITE_OSS_ROLE_ARN=ROLE, WEBSITE_OSS_STS_ENDPOINT=f"https://{host}")
        yield origin, environment
    finally:
        origin.shutdown()
        origin.server_close()
        thread.join(timeout=10)


def upstream(method, url, status, certificate, data=None, headers=None):
    target = urlsplit(url)
    assert target.scheme == "https" and target.hostname == "127.0.0.1"
    tls = ssl.create_default_context(cafile=certificate)
    connection = HTTPSConnection(target.hostname, target.port, context=tls, timeout=40)
    try:
        connection.request(method, f"{target.path}?{target.query}", body=data, headers=headers or {})
        reply = connection.getresponse()
        result = reply.read()
        assert reply.status == status, (method, target.path, status, reply.status, result[:500])
        return result, dict(reply.getheaders())
    finally:
        connection.close()
