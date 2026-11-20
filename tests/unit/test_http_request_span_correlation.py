import unittest

from scripts.benchmarks import bench_vjblog_vj_only_python as bench
from scripts.maintenance import acquire_p1_http_request_spans as p1_spans


class HttpRequestSpanCorrelationTest(unittest.TestCase):
    def test_request_id_fingerprint_matches_stable_fnv1a_contract(self):
        self.assertEqual(bench.request_id_fingerprint("abc"), "e71fa2190541574b")

    def test_request_id_fingerprint_rejects_unbounded_or_unsafe_values(self):
        for value in ("", "has space", "secret\nvalue", "x" * 129):
            with self.subTest(value=value[:16]):
                with self.assertRaises(ValueError):
                    bench.request_id_fingerprint(value)

    def test_client_samples_pair_with_server_spans_by_fingerprint(self):
        first = bench.request_id_fingerprint("vj-001")
        second = bench.request_id_fingerprint("vj-002")
        lines = [
            f"[VJ_HTTP_PROFILE] owner=component-http-transport transport_id=11 request_id_hash={first} request_span_us=1000 admission_us=50 handler_response_us=800 response_write_us=150",
            f"[VJ_HTTP_PROFILE] owner=component-http-transport transport_id=12 request_id_hash={second} request_span_us=2000 admission_us=100 handler_response_us=1600 response_write_us=300",
            "[VJ_HTTP_PROFILE] owner=component-http-transport count=2 request_span_p95_ms=2.000",
        ]
        responses = [
            {"requestIdHash": first, "latencyMs": 1.5, "requestWriteMs": 0.1,
             "headersWaitMs": 1.2, "bodyReadMs": 0.2, "validationMs": 0.01},
            {"requestIdHash": second, "latencyMs": 2.75, "requestWriteMs": 0.2,
             "headersWaitMs": 2.3, "bodyReadMs": 0.25, "validationMs": 0.02},
        ]

        result = bench.correlate_request_spans(lines, responses)

        self.assertEqual(result["pairedRequestCount"], 2)
        self.assertEqual(result["clientOnlyRequestCount"], 0)
        self.assertEqual(result["serverOnlyRequestCount"], 0)
        self.assertEqual(result["clientMinusServerP95Ms"], 0.5)
        samples_by_hash = {sample["requestIdHash"]: sample for sample in result["pairedSamples"]}
        self.assertEqual(samples_by_hash[first]["requestWriteMs"], 0.1)
        self.assertEqual(samples_by_hash[second]["headersWaitMs"], 2.3)
        self.assertEqual(samples_by_hash[first]["serverAdmissionMs"], 0.05)
        self.assertEqual(samples_by_hash[first]["transportId"], 11)
        self.assertEqual(samples_by_hash[second]["handlerResponseMs"], 1.6)
        self.assertEqual([sample["requestIdHash"] for sample in result["pairedSamples"]],
                         sorted((first, second)))

    def test_duplicate_fingerprints_fail_closed(self):
        request_hash = bench.request_id_fingerprint("duplicate")
        line = f"[VJ_HTTP_PROFILE] owner=component-http-transport transport_id=1 request_id_hash={request_hash} request_span_us=10 admission_us=1 handler_response_us=8 response_write_us=1"
        with self.assertRaises(ValueError):
            bench.correlate_request_spans([line, line], [{"requestIdHash": request_hash, "latencyMs": 0.1}])

    def test_database_timing_joins_by_exact_transport_identity(self):
        samples = [
            {"transportId": 11, "requestIdHash": "first"},
            {"transportId": 12, "requestIdHash": "second"},
        ]
        timing = {
            "databaseCalls": 1, "databaseQueueNs": 2, "databaseAcquireNs": 3,
            "databaseWorkerNs": 4, "databaseQueuePublishNs": 5,
            "databasePublishToCoordinatorDrainNs": 6,
            "databaseCoordinatorToOwnerDrainNs": 7, "databasePublishToDrainNs": 8,
            "databaseOwnerAcceptNs": 9,
        }
        transfer = {"incomplete": False, "droppedEntries": 0,
                    "entries": [{"request": 11, **timing}, {"request": 12, **timing}]}

        p1_spans.attach_database_timing(samples, transfer, {
            "first": {"measurement": "profile"},
            "second": {"measurement": "profile"},
        })

        self.assertEqual([sample["databaseTiming"]["calls"] for sample in samples], [1, 1])
        self.assertEqual([sample["databaseTiming"]["queueNs"] for sample in samples], [2, 2])

    def test_database_timing_rejects_unmatched_profile_request(self):
        with self.assertRaisesRegex(RuntimeError, "transport 11 has no current database owner timing"):
            p1_spans.attach_database_timing(
                [{"transportId": 11, "requestIdHash": "first"}],
                {"incomplete": False, "droppedEntries": 0, "entries": []},
                {"first": {"measurement": "profile"}},
            )


if __name__ == "__main__":
    unittest.main()
