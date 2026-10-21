# Checked package source freshness

Status: implementation decision; complete replacement acceptance remains open.

## Confirmed failure and benefit

The current application semantic-pack loader accepts an unchanged file size and
mtime as source authority. In both ReleaseFast and ReleaseSafe, changing a
transitive dependency from `OLD` to `NEW` while restoring its mtime makes ordinary
source execution print `NEW`, but an explicit checked provider still prints `OLD`.
Evidence: `docs/plan/evidence/package-invalidation-20261018T132515Z/`,
`same-metadata-baseline-{fast,safe}`. This violates package invalidation before
business effects and undermines backend/automation repair after source changes.

## Alternatives and decision

Cargo's official fingerprint documentation describes timestamp limitations and
checksum freshness that compares size and content rather than trusting mtime:
https://doc.rust-lang.org/stable/nightly-rustc/cargo/compiler/fingerprint/index.html

Keeping an opt-in strict flag leaves ordinary execution incorrect. Another
metadata cache cannot prove content identity. Use the source SHA-256 already
published in each module record for every selected decoded module, regardless of
pack kind or metadata equality. Preserve the existing byte hash/size fields and
wire format, but do not let either timestamps or a weaker hash replace SHA-256.
This belongs in the core checked-package admission boundary, not an application
adapter. Complexity is linear in selected source bytes and uses streaming digest
state and a bounded read buffer. Startup cost is unknown until correct equivalent
measurements are permitted. No new selector or persistent cache is introduced.

## Boundaries and invariants

- The pack's existing aggregate, producer, source identity, resolution, manifest,
  type and ownership validation remain prerequisites.
- Each selected module's current bytes must match its recorded size and SHA-256;
  the legacy byte fingerprint must also agree. Missing/unreadable/truncated files
  or read errors reject before any decoded module enters the loader cache.
- File size and time are diagnostics, not authorization. Relocation and touching
  unchanged content remain valid; identity resolution and manifest witnesses
  still determine the canonical owner.
- Digest state and file handle are local to admission and released on every exit.
  No source buffer or new runtime root survives admission. Module publication is
  still transactional through the existing staging vectors.
- Admission authenticates one read of bytes. A later external edit cannot change
  the already decoded checked generation; no concurrent filesystem snapshot or
  system-wide lock is claimed. Concurrent in-place writes that cannot produce a
  stable matching digest reject; hostile SHA-256 collisions are outside scope.
- An explicitly selected stale provider is an error. Existing automatic rebuildable
  cache policy may return to source checking; no new compatibility fallback.
- No scheduler, GC, runtime ownership, wire schema or deoptimization changes.

## Migration and acceptance

Remove metadata-only source acceptance and the strict-source flag distinction at
this boundary. Existing packs already carry the required digest, so no adapter is
needed. Validate original unchanged diagnostic bytes in both configurations.
Maintain direct and transitive mutation controls with equal size/time, source
output controls, strict rejection before effects and program/AOT publication,
and byte-restoration acceptance. Touch unchanged source and prove continued
acceptance. Requalify package publication/resolution, portable/generic consumers,
semantic and product/database suites on the changed producers. Full package,
lifecycle, all-tier and performance acceptance remains separate and open.
