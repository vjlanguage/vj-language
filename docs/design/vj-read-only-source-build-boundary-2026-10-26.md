# Read-only source build boundary

Status: owner fixes passed the initial scoped ARM build. A complete current source generation is now independently verified; x86 and ARM product qualification for that generation are tracked separately.

The local Linux targets share an immutable, read-only source export. Each target owns its compiler tools, environment, local/global caches, installed artifacts, temporary files, test data, and evidence. A generated file must never be written into source, even when its bytes are architecture-independent.

The ARM build exposed configuration-time writes in the vendored libsodium Zig build: version.h and test runner files were copied into the source tree. Use Zig WriteFile generated paths for a complete public include tree, exclude any stale source-side version.h, and copy the authoritative version header into that generated tree. Compilation and installation consume the same tree. Test support files use install steps, enabled only with the tests. This follows the dependency graph already supplied by Zig's build API and retains libsodium's cryptographic implementation.

Invariants: configuration performs no source writes; generated headers are cache-owned; include lookup cannot prefer a stale source-side version header; disabled tests do not acquire test output; installation remains prefix-owned. Failure must stop the build rather than relax mount permissions. Migration changes the vendored build owner, without a parallel crypto path or runtime behavior changes.

Acceptance: build the static library with tests disabled from a read-only source export, verify installed version.h against builds/msvc/version.h and the archive target, then run the owning product checks using the same target roots. The other ISA requires independent verification. No performance result is inferred.

Disposition: this enables reproducible backend and automation builds and gives agents explicit generated-file ownership. The change belongs in the vendored dependency build, adds one generated header tree and install steps, and does not add language or runtime complexity.

## Direct-code ISA admission

The independent ARM cache exposed a second owner defect: the Zig Linux recipe unconditionally passed CMAKE_SYSTEM_PROCESSOR=x86_64. CMake selected the x86 emitter even though clang produced ARM ELF objects. Artifact machine checks alone cannot authenticate the selected emitter.

Resolve the processor from the checked Zig target at the configuration boundary. CMake accepts only the two supported processor families and compile-checks the corresponding compiler ISA macro on every configure before selecting the emitter. Unsupported or mismatched compiler/processor pairs fail configuration. Target-local caches remain separate and are reconfigured; previous objects are not acceptance evidence. Acceptance requires the ARM recipe to name the ARM emitter, an intentional mismatched configuration to fail, and the product test to pass independently. This is build ownership repair, with no runtime contract or fallback change.

## Native receipt target names

Linux reports platform.machine() as aarch64; macOS reports arm64 for the same ISA family. The existing receipt check recognized only arm64 and x86_64. Normalize both ARM spellings to aarch64, reject unknown architectures explicitly, and continue requiring the exact OS/ISA target. This changes naming normalization, not cross-target qualification. Verify both ARM aliases, both OS families, wrong-ISA rejection, unknown-ISA rejection, and actual ARM CLI build-info/receipt matching. Formal release and clean-source provenance flags remain false.

## Complete source input ownership

The initial extension-filtered transport omitted current CMake and verification inputs. A later directory scope still omitted a root Zig helper. The owning capture boundary now inventories the current Git tracked and untracked input set, with explicit exclusions for documentation/state namespaces, generated output, editor/agent state, real environment files, and named adjacent generated packages. It does not enumerate root helpers or choose files by source extension. Frozen source includes all current root/build inputs and removes retired files. Runtime data, active correctness admission policy, evidence and toolchains are separate target-owned inputs.

A new copy-on-write snapshot is published only after the current input set remains stable before/after capture and the frozen file set, type, mode, symbolic link and bytes match exactly. Symbolic links must stay inside the source root. Resolving literal Zig file imports from build.zig catches missing static inputs before compiler admission; this preflight does not prove the dynamic build graph. The guarded target build remains required. Integrity, quota and deletion predicates use unconditional exceptions, including under Python optimization.

An incomplete source generation is reproducible through its immutable base, byte-verified delta archive and full typed manifest before its disposable copy is retired under the repository lock. Reports and failure identities remain retained. Build acquisition also checks target bytes, acquisition bytes, elapsed time and host free space after both the build wait and log capture complete. A successful compiler exit cannot bypass terminal quota acceptance.

## Mutable correctness fixture ownership

Package invalidation and cycle tests previously created scratch packages inside the source checkout and inherited its workspace manifest. They now create self-contained manifest-bearing fixtures in the target's private TMPDIR. The complete source snapshot remains read-only; each target retains its own fixture inputs and observed effects. The existing source/artifact mutation and cycle-before-effects assertions remain required. Three simple marker searches use standard extended grep expressions rather than a development-only ripgrep dependency. This belongs to verification tooling, reduces ambient prerequisites, and does not change product resolution, runtime behavior, fallback, or release acceptance.

Acceptance runs the existing package mutation/cycle/host-effect checks from read-only source with private temporary state and no ripgrep installed. Verification code revisions are pinned as read-only checker inputs separately from the unchanged compiler producer. No compiler rebuild or old result relabeling is required for checker-only changes.
