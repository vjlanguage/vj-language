"""Canonical HTTP equivalence request cases."""
import json


def basic_cases():
    yield "health", "GET", "/health", None, "application/json"
    for path in ["/api/items/a%20b", "/api/items/a%2Fb", "/api/items/%ZZ",
                 "/api/items/", "/api/items/a/b", "/health/", "/HEALTH", "/missing"]:
        yield path, "GET", path, None, "application/json"
    for method in ["POST", "PUT", "OPTIONS", "HEAD"]:
        yield method + "-health", method, "/health", None, "application/json"
    for value in [{"name": "Alice"}, {}, {"name": 42}, {"name": None},
                  {"name": {"nested": True}}, [], None, True, 42, "text"]:
        yield "echo-" + json.dumps(value), "POST", "/api/echo", json.dumps(value).encode(), "application/json"
    for body in [b"", b"{", b"{\"name\":\"a\",\"name\":\"b\"}"]:
        yield "raw-" + repr(body), "POST", "/api/echo", body, "application/json"
    yield "text-body", "POST", "/api/echo", b'{"name":"Alice"}', "text/plain"
    yield "large-body", "POST", "/api/echo", json.dumps({"name": "x" * 110000}).encode(), "application/json"
    yield "over-limit", "POST", "/api/echo", b"x" * 1048577, "application/json"
    yield "unknown-invalid-body", "POST", "/missing", b"{", "application/json"
    yield "method-invalid-body", "GET", "/api/echo", b"{", "application/json"
    for label, body in [
        ("invalid-utf8-input", b'{"name":"\xff"}'),
        ("overlong-utf8-input", b'{"name":"\xc0\xaf"}'),
        ("lone-high-surrogate", b'{"name":"\\ud800"}'),
        ("lone-low-surrogate", b'{"name":"\\udc00"}'),
        ("lone-surrogate-key", b'{"\\ud800":1}'),
        ("nonfinite-number", b'{"number":1e999}'),
        ("utf8-bom", b'\xef\xbb\xbf{"name":"Alice"}'),
        ("valid-surrogate-pair", b'{"name":"\\ud83d\\ude80"}'),
        ("literal-surrogate-escape", b'{"name":"\\\\ud800"}'),
        ("shadowed-lone-surrogate", b'{"name":"\\ud800","name":"valid"}'),
        ("shadowed-nonfinite-number", b'{"number":1e999,"number":0}'),
    ]:
        yield label, "POST", "/api/echo", body, "application/json"


def cases():
    for case in basic_cases():
        yield (*case, {})
    for method, path in [("GET", "/health"), ("POST", "/api/echo")]:
        yield "encoded-" + method, method, path, b"{}", "application/json", {"Content-Encoding": "gzip"}
    yield "encoded-unframed", "GET", "/health", None, "application/json", {"Content-Encoding": "gzip"}
    yield "encoded-HEAD", "HEAD", "/health", None, "application/json", {"Content-Encoding": "gzip"}
    yield "encoded-persistent", "GET", "/health", None, "application/json", {"Content-Encoding": "gzip", "Connection": "keep-alive"}
    for coding in ["", "br", "identity, identity", "identity", "\tIdEnTiTy \t"]:
        yield "coding-" + repr(coding), "POST", "/api/echo", b"{}", "application/json", {"Content-Encoding": coding}
    yield "repeated-coding", "POST", "/api/echo", b"{}", "application/json", [("Content-Encoding", "identity"), ("Content-Encoding", "identity")]


