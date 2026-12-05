# Raw computation replay

`tests/unit/test_raw_computation_replay.py` validates observed trace and response
records rather than scenario labels or terminal summaries. Its rejection cases
cover malformed/duplicate/nonfinite records, foreign process identity, missing
or conflicting terminals, abort ordering, response status/body/headers, command
and stdout mismatch, forced shutdown, health ordering, unknown request metrics,
wrong ISA and changed runtime inputs. `test_all_nine_pairs_derive_counts_from_raw_responses`
checks that reported counts derive from recorded responses.

These tests establish verifier behavior for their fixtures; they do not establish
a successful real VJ/Node paired acquisition. No runtime behavior or performance
claim follows from the replay checker.
