"""HTTP module verification derives values from raw response bytes."""
import base64
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/maintenance"))
import verify_http_equivalence_module as verifier


class HttpReplayTests(unittest.TestCase):
    def test_health_rejects_tampered_length_and_payload(self):
        selected = ("health", "GET", "/health", None, "application/json", {})
        raw = b'{"status":"ok"}'
        record = {"label": "health", "method": "GET", "path": "/health",
                  "requestContentType": "application/json", "requestExtraHeaders": {},
                  "inputBase64": "", "status": 200,
                  "headers": [["Content-Type", "application/json"], ["Content-Length", str(len(raw))]],
                  "bodyBase64": base64.b64encode(raw).decode(), "contentType": "application/json",
                  "payload": {"status": "ok"}}
        self.assertEqual(verifier.normalize(record, selected)["payload"], {"status": "ok"})
        with self.assertRaises(verifier.CheckFailure):
            verifier.normalize({**record, "headers": [["Content-Length", "999"]]}, selected)
        with self.assertRaises(verifier.CheckFailure):
            verifier.normalize({**record, "payload": {"status": "different"}}, selected)
        wire = b"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 15\r\n\r\n" + raw
        self.assertEqual(verifier.normalize({**record, "wireBase64": base64.b64encode(wire).decode()},
                                            selected)["status"], 200)
        with self.assertRaises(verifier.CheckFailure):
            verifier.normalize({**record, "wireBase64": base64.b64encode(wire + b"x").decode()}, selected)


if __name__ == "__main__":
    unittest.main()
