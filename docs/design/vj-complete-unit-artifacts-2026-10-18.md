# Complete-unit artifact ownership

Checked artifacts persist a bounded complete-unit catalog alongside a derived
execution layout. Decode rebuilds the canonical linked program from the catalog
and rejects a mismatch with the persisted execution tables, metadata or type
facts. Producer identity and the outer content digest are checked independently.

The registered `artifact_requires_complete_owner_section_prefix` regression
roundtrips ordinary and AOT artifacts without source storage, executes restored
programs, and rejects truncated, duplicated, malformed, trailing and old-version
catalog sections after recomputing the outer digest. Storage-unit composition and
conflict cases are covered by `complete_storage_units_share_data_and_reject_conflicts`.
These tests establish the codec and composition cases they exercise; they do not
prove package-wide acceptance or workload performance.
