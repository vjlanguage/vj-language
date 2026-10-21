# Canonical checked body transport

Status: recorded before implementation, 2026-10-15.

Root cause: FNC1 duplicates complete instruction/block/parameter/capture bodies
already present in checked tables, both linked and package-local. The current
Blog normal package has 1,707,632 linked certificate bytes and 1,707,640 local
certificate bytes. AOT adds its own optimized linked copy. Independently encoded
local owner tables remain needed to relink in other closures; deleting them or
aliasing local type words to linked words would violate package semantics.

Comparison: keeping FNC1 preserves duplicated body authority; packing/compressing
it hides duplication; retaining one checked CFG and separate local type-transfer
facts removes duplicate transport. The JVM Code attribute owns bytecode while
StackMapTable stores verification state, not another instruction stream:
https://docs.oracle.com/javase/specs/jvms/se25/html/jvms-4.html#jvms-4.7.3
https://docs.oracle.com/javase/specs/jvms/se25/html/jvms-4.html#jvms-4.7.4
VJ uses its own typed CFG/transfer model, not JVM bytecode or a new backend.

Chosen design: ordinary artifact v14, one checked table per local/linked domain,
existing type-transfer facts, layouts/execution/native images and linked metadata.
Retire FNC1 codec, duplicated serialized functions and historical artifact
versions/owner formats. Keep the 72-byte section directory; function-section
slot is reserved zero and nonzero is rejected. VPO4 owner records preserve
identity+generation digest, table and transfer bytes; former certificate length
is reserved zero. No old decoder or source-only encoder compatibility adapter.

Admission: rebuild Function from canonical CFG through existing structural,
capture and program-body admission. Reuse the same construction in source and
image modes. Persisted type-transfer facts avoid re-running graph type inference;
existing host, aggregate/layout and type-completeness checks still apply. Existing
live linked proof publication is distinct from retired serialized body transport.

Invariants: no function instruction authority outside checked table bytes;
source/artifact/AOT produce semantically equivalent functions; every body and
operand range validated before execution; local identity/roots/relocations remain
in local graph; sealed runtime plans and deoptimization cursors unchanged.

Lifetimes/concurrency: borrowed bytes decode into existing generation-owned tables
and functions; no mmap, shared mutable cache, scheduler or GC lifetime change.
Failures: bad version/reserved fields/body/facts/owner digest reject publication
without effects. Allocation failure publishes no owner. No source fallback repairs
a malformed explicit artifact. Source-cold remains a separate mode.

Migration: producer identity invalidates old installed packages and manifests;
rebuild packages with ordinary product entry point, no legacy decoder. Source-only
unit transport tests migrate to component publication; retain conversion opcode,
malformed field/body, owner restore/relink, initializer and roundtrip intent.

Checks before acceptance: Fast/Safe product and type-graph suites; C++ review;
ordinary build and Blog GA; artifact version/reserved-function and local record
negatives re-signed past envelope authentication; same full Blog/API/SQL/header
shutdown matrix in source/artifact/AOT five rounds; four real capture lanes;
package invalidation; current AOT JWT and scheduled worker. Preserve raw failures,
source/producer/package identities and multiple round traces. Report byte changes
exactly; additional load structural-admission CPU/time may offset digest/transport
savings. All Node/performance thresholds remain unknown; no new comparisons.

Disposition: core package/runtime contract; backend/automation package distribution
and agent verification improve by eliminating duplicate body transport. Physical
local/linked table storage and runtime body sharing remain unfinished.

## Admission and producer-reader refinements before implementation

C++ review found that absent source annotation roots could be repaired in new
image publication. Require dense value/local root dimensions before constructing
complete image bodies; reject lazy declarations in transport. Preserve source
optional roots and live linked proofs. Add re-signed canonical-table omissions.

First ordinary build produced v14 execution bytes but semantic-pack creation
failed because its aggregate reader capped execution versions at13. Migrate
that owning reader to the one v14 execution layout; its separate semantic-pack
schema version is not the execution format version. Do not add a version adapter.
