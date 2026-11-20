import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "summarize_p1_route_stack", ROOT / "scripts/analysis/summarize_p1_route_stack.py")
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


GA1 = "ga1-producer"
CANDIDATE = "candidate-producer"


def metadata_cell(label, producer):
    return {
        "cell": label,
        "producerSha256": producer,
        "route": {"method": "GET", "path": "/api/metadata"},
        "requestsValidatedDuringSample": 100,
        "httpStatusCounts": {"200": 100},
        "canonicalBodySha256": "same-response",
        "responseStable": True,
    }


class ScopedRouteSummaryTest(unittest.TestCase):
    def test_metadata_only_acquisition_does_not_require_posts_cells(self):
        cells = [
            metadata_cell("ga1-r1", GA1),
            metadata_cell("candidate-r1", CANDIDATE),
            metadata_cell("candidate-r2", CANDIDATE),
            metadata_cell("ga1-r2", GA1),
        ]

        routes = MODULE.summarize_routes(cells, {GA1: "ga1", CANDIDATE: "candidate"})

        self.assertEqual(set(routes), {"/api/metadata"})
        self.assertEqual(routes["/api/metadata"]["status"], "passed-scoped")

    def test_missing_producer_repeat_remains_partial(self):
        cells = [metadata_cell("ga1-r1", GA1), metadata_cell("candidate-r1", CANDIDATE)]

        routes = MODULE.summarize_routes(cells, {GA1: "ga1", CANDIDATE: "candidate"})

        self.assertEqual(routes["/api/metadata"]["status"], "partial-or-mismatched")

    def test_response_digest_mismatch_does_not_pass(self):
        cells = [
            metadata_cell("ga1-r1", GA1),
            metadata_cell("ga1-r2", GA1),
            metadata_cell("candidate-r1", CANDIDATE),
            metadata_cell("candidate-r2", CANDIDATE),
        ]
        cells[-1]["canonicalBodySha256"] = "different-response"

        routes = MODULE.summarize_routes(cells, {GA1: "ga1", CANDIDATE: "candidate"})

        self.assertEqual(routes["/api/metadata"]["status"], "partial-or-mismatched")


if __name__ == "__main__":
    unittest.main()
