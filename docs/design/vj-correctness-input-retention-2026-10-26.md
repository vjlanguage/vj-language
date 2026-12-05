# Correctness request-input retention

The current post-acquisition deduplicator is
`scripts/lib/maintenance/evidence_request_inputs.py`. It authenticates the
completed acquisition command, process identity, retirement receipts, producer,
target, and each input's SHA-256 identity before sharing equal files by hard link.
It leaves active acquisitions untouched and refuses tracked inputs.

`tests/unit/test_evidence_request_inputs.py` covers completed versus active
packets, corrupt bytes, tracked paths, cross-target bindings, stale proof data and
incomplete retirement evidence. The implementation does not establish every
operational detail in the earlier proposal (including read-only sealing or the
reported 75-case acquisition); that plan is historical, not current acceptance.
