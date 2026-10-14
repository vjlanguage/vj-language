# Evidence environment recording and authenticated substitutions

Status: the six inherited-environment journals discovered on 2026-10-04 were redacted. Their exact original bytes are retained in authenticated private storage outside the repository. Performance reports, application ledgers, qualification inputs, and implementation sources were not changed.

New producers must use `scripts/maintenance/evidence_environment.py::environment_record`. The public record allows execution selectors, locale, paths, and toolchain settings, while excluding credential-like keys. The process environment and its recorded representation are separate: omitting unrelated inherited variables from a journal does not change an executed workload. These diagnostic producers should also construct a minimal execution environment.

The redactor encrypts every original with AES-256-GCM, binds authentication to the repository-relative path, verifies exact plaintext recovery, and durably saves private key, archives, and recovery manifest before replacing public bytes. Keys and originals stay outside the repository with restricted permissions. Each public substitution manifest records original and replacement byte counts and SHA-256 identities plus the private encrypted archive identity. No credential values appear in those manifests.

## Historical seals

Original evidence seals remain unchanged. Their journal hashes describe the privately retained original bytes, not the redacted public replacements. A raw public-tree comparison against an original seal is therefore expected to fail for those explicitly substituted journals. Verify unchanged files normally; verify a substituted file against its public SHA-256, then authenticate its encrypted original and compare the recovered bytes with the original seal. The substitution manifests and `environment-redaction-verification.json` record this distinction. Do not silently regenerate old seals or claim that original raw seals still match the redacted public tree. Historical acquisition scripts remain immutable records; new captures use a new producer generation.

## Scope

Affected stages: `cpp-current-write-syscall-attribution-2026-10-04`, `cpp-current-write-syscall-fixture-owner-2026-10-04`, `cpp-sqlite-fcntl-boundary-discovery-2026-10-04`, and the not-yet-sealed `cpp-sqlite-fcntl-observer-qualification-2026-10-04`. This maintenance action establishes safer evidence recording. It is not a runtime fix or a performance result.
