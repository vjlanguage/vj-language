# C++ Standard Library Resource Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: source resource selection and focused compiler packaging implemented;
full application and distribution acceptance remain incomplete.

## Confirmed cause

The previous C++ compiler build installed the legacy `stdlib` source tree while
VJBlog used the replacement standard interfaces. Standard root discovery
required `io.vj` and `string.vj`, but the legacy tree no longer contained io.vj.
Both installed and local roots were rejected. Some built-in imports still
resolved, obscuring the resource selection failure; many other std imports
failed before execution.

The replacement standard source tree is `engine/stdlib`. These VJ source files
are shared language/library contracts, not Rust implementation code. No Rust
files or Cargo configuration were changed.

## Selected owner

A selected C++ product build installs `engine/stdlib` into
`cpp-runtime/stdlib` below its isolated artifact prefix. Executable-relative
root discovery reads `../cpp-runtime/stdlib/std`, matching the binary's `bin`
location, including release subdirectories. The focused `vj-compiler` build
installs these sources as a required resource dependency. It does not depend
on generating legacy standard-library bytecode to provide source modules.

The separate destination prevents old standard files from being mistaken for
current C++ resources. It does not introduce a second execution path or copy
language implementations into backend-specific source trees. Source development
fallback selects `engine/stdlib/std`. An explicit valid VJ_STDLIB_PATH override
retains its existing precedence. Standard root markers match each build's source
contract: io.vj/string.vj for C++ and math.vj/string.vj for the legacy product.

## Verification

All five C++ selected compiler builds installed exactly the 16 VJ modules from
the source tree, checked by filename and content SHA-256. Each executed the
standard `std.env` Set/Get/Remove content lifecycle from `/private/tmp` with an
absolute fixture path and VJ_STDLIB_PATH removed. This proves executable-relative
resource discovery without relying on the repository working directory.

Evidence: `../plan/evidence/cpp-standard-resource-validation-2026-09-30.json`.
The full source application probe now reaches the installed standard files
and fails on their missing intrinsic host modules, including fs, db, http, url,
crypto and json. Those are required host contracts, not filesystem aliases;
adding fabricated exports or dummy function bodies would not satisfy them.

## Remaining gates

Implement the missing intrinsic declarations and actual C++ host operations,
including their result types, ownership and lifecycle rules. Complete checked
aggregate/nullable/async execution as required by those interfaces. Verify the
ordinary installed launcher and full distribution build separately: a focused
compiler test is not launcher or release validation. Release-subdirectory
lookup has been reviewed in source but not cross-platform exercised. Legacy
root marker correction was source-reviewed; no legacy product run is claimed.

Application startup, throughput, p95 latency, CPU per response and memory
remain Unknown for all five C++ schemes. No performance inference follows from
these source-resource correctness checks.
