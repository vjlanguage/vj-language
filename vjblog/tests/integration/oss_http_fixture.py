"""An in-memory OSS origin for the native VJ Blog release check."""

from datetime import datetime, timedelta, timezone
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import hmac
import json
import subprocess
from threading import Lock
from time import sleep
from urllib.parse import parse_qs, quote, unquote, urlsplit

ACCESS_KEY = "vjblog-release-fixture"
SECRET = "vjblog-release-fixture-secret"
REGION = "cn-hangzhou"
BUCKET = "vjblog-fixture"
PREFIX = "release-smoke"
ALGORITHM = "OSS4-HMAC-SHA256"


ROLE = "acs:ram::1234567890123456:role/vjblog-fixture"
TEMP_KEY = "sts-vjblog-release-fixture"
TEMP_SECRET = "sts-vjblog-release-fixture-secret"
TEMP_TOKEN = "sts-vjblog-release-fixture-token"
ACS_ALGORITHM = "ACS3-HMAC-SHA256"
ACS_HEADERS = "host;x-acs-action;x-acs-content-sha256;x-acs-date;x-acs-signature-nonce;x-acs-version"


def authorization(value, expected):
    algorithm, _, fields = value.partition(" ")
    return dict(field.strip().split("=", 1) for field in fields.split(",") if "=" in field) if algorithm == expected else {}


def sorted_query(query):
    return "&".join(sorted(query.replace("+", "%20").split("&")))


def oss_digest(date, scope, secret, canonical):
    message = "\n".join((ALGORITHM, date, scope, sha256(canonical.encode()).hexdigest()))
    key = ("aliyun_v4" + secret).encode()
    for part in scope.split("/"):
        key = hmac.digest(key, part.encode(), "sha256")
    return hmac.new(key, message.encode(), "sha256").hexdigest()


def check_signature(request, url, expect_role):
    fields = authorization(request.headers.get("Authorization", ""), ALGORITHM)
    date = request.headers.get("x-oss-date", "")
    scope = f"{date[:8]}/{REGION}/oss/aliyun_v4_request"
    key, secret = (TEMP_KEY, TEMP_SECRET) if expect_role else (ACCESS_KEY, SECRET)
    token = TEMP_TOKEN if expect_role else ""
    if not date or fields.get("Credential") != f"{key}/{scope}" or request.headers.get("x-oss-security-token", "") != token:
        return False
    extra = fields.get("AdditionalHeaders", "")
    signed = {
        name.lower() for name in request.headers
        if name.lower().startswith("x-oss-")
        or name.lower() in {"content-type", "content-md5", *extra.split(";")}
    }
    headers = "".join(
        name + ":" + ",".join(value.strip() for value in request.headers.get_all(name)) + "\n"
        for name in sorted(signed)
    )
    canonical = "\n".join((
        request.command, quote(unquote(url.path), safe="/"),
        sorted_query(url.query), headers, extra, request.headers.get("x-oss-content-sha256", "UNSIGNED-PAYLOAD"),
    ))
    return hmac.compare_digest(fields.get("Signature", ""), oss_digest(date, scope, secret, canonical))


def check_presign(request, url, expect_role):
    values = {name: items[0] for name, items in parse_qs(url.query).items()}
    date = values.get("x-oss-date", "")
    scope = f"{date[:8]}/{REGION}/oss/aliyun_v4_request"
    key, secret = (TEMP_KEY, TEMP_SECRET) if expect_role else (ACCESS_KEY, SECRET)
    token = TEMP_TOKEN if expect_role else ""
    if (not date or values.get("x-oss-credential") != f"{key}/{scope}"
            or values.get("x-oss-security-token", "") != token
            or values.get("x-oss-signature-version") != ALGORITHM
            or values.get("x-oss-process") != "style/vjblog-cover-1280"
            or values.get("x-oss-expires") != "300"):
        return False
    unsigned = sorted_query("&".join(item for item in url.query.split("&") if not item.startswith("x-oss-signature=")))
    canonical = "\n".join((request.command, quote(unquote(url.path), safe="/"), unsigned, "", "", "UNSIGNED-PAYLOAD"))
    return hmac.compare_digest(values.get("x-oss-signature", ""), oss_digest(date, scope, secret, canonical))


def check_sts_signature(request, url):
    fields = authorization(request.headers.get("Authorization", ""), ACS_ALGORITHM)
    if fields.get("Credential") != ACCESS_KEY or fields.get("SignedHeaders") != ACS_HEADERS:
        return False
    content_hash = sha256(b"").hexdigest()
    if (request.headers.get("x-acs-action") != "AssumeRole"
            or request.headers.get("x-acs-version") != "2015-04-01"
            or request.headers.get("x-acs-content-sha256") != content_hash
            or not all(request.headers.get(name) for name in ACS_HEADERS.split(";"))):
        return False
    query = parse_qs(url.query)
    if query.get("RoleArn") != [ROLE] or query.get("DurationSeconds") != ["900"]:
        return False
    document = json.loads(query.get("Policy", ["{}"])[0])
    rules = document.get("Statement", [])
    if len(rules) != 1 or rules[0].get("Resource") != [f"acs:oss:*:*:{BUCKET}/{PREFIX}/*"]:
        return False
    if rules[0].get("Effect") != "Allow" or set(rules[0].get("Action", [])) != {"oss:GetObject", "oss:PutObject", "oss:DeleteObject"}:
        return False
    headers = "".join(f"{name}:{request.headers[name].strip()}\n" for name in ACS_HEADERS.split(";"))
    canonical = "\n".join(("POST", "/", sorted_query(url.query), headers, ACS_HEADERS, content_hash))
    message = (ACS_ALGORITHM + "\n" + sha256(canonical.encode()).hexdigest()).encode()
    expected = hmac.new(SECRET.encode(), message, "sha256").hexdigest()
    return hmac.compare_digest(fields.get("Signature", ""), expected)


def fixture_certificate(directory, *, extra_dns_name=None, extra_ip=None):
    cert = directory / "cert.pem"
    key = directory / "key.pem"
    names = "DNS:host.docker.internal,DNS:localhost,IP:127.0.0.1"
    if extra_dns_name:
        names += f",DNS:{extra_dns_name}"
    if extra_ip:
        names += f",IP:{extra_ip}"
    subprocess.run([
        "openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1",
        "-subj", "/CN=host.docker.internal",
        "-addext", f"subjectAltName={names}",
        "-addext", "extendedKeyUsage=serverAuth",
        "-keyout", str(key), "-out", str(cert),
    ], check=True, capture_output=True)
    return cert, key


class OssFixture(ThreadingHTTPServer):
    """A shared origin for each isolated release trial."""

    def __init__(self, expect_role=False, before_put=lambda: None):
        super().__init__(("0.0.0.0", 0), OssRequest)
        self.objects = {}
        self.rejected = []
        self.expect_role = expect_role
        self.assumed_roles = 0
        self.assume_role_delay = 0.0
        self.assume_role_lock = Lock()
        self.before_put = before_put


class OssRequest(BaseHTTPRequestHandler):
    def log_message(self, _format, *_args):
        pass

    def serve(self):
        url = urlsplit(self.path)
        presigned = "x-oss-signature=" in url.query
        check = check_presign if presigned else check_signature
        if not check(self, url, self.server.expect_role):
            self.server.rejected.append((self.command, url.path))
            self.send_error(403)
            return
        key = unquote(url.path)
        bucket = f"/{BUCKET}"
        if key in {bucket, bucket + "/"}:
            if self.command == "HEAD":
                self.send_reply(200)
            elif self.command == "GET":
                self.send_reply(200, b"<ListBucketResult><IsTruncated>false</IsTruncated></ListBucketResult>")
            else:
                self.send_error(405)
            return
        if not key.startswith(f"{bucket}/{PREFIX}/"):
            self.send_error(404)
            return
        if self.command == "PUT":
            if key in self.server.objects and self.headers.get("x-oss-forbid-overwrite") == "true":
                self.send_reply(409, b"<Error><Code>FileAlreadyExists</Code></Error>")
                return
            length = int(self.headers.get("Content-Length", "0"))
            content_type = self.headers.get_content_type()
            probe = key.startswith(f"{bucket}/{PREFIX}/.probe/")
            private = key.startswith(f"{bucket}/{PREFIX}/.private/")
            expected_type = "text/plain" if probe else "image/png"
            if length == 0 or content_type != expected_type or (
                private and self.headers.get("x-oss-object-acl") != "private"
            ):
                self.server.rejected.append((self.command, key))
                self.send_error(400)
                return
            data = self.rfile.read(length)
            self.server.before_put()
            self.server.objects[key] = (data, content_type)
            self.send_reply(200)
        elif self.command == "DELETE":
            self.server.objects.pop(key, None)
            self.send_reply(204)
        elif key in self.server.objects:
            data, mime_type = self.server.objects[key]
            self.send_reply(200, data, mime_type)
        else:
            self.send_reply(404, b"<Error><Code>NoSuchKey</Code></Error>")

    def do_POST(self):
        url = urlsplit(self.path)
        if not self.server.expect_role or url.path != "/" or not check_sts_signature(self, url):
            self.server.rejected.append((self.command, url.path))
            self.send_error(403)
            return
        with self.server.assume_role_lock:
            self.server.assumed_roles += 1
            delay = self.server.assume_role_delay
        if delay:
            sleep(delay)
        expiration = (datetime.now(timezone.utc) + timedelta(minutes=15)).strftime("%Y-%m-%dT%H:%M:%SZ")
        self.send_reply(200, json.dumps({"Credentials": {
            "AccessKeyId": TEMP_KEY,
            "AccessKeySecret": TEMP_SECRET,
            "SecurityToken": TEMP_TOKEN,
            "Expiration": expiration,
        }}).encode(), "application/json")

    def send_reply(self, status, data=b"", mime_type="application/xml"):
        self.send_response(status)
        self.send_header("Content-Type", mime_type)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    do_GET = do_HEAD = do_PUT = do_DELETE = serve
